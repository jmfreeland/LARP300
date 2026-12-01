// Owns the hardware MIDI connection to the Lexicon 300, a paced outgoing queue,
// incoming SysEx parsing and a thread-safe model of the unit's state.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <deque>
#include <map>
#include <set>
#include "M300Protocol.h"

class DeviceLink : private juce::MidiInputCallback,
                   private juce::Thread,
                   private juce::AsyncUpdater
{
public:
    DeviceLink();
    ~DeviceLink() override;

    // ---- Ports -------------------------------------------------------------
    bool openInput (const juce::String& identifier);
    bool openOutput (const juce::String& identifier);
    juce::String inputId() const  { return inId; }
    juce::String outputId() const { return outId; }
    bool hasOutput() const;

    // ---- Settings ----------------------------------------------------------
    std::atomic<int>  sysChannel { 0 };      // 0-15 (300 "System" channel)
    std::atomic<bool> useNrpn { false };     // send parameter changes as NRPN instead of SysEx
    std::atomic<bool> routeViaHost { false };// also emit messages from the plugin's MIDI output
    std::atomic<int>  gapMs { 12 };          // minimum gap between outgoing messages

    // ---- Outgoing ----------------------------------------------------------
    void sendParam (int domain, int param, int value);     // coalesced
    void request (int domain, int opcode, int arg = 0, bool withArg = false);
    void requestValue (int domain, int param, bool quiet = false); // quiet: keep it (and its reply) out of the log
    void requestValueString (int domain, int param, bool longForm = false);
    void sendInquiry();
    void sendRaw (const juce::MidiMessage& m, bool quiet = false);
    void popHostMessages (juce::MidiBuffer& out); // audio thread, non-blocking

    // ---- Model -------------------------------------------------------------
    static int key (int domain, int param) { return (domain << 8) | (param & 0xFF); }

    struct Snapshot
    {
        std::map<int, int> values;
        std::map<int, juce::String> strings;      // short value strings from the 300
        std::map<int, juce::String> longStrings;  // long value strings
        std::map<int, int> limits;
        bool online = false;
        juce::String deviceName, softwareRev;
        int algorithm[2] { -1, -1 };
        juce::String effectName[2];
        int meterL = 0, meterR = 0, meterMax = 1;
        juce::String display;                     // 40 chars (2 x 20) mirror of the 300
        bool displayValid = false;
        int rxCount = 0, txCount = 0;
        double lastRx = 0;
        juce::StringArray log;
    };
    Snapshot snapshot() const;
    juce::uint32 version() const { return modelVersion.load(); }

    int  getValue (int domain, int param, int fallback = -1) const;
    void setLocalValue (int domain, int param, int value, bool clearString = true);
    juce::String getString (int domain, int param) const;
    void setAlgorithm (int machine, int alg);
    int  getAlgorithm (int machine) const;

    // Called on the message thread for every parsed incoming message.
    std::function<void (const m300::proto::Parsed&)> onMessage;

    void addLog (const juce::String& s);

    // Feed a message through the normal receive path (tests / tools; any thread).
    void injectIncoming (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); }

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void run() override;
    void handleAsyncUpdate() override;
    void transmit (const juce::MidiMessage& m, bool quiet);
    // Effect B / Mod B exist only in a split config. In Single (or before the config is known) the
    // 300 ignores requests to them and shows "MIDI GENERAL ERROR", so they are not sent.
    bool reachable (int domain) const;
    void apply (const m300::proto::Parsed& p);

    juce::String inId, outId;
    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;
    mutable juce::CriticalSection portLock;

    juce::CriticalSection queueLock;
    struct Out { juce::MidiMessage m; bool quiet = false; };
    std::deque<Out> queue;
    std::map<int, int> quietReplies;      // key -> outstanding quiet value requests (message thread + sender)
    std::map<int, int> pendingParams;     // key -> value (coalesced)
    std::deque<int> pendingParamOrder;
    juce::WaitableEvent wake;

    juce::CriticalSection hostLock;
    std::vector<juce::MidiMessage> hostOut;

    juce::CriticalSection inboxLock;
    std::vector<juce::MidiMessage> inbox;

    mutable juce::CriticalSection modelLock;
    Snapshot model;
    std::deque<int> valueRequestFifo;     // keys of outstanding ParamValue requests
    std::atomic<juce::uint32> modelVersion { 0 };
};
