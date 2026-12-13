#include "SetFile.h"
#include <set>

namespace setfile
{
namespace
{
const std::string eol = "\r\n";

std::string jsonString (const std::string& s)
{
    std::string o = "\"";
    for (const unsigned char c : s)
    {
        switch (c)
        {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            case '\b': o += "\\b"; break;
            case '\f': o += "\\f"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf (b, sizeof b, "\\u%04x", c); o += b; }
                else o += (char) c;
        }
    }
    return o + "\"";
}

std::string pad (int depth) { return std::string ((size_t) depth * 2, ' '); }
} // namespace

juce::String stamp (juce::Time t)
{
    static const char* const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    return juce::String (months[t.getMonth()]) + " " + juce::String (t.getDayOfMonth()).paddedLeft (' ', 2) + " " + juce::String (t.getYear())
         + " " + juce::String (t.getHours()).paddedLeft ('0', 2) + ":" + juce::String (t.getMinutes()).paddedLeft ('0', 2);
}

std::string write (const PerformanceSet& set, int setNumber, juce::Time when,
                   const std::function<Source (const juce::String&)>& presetSource)
{
    std::map<juce::String, int> numbered;                // library id -> id in this file
    std::set<int> taken;
    std::vector<std::pair<int, std::string>> presets;
    struct Placed { int bank, preset, id; };
    std::vector<Placed> placed;
    for (const auto& [index, slot] : set.slots)          // A1 first
    {
        auto it = numbered.find (slot.id);
        if (it == numbered.end())
        {
            auto source = presetSource (slot.id);
            while (! taken.insert (source.id).second) ++source.id;     // two presets must not share an id
            it = numbered.emplace (slot.id, source.id).first;
            presets.emplace_back (source.id, std::move (source.bytes));
        }
        placed.push_back ({ index / 8 + 1, index % 8 + 1, it->second });
    }

    const auto n = std::to_string (setNumber);
    std::string o = std::string ("[") + eol + "  [" + eol;
    o += "    " + n + "," + eol + "    " + n + "," + eol;
    o += "    " + jsonString (stamp (when).toStdString()) + "," + eol;
    o += "    " + jsonString (set.name.toStdString()) + "," + eol;
    o += "    " + jsonString (set.notes.toStdString()) + "," + eol;
    o += "    [" + eol;
    for (size_t i = 0; i < placed.size(); ++i)
    {
        const auto& p = placed[i];
        o += "      [" + eol;
        o += pad (4) + n + "," + eol + pad (4) + std::to_string (p.bank) + "," + eol
           + pad (4) + std::to_string (p.preset) + "," + eol + pad (4) + std::to_string (p.id) + eol;
        o += "      ]" + std::string (i + 1 < placed.size() ? "," : "") + eol;
    }
    o += "    ]" + eol + "  ]," + eol + "  [" + eol;
    for (size_t i = 0; i < presets.size(); ++i)
    {
        o += "    [" + eol + pad (3) + std::to_string (presets[i].first) + "," + eol
           + pad (3) + jsonString (presets[i].second) + eol + "    ]" + (i + 1 < presets.size() ? "," : "") + eol;
    }
    o += "  ]," + eol + "  1" + eol + "]";
    return o;
}
} // namespace setfile
