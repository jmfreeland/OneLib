#include "UserSpace.h"
#include "M1p.h"
#include <sqlite3.h>

namespace
{
class Database
{
public:
    explicit Database (const juce::File& f)
    {
        // "immutable" stops SQLite from creating lock or journal files on the stick.
        std::string uri = "file:";
        for (const char c : f.getFullPathName().toStdString())
        {
            if (std::isalnum ((unsigned char) c) || std::strchr ("/-_.", c) != nullptr) uri += c;
            else { char hex[4]; std::snprintf (hex, sizeof hex, "%%%02X", (unsigned char) c); uri += hex; }
        }
        const int result = sqlite3_open_v2 ((uri + "?immutable=1").c_str(), &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr);
        if (result != SQLITE_OK) { sqlite3_close (db); throw m1p::Error ("Could not open the User Space"); }
    }
    ~Database() { sqlite3_close (db); }

    template <typename Row> void query (const char* sql, Row&& row)
    {
        sqlite3_stmt* raw = nullptr;
        if (sqlite3_prepare_v2 (db, sql, -1, &raw, nullptr) != SQLITE_OK) throw m1p::Error ("Not a Moog One User Space, or a newer format");
        const std::unique_ptr<sqlite3_stmt, int (*) (sqlite3_stmt*)> statement (raw, sqlite3_finalize);
        int result;
        while ((result = sqlite3_step (raw)) == SQLITE_ROW) row (raw);
        if (result != SQLITE_DONE) throw m1p::Error ("The User Space file is damaged or incomplete");
    }

private:
    sqlite3* db = nullptr;
    JUCE_DECLARE_NON_COPYABLE (Database)
};

std::string column (sqlite3_stmt* s, int i)
{
    const auto* text = reinterpret_cast<const char*> (sqlite3_column_text (s, i));
    return text ? std::string (text, (size_t) sqlite3_column_bytes (s, i)) : std::string();
}

juce::String stringColumn (sqlite3_stmt* s, int i) { const auto t = column (s, i); return juce::String::fromUTF8 (t.data(), (int) t.size()); }

std::string quoted (const std::string& s)
{
    std::string out = "\"";
    for (const char c : s)
    {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if ((unsigned char) c >= 0x20) out += c;
    }
    return out + "\"";
}
} // namespace

juce::String PerformanceSet::slotName (int slot)
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + slot / 8)) + juce::String (slot % 8 + 1);
}

juce::var PerformanceSet::toVar() const
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("number", number);
    o->setProperty ("name", name);
    o->setProperty ("notes", notes);
    juce::Array<juce::var> list;
    for (const auto& [index, slot] : slots)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty ("slot", index);
        so->setProperty ("id", slot.id);
        so->setProperty ("name", slot.name);
        list.add (juce::var (so));
    }
    o->setProperty ("slots", list);
    return v;
}

PerformanceSet PerformanceSet::fromVar (const juce::var& v)
{
    PerformanceSet s;
    s.number = v["number"];
    s.name = v["name"].toString();
    s.notes = v["notes"].toString();
    if (auto* list = v["slots"].getArray())
        for (const auto& slot : *list)
            if (const int i = slot["slot"]; juce::isPositiveAndBelow (i, numSlots)) s.slots[i] = { slot["id"].toString(), slot["name"].toString() };
    return s;
}

std::vector<PerformanceSet> readUserSpace (const juce::File& file,
                                           const std::function<juce::String (const juce::String&, const std::string&, juce::int64)>& addPreset,
                                           const std::function<bool (double)>& onProgress)
{
    Database db (file);
    int total = 0, done = 0;
    db.query ("SELECT count(*) FROM presets", [&] (auto* s) { total = sqlite3_column_int (s, 0); });

    std::map<juce::int64, std::map<std::string, std::string>> labels;      // preset -> type, category, mood, group
    db.query ("SELECT pt.presetId, t.type, t.name FROM preset_tags pt JOIN tags t ON t.id = pt.tagId",
              [&] (auto* s) { labels[sqlite3_column_int64 (s, 0)][column (s, 1)] = column (s, 2); });

    std::map<juce::int64, PerformanceSet::Slot> presets;
    db.query ("SELECT id, name, comment, synth1Name, synth2Name, synth3Name, data FROM presets ORDER BY id", [&] (auto* s)
    {
        if (onProgress && ! onProgress ((double) done++ / juce::jmax (1, total))) throw m1p::Error ("Stopped");
        const auto id = sqlite3_column_int64 (s, 0);
        auto& l = labels[id];
        std::string bytes;
        const auto add = [&bytes] (const char* key, const std::string& value) { bytes += std::string ("/meta/") + key + " " + quoted (value) + "\n"; };
        add ("name", column (s, 1));
        add ("comment", column (s, 2));
        for (const char* type : { "type", "category", "mood", "group" }) add (type, l[type]);
        add ("synth1name", column (s, 3));
        add ("synth2name", column (s, 4));
        add ("synth3name", column (s, 5));
        bytes += column (s, 6);
        const auto name = stringColumn (s, 1);
        presets[id] = { addPreset (name, bytes, id), name };
    });

    std::vector<PerformanceSet> sets;
    db.query ("SELECT setNumber, name, comment FROM set_descriptions ORDER BY ordinal, setNumber", [&] (auto* s)
    {
        PerformanceSet p;
        p.number = sqlite3_column_int (s, 0);
        p.name = stringColumn (s, 1);
        p.notes = stringColumn (s, 2).trim();
        sets.push_back (p);
    });
    db.query ("SELECT setNumber, bankNumber, presetNumber, presetId FROM sets", [&] (auto* s)
    {
        const int number = sqlite3_column_int (s, 0), bank = sqlite3_column_int (s, 1) - 1, preset = sqlite3_column_int (s, 2) - 1;
        const auto found = presets.find (sqlite3_column_int64 (s, 3));
        if (! juce::isPositiveAndBelow (bank, 8) || ! juce::isPositiveAndBelow (preset, 8) || found == presets.end()) return;
        for (auto& p : sets) if (p.number == number) p.slots[bank * 8 + preset] = found->second;
    });
    return sets;
}
