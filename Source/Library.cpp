#include "Library.h"
#include "SetPlan.h"
#include <juce_cryptography/juce_cryptography.h>

namespace
{
constexpr int indexVersion = 3;              // raise when makeEntry reads presets differently

juce::String hashOf (const std::string& bytes) { return juce::SHA256 (bytes.data(), bytes.size()).toHexString().substring (0, 20); }

std::string readBytes (const juce::File& f)
{
    juce::MemoryBlock block;
    if (f.getSize() > 5 * 1024 * 1024) throw m1p::Error ("Too large to be a preset");
    if (! f.loadFileAsData (block)) throw m1p::Error ("Could not read " + f.getFileName().toStdString());
    return { static_cast<const char*> (block.getData()), block.getSize() };
}

void writeBytes (const juce::File& f, const std::string& bytes)
{
    if (! f.replaceWithData (bytes.data(), bytes.size())) throw m1p::Error ("Could not write " + f.getFullPathName().toStdString());
}

Entry makeEntry (const m1p::Preset& p, const juce::String& id)
{
    Entry e;
    e.id = id;
    e.name = p.text ("/meta/name");
    e.type = p.text ("/meta/type");
    e.category = p.text ("/meta/category");
    e.mood = p.text ("/meta/mood");
    e.group = p.text ("/meta/group");
    e.comment = p.text ("/meta/comment");
    e.formatVersion = (int) p.number ("/p/version");
    e.sound = hashOf (p.soundText());
    // "en" looks like the on/off switch but isn't: factory presets have it off for synths that play.
    for (int s = 1; s <= 3; ++s)
        e.synths[(size_t) s - 1] = { p.text ("/meta/synth" + std::to_string (s) + "name"),
                                     p.flag ("/p/part/t/" + std::to_string (s) + "/in/local/on") };
    e.added = juce::Time::getCurrentTime();
    return e;
}

void findPresets (const juce::File& f, juce::Array<juce::File>& out)
{
    if (f.getFileName().startsWithChar ('.')) return;        // includes macOS "._" companions
    if (f.isDirectory())
    {
        auto children = f.findChildFiles (juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles, false,
                                          "*", juce::File::FollowSymlinks::no);
        children.sort();
        for (const auto& c : children) findPresets (c, out);
    }
    else if (f.hasFileExtension ("m1p;m1u")) out.add (f);
}

juce::String fileNameFor (const juce::String& name)
{
    juce::String s;
    for (auto c : name)
        if (c >= 0x20 && c <= 0x7e && ! juce::String ("\\/:*?\"<>|").containsChar (c)) s << juce::String::charToString (c);
    s = s.trimCharactersAtStart (". ").trim();
    return s.isEmpty() ? juce::String ("UNTITLED") : s;
}
} // namespace

//==============================================================================
juce::String Entry::synthNames() const
{
    juce::StringArray names;
    for (size_t i = 0; i < synths.size(); ++i)
        if (synths[i].enabled) names.add (synths[i].name.isEmpty() ? "Synth " + juce::String ((int) i + 1) : synths[i].name);
    return names.joinIntoString (", ");
}

juce::var Entry::toVar() const
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    for (auto& [key, value] : std::initializer_list<std::pair<const char*, juce::String>> {
             { "id", id }, { "name", name }, { "type", type }, { "category", category }, { "mood", mood }, { "group", group },
             { "comment", comment }, { "source", source }, { "editedFrom", editedFrom }, { "notes", notes }, { "sound", sound } })
        o->setProperty (key, value);
    o->setProperty ("formatVersion", formatVersion);
    o->setProperty ("favorite", favorite);
    o->setProperty ("thumbsDown", thumbsDown);
    o->setProperty ("added", added.toMilliseconds());
    juce::Array<juce::var> t, s;
    for (const auto& tag : tags) t.add (tag);
    for (const auto& synth : synths)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty ("name", synth.name);
        so->setProperty ("enabled", synth.enabled);
        s.add (juce::var (so));
    }
    o->setProperty ("tags", t);
    o->setProperty ("synths", s);
    return v;
}

std::optional<Entry> Entry::fromVar (const juce::var& v)
{
    Entry e;
    e.id = v["id"].toString();
    if (e.id.length() != 20 || ! e.id.containsOnly ("0123456789abcdef")) return std::nullopt;
    e.name = v["name"].toString();
    e.type = v["type"].toString();
    e.category = v["category"].toString();
    e.mood = v["mood"].toString();
    e.group = v["group"].toString();
    e.comment = v["comment"].toString();
    e.source = v["source"].toString();
    e.editedFrom = v["editedFrom"].toString();
    e.notes = v["notes"].toString();
    e.sound = v["sound"].toString();
    e.formatVersion = v["formatVersion"];
    e.favorite = v["favorite"];
    e.thumbsDown = v["thumbsDown"];
    e.added = juce::Time ((juce::int64) v["added"]);
    if (auto* t = v["tags"].getArray()) for (const auto& tag : *t) e.tags.add (tag.toString());
    if (auto* s = v["synths"].getArray())
        for (int i = 0; i < juce::jmin (3, s->size()); ++i)
            e.synths[(size_t) i] = { (*s)[i]["name"].toString(), (bool) (*s)[i]["enabled"] };
    return e;
}

//==============================================================================
juce::File Library::defaultRoot()
{
    const auto custom = juce::SystemStats::getEnvironmentVariable ("ONELIB_LIBRARY_ROOT", {});
    if (juce::File::isAbsolutePath (custom)) return juce::File (custom);
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support/OneLib");
}

Library::Library (juce::File r) : root (std::move (r))
{
    if (const auto made = presetsDir().createDirectory(); made.failed()) throw Error (made.getErrorMessage().toStdString());

    const auto indexFile = root.getChildFile ("index.json");
    if (indexFile.existsAsFile())
    {
        const auto json = juce::JSON::parse (indexFile);
        if (auto* list = json["presets"].getArray())
        {
            const bool outdated = (int) json["version"] < indexVersion;
            for (const auto& v : *list)
            {
                auto e = Entry::fromVar (v);
                if (! e || ! presetFile (e->id).existsAsFile()) continue;
                if (outdated)
                    try
                    {
                        const auto fresh = makeEntry (preset (e->id), e->id);
                        e->synths = fresh.synths;
                        e->sound = fresh.sound;
                        e->type = fresh.type;
                    }
                    catch (const Error&) {}
                items.emplace (e->id, *e);
            }
            if (auto* sets = json["sets"].getArray()) for (const auto& v : *sets) performanceSets.push_back (PerformanceSet::fromVar (v));
            if (auto* sets = json["plan"].getArray()) for (const auto& v : *sets) plannedSets.push_back (PerformanceSet::fromVar (v));
            if (auto* ids = json["userSpace"].getArray())
            {
                for (const auto& v : *ids) userSpaceIds.insert (v.toString());
                userSpaceFile = json["userSpaceFile"].toString();
                if (json["userSpacePath"].toString().isNotEmpty()) userSpacePath = juce::File (json["userSpacePath"].toString());
            }
            else                                                 // an older index: the presets that came from a .m1u
                for (const auto& [id, e] : items) if (e.source.endsWithIgnoreCase (".m1u")) { userSpaceIds.insert (id); userSpaceFile = e.source; }
            indexSlots();
        }
        else
        {
            // Keep the damaged file: it may still hold tags and notes worth recovering.
            const auto kept = root.getNonexistentChildFile ("index damaged", ".json");
            if (! indexFile.moveFileTo (kept)) throw Error ("The library index is damaged and could not be set aside");
            startupWarning = "The library index was damaged and has been rebuilt. Tags and notes may be missing. The old file is "
                             + kept.getFileName() + ".";
        }
    }

    // Pick up preset files the index doesn't know about.
    bool recovered = false;
    for (const auto& f : presetsDir().findChildFiles (juce::File::findFiles, false, "*.m1p"))
    {
        const auto id = f.getFileNameWithoutExtension();
        if (items.count (id) > 0) continue;
        try
        {
            const auto bytes = readBytes (f);
            if (hashOf (bytes) != id) continue;
            items.emplace (id, makeEntry (m1p::Preset::parse (bytes), id));
            recovered = true;
        }
        catch (const Error&) {}                              // not one of ours
    }
    if (recovered) save();
}

const Entry* Library::find (const juce::String& id) const
{
    const auto it = items.find (id);
    return it == items.end() ? nullptr : &it->second;
}

std::set<juce::String> Library::ids() const
{
    std::set<juce::String> out;
    for (const auto& [id, e] : items) out.insert (id);
    return out;
}

m1p::Preset Library::preset (const juce::String& id) const { return m1p::Preset::parse (readBytes (presetFile (id))); }

juce::StringArray Library::duplicatesOf (const Entry& entry) const
{
    juce::StringArray names;
    for (const auto& [id, e] : items)
        if (id != entry.id && e.sound == entry.sound) names.add (e.name);
    return names;
}

Library::Import Library::prepareImport (const juce::File& presetsDir, const juce::StringArray& paths,
                                        const std::set<juce::String>& known, std::function<bool (double)> progress)
{
    juce::Array<juce::File> files;
    for (const auto& p : paths) findPresets (juce::File (p), files);

    Import result;
    auto seen = known;
    const auto add = [&] (const std::string& bytes, const juce::String& source)
    {
        ++result.found;
        const auto id = hashOf (bytes);
        if (seen.count (id) > 0) { ++result.alreadyHad; return id; }
        auto entry = makeEntry (m1p::Preset::parse (bytes), id);
        entry.source = source;
        writeBytes (presetsDir.getChildFile (id + ".m1p"), bytes);
        seen.insert (id);
        result.added.push_back (entry);
        return id;
    };

    for (int i = 0; i < files.size() && ! result.cancelled; ++i)
    {
        const auto& f = files.getReference (i);
        const auto advance = [&] (double within)
        {
            if (progress && ! progress ((i + within) / files.size())) result.cancelled = true;
            return ! result.cancelled;
        };
        if (! advance (0.0)) break;
        try
        {
            if (! f.hasFileExtension ("m1u")) { add (readBytes (f), f.getFileName()); continue; }
            if (result.sets) throw Error ("Import one User Space at a time");
            result.sets = readUserSpace (f, [&] (const juce::String& name, const std::string& bytes) -> juce::String
            {
                try { const auto id = add (bytes, f.getFileName()); result.userSpaceIds.insert (id); result.userSpaceFile = f.getFileName(); result.userSpacePath = f; return id; }
                catch (const std::exception& e) { result.failed.emplace_back (name, e.what()); return {}; }
            }, advance);
        }
        catch (const std::exception& e) { if (! result.cancelled) result.failed.emplace_back (f.getFileName(), e.what()); }
    }
    return result;
}

void Library::commit (const Import& import)
{
    for (const auto& e : import.added) items.emplace (e.id, e);
    if (import.sets) { performanceSets = *import.sets; userSpaceIds = import.userSpaceIds; userSpaceFile = import.userSpaceFile; userSpacePath = import.userSpacePath; indexSlots();
        // A new set that came back in this User Space, under the same name with the same presets, is on the One
        for (auto& planned : plannedSets)
        {
            planned.onOne = 0;
            if (planned.slots.empty()) continue;
            for (const auto& real : performanceSets)
            {
                const bool same = real.name == planned.name && real.slots.size() == planned.slots.size()
                                  && std::equal (real.slots.begin(), real.slots.end(), planned.slots.begin(),
                                                 [] (const auto& a, const auto& b) { return a.first == b.first && a.second.id == b.second.id; });
                if (same) { planned.onOne = real.number; break; }
            }
        }
    }
    if (import.sets || ! import.added.empty()) save();
}

void Library::indexSlots()
{
    slots.clear();
    const auto inUse = std::count_if (performanceSets.begin(), performanceSets.end(), [] (auto& s) { return ! s.slots.empty(); });
    for (const auto& set : performanceSets)
        for (const auto& [index, slot] : set.slots)
            slots[slot.id].add ((inUse > 1 ? juce::String (set.number) + ":" : juce::String()) + PerformanceSet::slotName (index));
}

Library::Stats Library::stats (bool userSpaceOnly) const
{
    Stats s;
    const bool scoped = userSpaceOnly && ! userSpaceIds.empty();
    const auto counted = [&] (const juce::String& id) { return ! scoped || userSpaceIds.count (id) > 0; };
    s.all = (int) items.size();
    for (const auto& [id, e] : items) s.inUserSpace += userSpaceIds.count (id) > 0;
    s.userSpaceFile = userSpaceIds.empty() ? juce::String() : userSpaceFile;
    s.scope = scoped ? userSpaceFile : juce::String();
    std::map<juce::String, int> sounds, types, categories;
    for (const auto& [id, e] : items) if (counted (id)) { ++sounds[e.sound]; ++s.presets; }
    for (const auto& [id, e] : items)
    {
        if (! counted (id)) continue;
        s.favorites += e.favorite;
        s.thumbsDown += e.thumbsDown;
        s.tagged += ! e.tags.isEmpty();
        s.sameSound += sounds[e.sound] > 1;
        s.inSets += slots.count (id) > 0;
        ++types[e.type.isEmpty() ? juce::String ("UNKNOWN") : e.type];
        ++categories[e.category.isEmpty() ? juce::String ("NONE") : e.category];
    }
    for (const auto& set : performanceSets) if (! set.slots.empty()) { ++s.setsUsed; s.slotsFilled += (int) set.slots.size(); }
    for (const auto& set : plannedSets) s.planned += ! set.slots.empty();
    for (const char* t : { "SINGLE", "MULTI", "LAYER", "SPLIT" })
        if (const auto it = types.find (t); it != types.end()) { s.types.emplace_back (t, it->second); types.erase (it); }
    for (const auto& [t, n] : types) s.types.emplace_back (t, n);
    for (const auto& [c, n] : categories) s.categories.emplace_back (c, n);
    std::stable_sort (s.categories.begin(), s.categories.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    return s;
}

juce::StringArray Library::slotsOf (const juce::String& id) const
{
    const auto it = slots.find (id);
    return it == slots.end() ? juce::StringArray() : it->second;
}

void Library::setPlan (std::vector<PerformanceSet> p)
{
    // A set that has changed since it was written is no longer what is on the One
    for (size_t i = 0; i < p.size() && i < plannedSets.size(); ++i)
    {
        const auto& before = plannedSets[i].slots;
        const auto& after = p[i].slots;
        const bool same = before.size() == after.size()
                          && std::equal (before.begin(), before.end(), after.begin(), [] (const auto& a, const auto& b) { return a.first == b.first && a.second.id == b.second.id; });
        if (! same || p[i].name != plannedSets[i].name) p[i].onOne = 0;
    }
    plannedSets = std::move (p);
    save();
}

void Library::annotate (const juce::String& id, bool favorite, bool thumbsDown, const juce::String& tags, const juce::String& notes)
{
    const auto it = items.find (id);
    if (it == items.end()) return;
    auto list = juce::StringArray::fromTokens (tags.toLowerCase(), ",", "");
    list.trim();
    list.removeEmptyStrings();
    list.removeDuplicates (true);
    it->second.favorite = favorite;
    it->second.thumbsDown = thumbsDown;
    it->second.tags = list;
    it->second.notes = notes;
    auto before = plannedSets;
    setplan::updateFavorites (plannedSets, items);
    for (size_t i = 0; i < plannedSets.size() && i < before.size(); ++i)
        if (plannedSets[i].slots.size() != before[i].slots.size() || ! std::equal (before[i].slots.begin(), before[i].slots.end(), plannedSets[i].slots.begin(), [] (const auto& a, const auto& b) { return a.first == b.first && a.second.id == b.second.id; }))
            plannedSets[i].onOne = 0;
    save();
}

juce::String Library::saveCopy (const juce::String& id, const std::map<std::string, juce::String>& meta,
                                const std::map<std::string, double>& params)
{
    const auto* original = find (id);
    if (original == nullptr) throw Error ("That preset is no longer in the library");
    auto p = preset (id);
    for (const auto& [field, value] : meta) p.setText ("/meta/" + field, value);
    if (p.text ("/meta/name").trim().isEmpty()) throw Error ("Enter a name");
    if (p.text ("/meta/name") == original->name) throw Error ("Give the copy a different name");
    for (const auto& [key, value] : params)
    {
        const auto known = m1p::findParam (key);
        if (! known || ! known->param->editable()) throw Error (key + " can't be edited yet");
        if (! (value >= known->param->lo && value <= known->param->hi))    // also catches NaN
            throw Error (std::string (known->param->label) + " is out of range");
        p.setNumber (key, value);
    }
    const auto bytes = p.serialize();
    const auto newId = hashOf (bytes);
    if (items.count (newId) > 0) throw Error ("An identical preset is already in the library");
    auto entry = makeEntry (p, newId);
    entry.editedFrom = id;
    writeBytes (presetFile (newId), bytes);
    items.emplace (newId, entry);
    save();
    return newId;
}

void Library::remove (const juce::String& id)
{
    const auto f = presetFile (id);
    if (! (useTrash ? f.moveToTrash() : f.deleteFile())) throw Error ("Could not move the preset to the Trash");
    items.erase (id);
    save();
}

juce::File Library::suggestedUserSpaceFile (const juce::File& original)
{
    const auto base = original.getFileNameWithoutExtension().trimEnd() + " NEW SETS";
    auto target = original.getSiblingFile (base + ".m1u");
    for (int n = 2; target.exists(); ++n) target = original.getSiblingFile (base + " " + juce::String (n) + ".m1u");
    return target;
}

juce::File Library::writeUserSpaceWithPlan (const juce::File& original, juce::File target, AddedSets& added)
{
    if (plannedSets.empty()) throw Error ("There are no new sets yet");
    if (! target.hasFileExtension ("m1u")) target = target.getSiblingFile (target.getFileName() + ".m1u");
    if (target == original) throw Error ("That would replace the User Space you started from. Choose another name");
    // Written under another name first, so a failed attempt leaves any file already there alone
    const auto partial = target.getSiblingFile (target.getFileName() + ".partial");
    partial.deleteFile();
    try
    {
        added = addSetsToUserSpace (original, partial, plannedSets, juce::Time::getCurrentTime(),
                                    [this] (const juce::String& id) { return readBytes (presetFile (id)); });
    }
    catch (...) { partial.deleteFile(); throw; }
    if (added.sets == 0) { partial.deleteFile(); throw Error ("None of the presets in the new sets are in that User Space"); }
    if (target.exists() && ! target.deleteFile()) { partial.deleteFile(); throw Error ("Could not replace the existing file"); }
    if (! partial.moveFileTo (target)) { partial.deleteFile(); throw Error ("Could not save the file"); }
    target.getSiblingFile ("._" + target.getFileName()).deleteFile();   // macOS can add this on FAT sticks
    for (size_t i = 0; i < plannedSets.size() && i < added.numbers.size(); ++i) plannedSets[i].onOne = added.numbers[i];   // so presets in them can be called up
    save();
    return target;
}

void Library::renamePlanned (int index, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (index, (int) plannedSets.size())) return;
    auto& set = plannedSets[(size_t) index];
    if (set.name == setplan::favoritesName) throw Error ("This set follows your favorites, so its name stays");
    const auto n = name.trim().toUpperCase();
    if (n.isEmpty()) throw Error ("A set needs a name");
    set.name = n;
    save();
}

juce::StringArray Library::exportTo (const juce::StringArray& ids, const juce::File& folder) const
{
    if (! folder.isDirectory()) throw Error ("That folder is not available");
    juce::StringArray written;
    for (const auto& id : ids)
    {
        const auto* e = find (id);
        if (e == nullptr) continue;
        const auto bytes = readBytes (presetFile (id));
        const auto base = fileNameFor (e->name);
        auto target = folder.getChildFile (base + ".m1p");
        for (int n = 2; target.exists(); ++n) target = folder.getChildFile (base + " " + juce::String (n) + ".m1p");
        writeBytes (target, bytes);
        // macOS can add a "._" companion on FAT/exFAT sticks; the One has no use for it.
        folder.getChildFile ("._" + target.getFileName()).deleteFile();
        written.add (target.getFileName());
    }
    return written;
}

void Library::save() const
{
    juce::Array<juce::var> list;
    for (const auto& [id, e] : items) list.add (e.toVar());
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("version", indexVersion);
    o->setProperty ("presets", list);
    juce::Array<juce::var> sets;
    for (const auto& s : performanceSets) sets.add (s.toVar());
    o->setProperty ("sets", sets);
    juce::Array<juce::var> planned;
    for (const auto& s : plannedSets) planned.add (s.toVar());
    o->setProperty ("plan", planned);
    juce::Array<juce::var> inUserSpace;
    for (const auto& id : userSpaceIds) if (items.count (id) > 0) inUserSpace.add (id);
    o->setProperty ("userSpace", inUserSpace);
    o->setProperty ("userSpaceFile", userSpaceFile);
    o->setProperty ("userSpacePath", userSpacePath.getFullPathName());
    if (! root.getChildFile ("index.json").replaceWithText (juce::JSON::toString (v)))
        throw Error ("Could not save the library index");
}
