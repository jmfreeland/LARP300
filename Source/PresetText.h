// Factory preset descriptions from the 300 V3.0 Owner's Manual (chapter 5), keyed by preset number.
// The data lives in the generated PresetText.cpp (tools/presets/extract_presets.py).
#pragma once
#include <vector>

namespace m300
{
struct PresetText
{
    int number;              // setups 101-325; effects 101-508 (single), 601-902, 1, 10, 11 (split)
    const char* algorithm;   // effects: algorithm name as the manual gives it; setups: single only
    const char* description;
};

const std::vector<PresetText>& setupTexts();
const std::vector<PresetText>& effectTexts();
const char* setupDescription (int number);   // "" when unknown
const char* effectDescription (int number);
} // namespace m300
