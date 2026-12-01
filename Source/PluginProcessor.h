#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DeviceLink.h"
#include "M300Data.h"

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
    static constexpr double kKeepaliveMs = 5000; // the 300 sends nothing unprompted; poll so ONLINE stays true

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Larp300Processor)
};
