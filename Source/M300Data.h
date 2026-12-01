// Lexicon 300 (V3.x) parameter data.
// Sources: "300 MIDI Implementation Details" (P/N 070-09693), 300 V3.0 Owner's Manual & QRG.
#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <map>
#include <vector>

namespace m300
{
enum Domain { Utility = 0, Run = 1, Setup = 2, EffectA = 3, EffectB = 4, ModA = 5, ModB = 6 };

enum class Fmt { Raw, Enum, Meter, Effect, Source, Dest, Db200, InRoute, Lfo };

struct ParamDef
{
    int num = -1;
    juce::String shortName, longName;
    int max = 0;
    Fmt fmt = Fmt::Raw;
    juce::StringArray enumNames;
};

constexpr int kNone = -1;
constexpr int kSliders = 6;   // the LARC has six control sliders

// Virtual slot codes resolved by the console (not 300 parameter numbers)
constexpr int kVPatchSel  = 900;  // SEL: which patch the SRC..VAL sliders address
constexpr int kVPatchSrc  = 910;  // +0 SRC, +1 DEST, +2 SCL, +3 THR, +4 VAL
constexpr int kVSetupPre  = 920;  // PRE: cue setup preset
constexpr int kVSetupReg  = 921;  // REG: cue setup register
constexpr int kVProgPre   = 922;  // PRE: cue effect preset (program)
constexpr int kVProgReg   = 923;  // REG: cue effect register
constexpr int kVSoftSlider = 930; // SOFT: the 300 soft knob (Run domain param 2)

using Slots = std::array<int, kSliders>;
using Labels = std::array<const char*, kSliders>;

struct Page
{
    juce::String name;
    Slots slots;
    Labels labels { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr }; // LARC slider names
};

struct Algorithm
{
    int id = -1;
    juce::String name, shortName;
    bool single = true;
    std::vector<ParamDef> params;
    std::vector<Page> pages;
    const ParamDef* find (int num) const;
};

const std::map<int, Algorithm>& algorithms();
const Algorithm* algorithm (int id);

const juce::StringArray& patchSources();
const juce::StringArray& configNames();

const std::map<int, ParamDef>& setupParams();
std::vector<Page> setupPages (int config);
const Page& programSelectPage();
const Page& effectPatchPage();
juce::String setupLevelShortName (int config, int param, const juce::String& fallback);
juce::String setupLevelLongName (int config, int param, const juce::String& fallback);

const std::map<int, ParamDef>& modParams();
const std::vector<Page>& modPages();

const std::map<int, ParamDef>& utilParams();
const std::vector<Page>& controlPages();
const std::vector<Page>& levelPages();

struct Preset { int number; juce::String name; int alg; int effA = -1, effB = -1; }; // setups: alg = config
const std::vector<Preset>& setupPresets();   // index 0-99
const std::vector<Preset>& effectPresets();  // index 0-99 (assumed order)

juce::String setupLabel (int idx);
juce::String effectLabel (int idx);
int setupNumberToIndex (int number);
int effectAlgorithmForIndex (int idx);

// Local value formatting (fallback when the 300's own value strings are unavailable)
juce::String formatValue (const ParamDef& def, int value, int config, const Algorithm* destAlg);
} // namespace m300
