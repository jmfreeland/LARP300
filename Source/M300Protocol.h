// Lexicon 300 SysEx / NRPN protocol (per "300 MIDI Implementation Details").
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace m300::proto
{
constexpr juce::uint8 kLexiconId = 0x06;
constexpr juce::uint8 kM300Id    = 0x03;

enum Class { ActiveBulk = 0, StoredBulk = 1, ParamData = 2, EventData = 3,
             Request = 4, Response = 5, Display = 6 };

enum Opcode {
    OpAllPresetSetups = 0x00, OpAllPresetEffects = 0x01, OpAllStoredSetups = 0x02, OpAllStoredEffects = 0x03,
    OpPresetSetup = 0x04, OpPresetEffect = 0x05, OpStoredSetup = 0x06, OpStoredEffect = 0x07,
    OpActiveSetup = 0x08, OpActiveEffect = 0x09, OpMapTable = 0x0A, OpMapEntry = 0x0B,
    OpEventList = 0x0C, OpEventEntry = 0x0D, OpParamValue = 0x0E, OpParamLimit = 0x0F,
    OpParamCount = 0x10, OpNameShort = 0x11, OpNameLong = 0x12, OpValueShort = 0x13,
    OpValueLong = 0x14, OpSetupId = 0x15, OpEffectId = 0x16, OpSystemData = 0x17,
    OpPresetEffectData = 0x18, OpStoredEffectData = 0x19, OpActiveEffectData = 0x1A,
    OpMeterData = 0x1B, OpNack = 0x7F };

// Values are carried as two 7-bit bytes (LSB, MSB) => 14 bits. Values above 16383
// (e.g. Dual Delays DLYx 0-29999) cannot be represented and are clamped.
constexpr int kMaxWireValue = 16383;

juce::MidiMessage paramSet (int sysCh, int domain, int param, int value);
juce::MidiMessage request (int sysCh, int domain, int opcode, int arg = 0, bool withArg = false);
juce::MidiMessage deviceInquiry (int sysCh);
std::vector<juce::MidiMessage> nrpn (int midiCh, int domain, int param, int value);

// Whether the 300 answers a name/value string request for this domain. The spec allows them for
// Effect A/B (domains 3, 4) only. A V3 unit answers just 5 of 20 Setup params and no Run/Utility
// ones; every unanswered request makes the 300 show "MIDI GENERAL ERROR" (verified with Run 2).
bool stringRequestSupported (int domain, bool longForm);

// ---- Parsing ---------------------------------------------------------------
struct Parsed
{
    enum Kind { None, ParamValue, ValueString, NameString, SetupId, EffectId, ParamLimit,
                ParamCount, Meter, Nack, ActiveEffect, ActiveSetup, ActiveEffectData,
                DisplayText, Inquiry, Unknown } kind = None;
    int channel = 0, domain = -1, param = -1, value = 0, opcode = -1, subclass = 0;
    int regType = 0, index = 0;
    int meterL = 0, meterR = 0;
    int column = 0;            // display text column
    int displayOp = 0;         // display opcode
    juce::String text;
    std::vector<juce::uint8> data; // un-nibblized bulk payload
    int algorithm = -1;           // from active effect bulk
    std::vector<int> paramValues; // from active effect bulk
    juce::String name;
    juce::String familyMember;    // inquiry
    juce::String softwareRev;
};

Parsed parse (const juce::uint8* sysexData, int size); // data excludes F0/F7 (JUCE convention)

std::vector<juce::uint8> denibblize (const juce::uint8* d, int n);
juce::String toHex (const juce::uint8* d, int n, int maxBytes = 48);
} // namespace m300::proto
