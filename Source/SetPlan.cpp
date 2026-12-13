#include "SetPlan.h"
#include "Library.h"

namespace setplan
{
namespace
{
enum Type { pad, bass, lead, keys, organ, strings, brass, winds, vocoder, pluck, percussion, arp, atmosphere, evolving, fx, cinematic, classic, modern, numTypes };

struct Group { const char* name; std::vector<Type> types; };

const std::vector<Group>& groups()
{
    static const std::vector<Group> list {
        { "PADS", { pad } },
        { "BASSES", { bass } },
        { "LEADS", { lead } },
        { "KEYS + ORGANS", { keys, organ } },
        { "STRINGS", { strings } },
        { "BRASS + WINDS", { brass, winds } },
        { "PLUCKS + PERC", { pluck, percussion } },
        { "ARPS", { arp } },
        { "ATMOSPHERES", { atmosphere, evolving } },
        { "FX + VOCODERS", { fx, vocoder } },
        { "CINEMATIC", { cinematic } },
        { "MIXED BAG", { classic, modern } },
    };
    return list;
}

Type typeOf (const Entry& e)
{
    static const std::map<juce::String, Type> categories {
        { "PAD", pad }, { "LUSH", pad }, { "BASS", bass }, { "LEADS", lead }, { "KEYS", keys }, { "ORGANS", organ },
        { "STRINGS", strings }, { "BRASS", brass }, { "WINDS", winds }, { "VOCODER", vocoder }, { "PLUCKED", pluck },
        { "PERCUSSION", percussion }, { "ARPEGGIO", arp }, { "ATMOSPHERIC", atmosphere }, { "EVOLVING", evolving },
        { "FX", fx }, { "CINEMATIC", cinematic } };
    static const std::map<juce::String, Type> words {
        { "PAD", pad }, { "PADS", pad }, { "BASS", bass }, { "SUB", bass }, { "LEAD", lead }, { "KEYS", keys }, { "PIANO", keys }, { "CLAV", keys },
        { "ORGAN", organ }, { "STRINGS", strings }, { "BRASS", brass }, { "BRASSY", brass }, { "EUPHONIUM", brass },
        { "FLUTE", winds }, { "VOCODER", vocoder }, { "PLUCK", pluck }, { "BELL", percussion }, { "ARP", arp }, { "DRONE", atmosphere } };

    const auto category = e.category.trim().toUpperCase();
    if (const auto it = categories.find (category); it != categories.end()) return it->second;
    for (const auto& w : juce::StringArray::fromTokens (e.name.toUpperCase(), " -._/&+,", ""))
        if (const auto it = words.find (w); it != words.end()) return it->second;
    return category == "CLASSIC" ? classic : modern;
}

// Neighboring moods sit together, roughly from bright to dark.
int moodRank (const juce::String& mood)
{
    static const juce::StringArray order { "HAPPY", "PLAYFUL", "BLISSFUL", "HOPEFUL", "BRIGHT", "ENERGETIC", "FUNKY", "SMOOTH", "MELLOW",
        "CHILL", "CALM", "DREAMY", "NOSTALGIC", "MELANCHOLY", "SOMBER", "COSMIC", "ATMOSPHERIC", "MYSTERIOUS", "COMPLEX", "WEIRD", "COLD",
        "EERIE", "SUSPENSEFUL", "SCARY", "DARK", "HEAVY", "INTENSE", "AGGRESSIVE", "HARSH", "CHAOTIC" };
    const int i = order.indexOf (mood.trim().toUpperCase());
    return i < 0 ? order.size() : i;
}

using Sounds = std::vector<const Entry*>;

void sortByMood (Sounds& s)
{
    std::sort (s.begin(), s.end(), [] (const Entry* a, const Entry* b)
    {
        const int x = moodRank (a->mood), y = moodRank (b->mood);
        if (x != y) return x < y;
        const int c = a->name.compareNatural (b->name);
        return c != 0 ? c < 0 : a->id < b->id;
    });
}

// Starts each part on a new bank if everything then fits in one set. Otherwise runs on, into more sets if needed.
void addSets (std::vector<PerformanceSet>& out, const juce::String& name, const std::vector<Sounds>& parts)
{
    int banks = 0;
    for (const auto& p : parts) banks += ((int) p.size() + 7) / 8;
    const bool align = banks <= 8;
    int next = PerformanceSet::numSlots, part = 0;
    for (const auto& sounds : parts)
    {
        if (align && next < PerformanceSet::numSlots) next = (next + 7) / 8 * 8;
        for (const auto* e : sounds)
        {
            if (next >= PerformanceSet::numSlots)
            {
                PerformanceSet s;
                s.number = out.empty() ? 1 : out.back().number + 1;
                s.name = ++part == 1 ? name : name + " " + juce::String (part);
                out.push_back (s);
                next = 0;
            }
            out.back().slots[next++] = { e->id, e->name };
        }
    }
}

bool belongs (const Entry& e) { return e.name.trim().toUpperCase() != "INIT"; }
} // namespace

std::vector<PerformanceSet> build (const std::map<juce::String, Entry>& entries)
{
    std::vector<Sounds> byType ((size_t) numTypes);
    for (const auto& [id, e] : entries) if (belongs (e)) byType[(size_t) typeOf (e)].push_back (&e);
    for (auto& s : byType) sortByMood (s);

    std::vector<PerformanceSet> plan;
    for (const auto& g : groups())
    {
        std::vector<Sounds> parts;
        for (const auto t : g.types) parts.push_back (byType[(size_t) t]);
        addSets (plan, g.name, parts);
    }
    PerformanceSet favorites;
    favorites.number = (int) plan.size() + 1;
    favorites.name = favoritesName;
    plan.push_back (favorites);
    updateFavorites (plan, entries);
    return plan;
}

std::vector<PerformanceSet> missing (const std::vector<PerformanceSet>& plan, const std::map<juce::String, Entry>& entries)
{
    std::set<juce::String> placed;
    int last = 0;
    for (const auto& s : plan)
    {
        last = juce::jmax (last, s.number);
        if (s.name != favoritesName) for (const auto& [i, slot] : s.slots) placed.insert (slot.id);
    }
    std::vector<Sounds> byType ((size_t) numTypes);
    for (const auto& [id, e] : entries) if (belongs (e) && placed.count (id) == 0) byType[(size_t) typeOf (e)].push_back (&e);
    for (auto& s : byType) sortByMood (s);
    std::vector<PerformanceSet> out;
    addSets (out, "NEW", byType);
    for (auto& s : out) s.number = ++last;
    return out;
}

int freeSlot (const PerformanceSet& s)
{
    for (int i = 0; i < PerformanceSet::numSlots; ++i) if (s.slots.count (i) == 0) return i;
    return -1;
}

void updateFavorites (std::vector<PerformanceSet>& plan, const std::map<juce::String, Entry>& entries)
{
    for (auto& s : plan)
    {
        if (s.name != favoritesName) continue;
        std::set<juce::String> have;
        for (auto it = s.slots.begin(); it != s.slots.end();)
        {
            const auto e = entries.find (it->second.id);
            if (e == entries.end() || ! e->second.favorite) it = s.slots.erase (it);
            else { have.insert (it->second.id); ++it; }
        }
        Sounds added;
        for (const auto& [id, e] : entries) if (e.favorite && have.count (id) == 0) added.push_back (&e);
        sortByMood (added);
        for (const auto* e : added) if (const int i = freeSlot (s); i >= 0) s.slots[i] = { e->id, e->name };
        return;
    }
}
} // namespace setplan
