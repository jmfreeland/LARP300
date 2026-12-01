#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <deque>
#include <set>
#include "DeviceLink.h"
#include "M300Data.h"
#include "PresetLibrary.h"

class Larp300Processor : public juce::AudioProcessor,
                         private juce::AudioProcessorParameter::Listener,
                         private juce::Timer
{
public:
    Larp300Processor();
    ~Larp300Processor() override;

    // AudioProcessor
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LARP 300"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Editor API (message thread) ----------------------------------------
    DeviceLink link;
    juce::AudioProcessorValueTreeState apvts;

    int  config() const;                         // 0 single, 1 dual mono, 2 cascade
    int  algorithmFor (int machine) const;       // -1 unknown
    void setAlgorithmOverride (int machine, int alg);
    int  maxFor (int domain, int param) const;
    void userSet (int domain, int param, int value);
    void requestPage (int domain, const m300::Slots& slots);
    void resync();
    void sendAll();
    void applyPorts (const juce::String& inId, const juce::String& outId);

    // Persisted editor UI state
    int uiMachine = 0;

    // ---- Local preset library ------------------------------------------------
    m300::PresetLibrary library;
    // Read the 300's whole running state (setup, mod, effect params) into a UserPreset. Async: `done`
    // runs on the message thread with ok = false if the unit did not answer. One capture at a time.
    void capture (std::function<void (bool ok, m300::UserPreset)> done);
    bool capturing() const { return cap.active; }
    juce::StringArray captureMissing() const { return cap.missingNames; } // last capture's unanswered params
    // Load a saved preset onto the 300: base setup, then config/effects, then every value.
    void recall (const m300::UserPreset&);
    bool recalling() const { return ! recallSteps.empty(); }

private:
    struct Mapped
    {
        juce::RangedAudioParameter* param = nullptr;
        int domain = 0, num = 0;
        bool normalized = false; // effect params: 0..1 mapped onto current algorithm range
        std::atomic<bool> dirty { false };
        int lastSent = -1;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterValueChanged (int index, float newValue) override;
    void parameterGestureChanged (int, bool) override {}
    void timerCallback() override;
    void onDeviceMessage (const m300::proto::Parsed& p);
    void pushFromDevice (int domain, int param, int value);
    int  hostToDevice (const Mapped& m) const;
    Mapped* findMapped (int domain, int param);
    void scheduleResync (int ms);
    void scheduleString (int domain, int param, int ms);

    std::vector<std::unique_ptr<Mapped>> mapped;
    std::map<int, Mapped*> byIndex;    // AudioProcessorParameter index -> mapping
    std::map<int, Mapped*> byKey;      // DeviceLink::key -> mapping
    std::map<int, double> pendingStrings; // key -> due time
    double resyncDue = 0;
    double sendAllStage2 = 0;
    int algOverride[2] { -1, -1 };
    std::map<int, int> structural;     // last seen setup / config / effect selections (resync on change)
    double nextKeepalive = 0;

    struct Capture
    {
        bool active = false;
        double deadline = 0, lastReply = 0;
        std::set<int> expected;          // ParamValue keys still awaited
        bool wantEffect[2] { false, false };
        m300::UserPreset preset;
        std::function<void (bool, m300::UserPreset)> done;
        juce::StringArray missingNames;
    } cap;
    void captureReply (const m300::proto::Parsed&);
    void finishCapture();

    std::deque<std::function<int()>> recallSteps;  // each returns ms to wait before the next
    double recallDue = 0;
    static constexpr double kKeepaliveMs = 5000; // the 300 sends nothing unprompted; poll so ONLINE stays true

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Larp300Processor)
};
