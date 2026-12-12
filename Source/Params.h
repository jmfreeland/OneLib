// Friendly names for known parameters within a synth (paths are under /p/part/t/<1-3>/p/).
#pragma once
#include "M1p.h"

namespace m1p
{
enum class Unit { plain, pitch, hertz, wave };

struct Param
{
    const char* section;
    const char* label;
    const char* path;
    Unit unit = Unit::plain;
    double lo = 0, hi = 0;                         // editable when lo < hi, in file units
    bool editable() const { return lo < hi; }
};

const std::vector<Param>& params();
std::string paramKey (int synth, const Param&);    // synth 1-3

struct KnownParam { int synth; const Param* param; };
std::optional<KnownParam> findParam (const std::string& key);

juce::String display (const std::optional<std::string>& raw, Unit);

// Cutoffs are stored as MIDI note numbers: 135.08 is 20 kHz.
double pitchToHz (double note);
double hzToPitch (double hz);
} // namespace m1p
