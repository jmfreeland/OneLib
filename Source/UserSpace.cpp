#include "UserSpace.h"
#include "M1p.h"
#include <sqlite3.h>
#include <ctime>
#include <variant>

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

AddedSets addSetsToUserSpace (const juce::File& original, const juce::File& copy, const std::vector<PerformanceSet>& sets, juce::Time now,
                              const std::function<std::string (const juce::String& id)>& presetBytes)
{
    if (copy.exists()) throw m1p::Error ("A file with that name already exists");
    if (! original.copyFileTo (copy)) throw m1p::Error ("Could not copy the User Space");

    sqlite3* db = nullptr;
    const auto fail = [&] (const char* why) { sqlite3_close (db); db = nullptr; copy.deleteFile(); throw m1p::Error (why); };
    if (sqlite3_open_v2 (copy.getFullPathName().toRawUTF8(), &db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK) fail ("Could not open the copy");

    using Value = std::variant<int, juce::int64, std::string>;
    const auto prepare = [&] (const char* sql, const std::vector<Value>& values)
    {
        sqlite3_stmt* st = nullptr;
        if (sqlite3_prepare_v2 (db, sql, -1, &st, nullptr) != SQLITE_OK) fail ("Not a Moog One User Space, or a newer format");
        int k = 1;
        for (const auto& v : values)
        {
            if (const auto* n = std::get_if<int> (&v)) sqlite3_bind_int (st, k++, *n);
            else if (const auto* big = std::get_if<juce::int64> (&v)) sqlite3_bind_int64 (st, k++, *big);
            else sqlite3_bind_text (st, k++, std::get<std::string> (v).c_str(), -1, SQLITE_TRANSIENT);
        }
        return st;
    };
    const auto run = [&] (const char* sql) { if (sqlite3_exec (db, sql, nullptr, nullptr, nullptr) != SQLITE_OK) fail ("Not a Moog One User Space, or a newer format"); };
    const auto number = [&] (const char* sql, const std::vector<Value>& values = {}) -> juce::int64
    {
        auto* st = prepare (sql, values);
        const juce::int64 v = sqlite3_step (st) == SQLITE_ROW ? sqlite3_column_int64 (st, 0) : 0;
        sqlite3_finalize (st);
        return v;
    };
    const auto countRows = [&] (const char* sql)
    {
        auto* st = prepare (sql, {});
        int rows = 0;
        while (sqlite3_step (st) == SQLITE_ROW) ++rows;
        sqlite3_finalize (st);
        return rows;
    };
    const auto insert = [&] (const char* sql, const std::vector<Value>& values)
    {
        auto* st = prepare (sql, values);
        const bool ok = sqlite3_step (st) == SQLITE_DONE;
        sqlite3_finalize (st);
        if (! ok) fail ("Could not add to the User Space");
        return (juce::int64) sqlite3_last_insert_rowid (db);
    };

    AddedSets added;
    try
    {
        // What the original holds, to show afterwards that none of it changed
        const auto presetsBefore = number ("SELECT count(*) FROM presets"), lastPreset = number ("SELECT max(id) FROM presets");
        const auto soundBefore = number ("SELECT sum(length(data)) + sum(length(name)) FROM presets");
        const auto setsBefore = number ("SELECT count(*) FROM set_descriptions"), slotsBefore = number ("SELECT count(*) FROM sets");

        const auto brokenBefore = countRows ("PRAGMA foreign_key_check");
        run ("BEGIN");
        std::map<std::string, int> ids;                                    // preset name -> id; the One keeps names unique
        {
            auto* st = prepare ("SELECT id, name FROM presets", {});
            while (sqlite3_step (st) == SQLITE_ROW) ids.emplace (column (st, 1), sqlite3_column_int (st, 0));
            sqlite3_finalize (st);
        }
        int setNumber = (int) juce::jmax (number ("SELECT max(setNumber) FROM set_descriptions"), number ("SELECT max(setNumber) FROM sets"));
        const int lastOldSet = setNumber;
        int ordinal = (int) number ("SELECT max(ordinal) FROM set_descriptions");

        char stamp[32];
        const auto seconds = (std::time_t) (now.toMilliseconds() / 1000);
        std::tm utc {};
        gmtime_r (&seconds, &utc);
        std::strftime (stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", &utc);
        const auto when = std::string (stamp) + "." + juce::String (now.toMilliseconds() % 1000).paddedLeft ('0', 3).toStdString() + "Z";

        const auto dataOf = [] (const std::string& bytes) { const auto at = bytes.find ("\n/p/"); return at == std::string::npos ? std::string() : bytes.substr (at + 1); };

        // A preset the One doesn't have goes in with the same labels a User Space keeps for it
        const auto addPreset = [&] (const std::string& bytes) -> int
        {
            const auto p = m1p::Preset::parse (bytes);
            const auto name = p.text ("/meta/name").toStdString();
            const auto data = dataOf (bytes);
            if (name.empty()) fail ("A preset to add has no name");
            if (data.rfind ("/p/version", 0) != 0) fail ("A preset to add has no sound data");
            const auto id = insert ("INSERT INTO presets (timestamp, name, comment, synth1Name, synth2Name, synth3Name, data) VALUES (?, ?, ?, ?, ?, ?, ?)",
                                    { when, name, p.text ("/meta/comment").toStdString(), p.text ("/meta/synth1name").toStdString(),
                                      p.text ("/meta/synth2name").toStdString(), p.text ("/meta/synth3name").toStdString(), data });
            for (const char* kind : { "type", "category", "mood", "group" })
            {
                const auto label = p.text (std::string ("/meta/") + kind).toStdString();
                if (label.empty()) continue;
                auto tag = number ("SELECT id FROM tags WHERE type = ? AND name = ?", { std::string (kind), label });
                if (tag == 0) tag = insert ("INSERT INTO tags (type, name) VALUES (?, ?)", { std::string (kind), label });
                insert ("INSERT OR IGNORE INTO preset_tags (presetId, tagId) VALUES (?, ?)", { id, tag });
            }
            ids[name] = (int) id;
            ++added.presetsAdded;
            return (int) id;
        };

        std::map<juce::String, std::optional<int>> resolved;                // library id -> preset id in the copy
        const auto resolve = [&] (const PerformanceSet::Slot& slot) -> std::optional<int>
        {
            if (const auto done = resolved.find (slot.id); done != resolved.end()) return done->second;
            std::optional<int> result;
            const auto name = slot.name.toStdString();
            const auto known = ids.find (name);
            if (! presetBytes)
            {
                if (known != ids.end()) result = known->second; else ++added.missing;
            }
            else
            {
                const auto bytes = presetBytes (slot.id);
                if (known == ids.end()) result = addPreset (bytes);
                else if (number ("SELECT count(*) FROM presets WHERE id = ? AND data = ?", { known->second, dataOf (bytes) }) == 1) result = known->second;
                else ++added.clashes;                                      // the name is taken by a different preset
            }
            resolved[slot.id] = result;
            return result;
        };

        for (const auto& set : sets)
        {
            added.numbers.push_back (0);
            std::vector<std::pair<int, int>> found;                        // slot, preset id
            for (const auto& [index, slot] : set.slots)
                if (const auto id = resolve (slot)) found.emplace_back (index, *id);
            if (found.empty()) continue;
            if (set.name.trim().isEmpty()) fail ("A new set has no name");
            if (++setNumber > 128) fail ("The One holds 128 Performance Sets, so there is no room for more");
            insert ("INSERT INTO set_descriptions (setNumber, ordinal, timestamp, name, comment) VALUES (?, ?, ?, ?, ?)",
                    { setNumber, ++ordinal, when, set.name.toStdString(), set.notes.toStdString() });
            for (const auto& [index, id] : found)
                insert ("INSERT INTO sets (setNumber, bankNumber, presetNumber, presetId) VALUES (?, ?, ?, ?)",
                        { setNumber, index / 8 + 1, index % 8 + 1, id });
            added.numbers.back() = setNumber;
            ++added.sets;
            added.slots += (int) found.size();
            added.names.add ("Set " + juce::String (setNumber) + ": " + set.name);
        }
        run ("COMMIT");

        // Checks. Any failure throws away the copy, so a file that is kept has passed every one.
        if (countRows ("PRAGMA foreign_key_check") != brokenBefore) fail ("Check failed: a link between tables is broken");
        ++added.checks;
        const auto expect = [&] (const char* sql, juce::int64 expected, const char* what, juce::int64 param)
        {
            if (number (sql, { param }) != expected) fail (what);
            ++added.checks;
        };
        expect ("SELECT count(*) FROM presets", presetsBefore + added.presetsAdded, "Check failed: the number of presets is wrong", lastPreset);
        expect ("SELECT sum(length(data)) + sum(length(name)) FROM presets WHERE id <= ?", soundBefore, "Check failed: a preset that was already there has changed", lastPreset);
        expect ("SELECT count(*) FROM (SELECT name FROM presets GROUP BY name HAVING count(*) > 1)", 0, "Check failed: two presets have the same name", lastPreset);
        expect ("SELECT count(*) FROM presets WHERE id > ? AND (name = '' OR data NOT LIKE '/p/version%')", 0, "Check failed: an added preset has no name or no sound data", lastPreset);
        expect ("SELECT count(*) FROM set_descriptions", setsBefore + added.sets, "Check failed: the number of sets is wrong", lastPreset);
        expect ("SELECT count(*) FROM sets", slotsBefore + added.slots, "Check failed: the number of slots is wrong", lastPreset);
        expect ("SELECT count(*) FROM sets WHERE setNumber > ? AND (bankNumber NOT BETWEEN 1 AND 8 OR presetNumber NOT BETWEEN 1 AND 8)", 0, "Check failed: a slot is outside banks A-H, presets 1-8", lastOldSet);
        expect ("SELECT count(*) FROM sets WHERE setNumber > ? AND presetId NOT IN (SELECT id FROM presets)", 0, "Check failed: a slot points at a preset that is not there", lastOldSet);
    }
    catch (...) { sqlite3_close (db); copy.deleteFile(); throw; }

    const auto check = [&] (const char* sql, const char* expected)
    {
        sqlite3_stmt* st = nullptr;
        bool good = sqlite3_prepare_v2 (db, sql, -1, &st, nullptr) == SQLITE_OK;
        if (good) good = expected == nullptr ? sqlite3_step (st) == SQLITE_DONE : (sqlite3_step (st) == SQLITE_ROW && column (st, 0) == expected);
        sqlite3_finalize (st);
        if (! good) fail ("The new User Space did not pass its own checks, so it was not kept");
        ++added.checks;
    };
    try
    {
        check ("PRAGMA integrity_check", "ok");
    }
    catch (...) { sqlite3_close (db); copy.deleteFile(); throw; }
    sqlite3_close (db);

    // And OneLib's own reader must see what was added
    try
    {
        int read = 0;
        const auto back = readUserSpace (copy, [&] (const juce::String&, const std::string&) { ++read; return juce::String ("p"); }, {});
        if (read < added.presetsAdded || back.size() < (size_t) added.sets) throw m1p::Error ("The new User Space could not be read back, so it was not kept");
        ++added.checks;
    }
    catch (...) { copy.deleteFile(); throw; }
    return added;
}

juce::String PerformanceSet::slotName (int slot)
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + slot / 8)) + juce::String (slot % 8 + 1);
}

juce::var PerformanceSet::toVar() const
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("number", number);
    o->setProperty ("onOne", onOne);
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
    s.onOne = v["onOne"];
    s.name = v["name"].toString();
    s.notes = v["notes"].toString();
    if (auto* list = v["slots"].getArray())
        for (const auto& slot : *list)
            if (const int i = slot["slot"]; juce::isPositiveAndBelow (i, numSlots)) s.slots[i] = { slot["id"].toString(), slot["name"].toString() };
    return s;
}

std::vector<PerformanceSet> readUserSpace (const juce::File& file,
                                           const std::function<juce::String (const juce::String&, const std::string&)>& addPreset,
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
        presets[id] = { addPreset (name, bytes), name };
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
