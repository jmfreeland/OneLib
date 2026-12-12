#include "Params.h"
#include <cmath>

namespace m1p
{
// Only parameters stored in a single place are editable. Envelope times and LFO rates also have a
// "knobs/" copy, and how the One reconciles the two has not been tested on hardware.
const std::vector<Param>& params()
{
    static const std::vector<Param> list {
        { "Oscillators", "Osc 1 octave", "o1/oct" },
        { "Oscillators", "Osc 1 wave", "o1/m", Unit::wave },
        { "Oscillators", "Osc 1 wave angle", "o1/d" },
        { "Oscillators", "Osc 2 octave", "o2/oct" },
        { "Oscillators", "Osc 2 wave", "o2/m", Unit::wave },
        { "Oscillators", "Osc 2 wave angle", "o2/d" },
        { "Oscillators", "Osc 3 octave", "o3/oct" },
        { "Oscillators", "Osc 3 wave", "o3/m", Unit::wave },
        { "Oscillators", "Osc 3 wave angle", "o3/d" },
        { "Oscillators", "FM amount", "fm/amt" },
        { "Mixer", "Osc 1 level", "mix/o1/g", Unit::plain, 0, 1 },
        { "Mixer", "Osc 2 level", "mix/o2/g", Unit::plain, 0, 1 },
        { "Mixer", "Osc 3 level", "mix/o3/g", Unit::plain, 0, 1 },
        { "Mixer", "Ring mod level", "mix/rm/g", Unit::plain, 0, 1 },
        { "Mixer", "Noise level", "mix/n/g", Unit::plain, 0, 1 },
        { "Filters", "SVF cutoff", "fa/p", Unit::pitch, 15, 135.0760040283203 },
        { "Filters", "SVF resonance", "fa/r", Unit::plain, 0, 1 },
        { "Filters", "Ladder cutoff", "fb/p", Unit::pitch, 15, 135.0760040283203 },
        { "Filters", "Ladder resonance", "fb/r", Unit::plain, 0, 1 },
        { "Filters", "Ladder highpass", "fb/hp" },
        { "Filter envelope", "Attack", "e1/knobs/a" },
        { "Filter envelope", "Decay", "e1/knobs/d" },
        { "Filter envelope", "Sustain", "e1/s" },
        { "Filter envelope", "Release", "e1/knobs/r" },
        { "Amp envelope", "Attack", "e2/knobs/a" },
        { "Amp envelope", "Decay", "e2/knobs/d" },
        { "Amp envelope", "Sustain", "e2/s" },
        { "Amp envelope", "Release", "e2/knobs/r" },
        { "Mod envelope", "Attack", "e3/knobs/a" },
        { "Mod envelope", "Decay", "e3/knobs/d" },
        { "Mod envelope", "Sustain", "e3/s" },
        { "Mod envelope", "Release", "e3/knobs/r" },
        { "LFOs", "LFO 1 wave", "l1/w" },
        { "LFOs", "LFO 1 rate", "l1/f", Unit::hertz },
        { "LFOs", "LFO 2 wave", "l2/w" },
        { "LFOs", "LFO 2 rate", "l2/f", Unit::hertz },
        { "LFOs", "LFO 3 wave", "l3/w" },
        { "LFOs", "LFO 3 rate", "l3/f", Unit::hertz },
        { "LFOs", "LFO 4 wave", "l4/w" },
        { "LFOs", "LFO 4 rate", "l4/f", Unit::hertz },
        { "Output", "Level", "g", Unit::plain, 0, 1 },
        { "Output", "Pan", "pan", Unit::plain, 0, 1 },
        { "Output", "Effect", "fx/ins/name" },
        { "Output", "Effect on", "fx/ins/en" },
        { "Output", "Arpeggiator on", "arp/p/on" },
    };
    return list;
}

std::string paramKey (int synth, const Param& p) { return "/p/part/t/" + std::to_string (synth) + "/p/" + p.path; }

std::optional<KnownParam> findParam (const std::string& key)
{
    static const auto lookup = []
    {
        std::unordered_map<std::string, KnownParam> m;
        for (int s = 1; s <= 3; ++s)
            for (const auto& p : params()) m.emplace (paramKey (s, p), KnownParam { s, &p });
        return m;
    }();
    const auto it = lookup.find (key);
    if (it == lookup.end()) return std::nullopt;
    return it->second;
}

juce::String display (const std::optional<std::string>& raw, Unit unit)
{
    if (! raw) return "Not present";
    if (*raw == "true") return "On";
    if (*raw == "false") return "Off";
    if (! raw->empty() && raw->front() == '"')
    {
        const auto t = unquote (*raw);
        if (unit == Unit::wave) return t == "v" ? "Triangle" : t == "F" ? "Saw" : t;
        return t;
    }
    char* end = nullptr;
    const double v = std::strtod (raw->c_str(), &end);
    if (end != raw->c_str() + raw->size()) return unquote (*raw);
    if (unit == Unit::pitch) return juce::String (juce::roundToInt (pitchToHz (v))) + " Hz";
    if (unit == Unit::hertz) return juce::String (v, 2) + " Hz";
    return raw->find_first_of (".e") == std::string::npos ? juce::String (*raw) : juce::String (v, 3);
}

double pitchToHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
double hzToPitch (double hz)   { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
} // namespace m1p
