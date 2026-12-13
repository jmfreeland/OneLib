// Lays out a library as new Performance Sets, grouped by type of sound. A plan lives only in OneLib.
#pragma once
#include "UserSpace.h"

struct Entry;

namespace setplan
{
const juce::String favoritesName { "FAVORITES" };

// Sorted by the One's own categories. Presets without a telling category are placed by name.
// INIT is left out. The last set holds the favorites.
std::vector<PerformanceSet> build (const std::map<juce::String, Entry>&);

// Presets that are in no set except favorites, as further sets to add to the plan.
std::vector<PerformanceSet> missing (const std::vector<PerformanceSet>& plan, const std::map<juce::String, Entry>&);

// Adds new favorites in the first free slots and takes out old ones, leaving the rest where they are.
void updateFavorites (std::vector<PerformanceSet>& plan, const std::map<juce::String, Entry>&);

// The first free slot, or -1.
int freeSlot (const PerformanceSet&);
} // namespace setplan
