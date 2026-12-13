// Writes one Performance Set as a .m1f file, the form the One exports a single set in. Layout seen in two
// exports from the One (firmware 1.8.2), each of which this reproduces byte for byte:
//   [ [setNumber, order, "Mon dd yyyy hh:mm", name, notes, [[setNumber, bank 1-8, preset 1-8, presetId], ...]],
//     [[presetId, "<the .m1p text>"], ...],
//     1 ]
// Pretty-printed JSON, two-space indent, CRLF line ends, no newline at the end. Not yet tried on a One.
#pragma once
#include "UserSpace.h"

namespace setfile
{
// A preset's id in the file, which should be its id on the One if it has one, and its .m1p text.
struct Source { int id; std::string bytes; };

// presetSource is called once for each library id in the set. Presets used in more than one slot are stored once.
// Throws whatever presetSource throws.
std::string write (const PerformanceSet&, int setNumber, juce::Time when,
                   const std::function<Source (const juce::String& id)>& presetSource);

// "Apr 19 2008 21:45"
juce::String stamp (juce::Time);
} // namespace setfile
