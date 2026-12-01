#include "DeviceLink.h"

using namespace m300;

DeviceLink::DeviceLink() : juce::Thread ("LARP300 MIDI Out")
{
    model.display = juce::String::repeatedString (" ", 40);
    startThread();
}

DeviceLink::~DeviceLink()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (1000);
    cancelPendingUpdate();
    const juce::ScopedLock sl (portLock);
    if (input) input->stop();
    input.reset();
    output.reset();
}

bool DeviceLink::openInput (const juce::String& id)
{
    const juce::ScopedLock sl (portLock);
    if (input) { input->stop(); input.reset(); }
    inId = id;
    if (id.isEmpty()) return true;
    input = juce::MidiInput::openDevice (id, this);
    if (input) { input->start(); addLog ("MIDI IN  opened: " + input->getName()); return true; }
    addLog ("MIDI IN  failed to open");
    return false;
}

bool DeviceLink::openOutput (const juce::String& id)
{
    const juce::ScopedLock sl (portLock);
    output.reset();
    outId = id;
    if (id.isEmpty()) return true;
    output = juce::MidiOutput::openDevice (id);
    addLog (output ? "MIDI OUT opened: " + output->getName() : juce::String ("MIDI OUT failed to open"));
    return output != nullptr;
}

bool DeviceLink::hasOutput() const
{
    const juce::ScopedLock sl (portLock);
    return output != nullptr || routeViaHost.load();
}

// ---------------------------------------------------------------- Outgoing
void DeviceLink::sendParam (int domain, int param, int value)
{
    setLocalValue (domain, param, value, true);
    if (! reachable (domain)) return;
    {
        const juce::ScopedLock sl (queueLock);
        const int k = key (domain, param);
        if (pendingParams.find (k) == pendingParams.end()) pendingParamOrder.push_back (k);
        pendingParams[k] = value;
    }
    wake.signal();
}

bool DeviceLink::reachable (int domain) const
{
    if (domain != 4 && domain != 6) return true;                 // Effect B, Mod B
    const juce::ScopedLock sl (modelLock);
    auto it = model.values.find (key (2, 12));                   // Setup 12 = machine config
    return it != model.values.end() && it->second > 0;
}

void DeviceLink::request (int domain, int opcode, int arg, bool withArg)
{
    if (! reachable (domain)) return;
    sendRaw (proto::request (sysChannel.load(), domain, opcode, arg, withArg));
}

void DeviceLink::requestValue (int domain, int param, bool quiet)
{
    if (! reachable (domain)) return;
    {
        const juce::ScopedLock sl (modelLock);
        valueRequestFifo.push_back (key (domain, param));
        while (valueRequestFifo.size() > 64) valueRequestFifo.pop_front();
        if (quiet) ++quietReplies[key (domain, param)];
    }
    sendRaw (proto::request (sysChannel.load(), domain, proto::OpParamValue, param, true), quiet);
}

void DeviceLink::requestValueString (int domain, int param, bool longForm)
{
    if (! proto::stringRequestSupported (domain, longForm)) return; // would raise an error on the 300
    request (domain, longForm ? proto::OpValueLong : proto::OpValueShort, param, true);
}

void DeviceLink::sendInquiry() { sendRaw (proto::deviceInquiry (sysChannel.load())); }

void DeviceLink::sendRaw (const juce::MidiMessage& m, bool quiet)
{
    {
        const juce::ScopedLock sl (queueLock);
        if (queue.size() > 2000) queue.pop_front();
        queue.push_back ({ m, quiet });
    }
    wake.signal();
}

void DeviceLink::run()
{
    while (! threadShouldExit())
    {
        juce::MidiMessage next;
        bool have = false, quiet = false;
        {
            const juce::ScopedLock sl (queueLock);
            // Parameter sets take priority so faders feel immediate.
            if (! pendingParamOrder.empty())
            {
                const int k = pendingParamOrder.front();
                pendingParamOrder.pop_front();
                auto it = pendingParams.find (k);
                if (it != pendingParams.end())
                {
                    const int domain = k >> 8, param = k & 0xFF, value = it->second;
                    pendingParams.erase (it);
                    if (useNrpn.load())
                    {
                        // NRPN goes out on the machine/system channel: 99, 98, 6, 38 in order
                        auto ccs = proto::nrpn (sysChannel.load() + 1, domain, param, value);
                        for (int i = (int) ccs.size() - 1; i >= 1; --i) queue.push_front ({ ccs[(size_t) i], false });
                        next = ccs[0];
                    }
                    else next = proto::paramSet (sysChannel.load(), domain, param, value);
                    have = true;
                }
            }
            if (! have && ! queue.empty())
            {
                next = queue.front().m;
                quiet = queue.front().quiet;
                queue.pop_front();
                have = true;
            }
        }
        if (have)
        {
            transmit (next, quiet);
            wait (juce::jmax (1, gapMs.load()));
        }
        else
            wake.wait (50);
    }
}

void DeviceLink::transmit (const juce::MidiMessage& m, bool quiet)
{
    {
        const juce::ScopedLock sl (portLock);
        if (output) output->sendMessageNow (m);
    }
    if (routeViaHost.load())
    {
        const juce::ScopedLock sl (hostLock);
        if (hostOut.size() < 4096) hostOut.push_back (m);
    }
    {
        const juce::ScopedLock sl (modelLock);
        ++model.txCount;
    }
    if (! quiet) addLog ("-> " + proto::toHex (m.getRawData(), m.getRawDataSize()));
}

void DeviceLink::popHostMessages (juce::MidiBuffer& out)
{
    const juce::ScopedTryLock sl (hostLock);
    if (! sl.isLocked()) return;
    for (auto& m : hostOut) out.addEvent (m, 0);
    hostOut.clear();
}

// ---------------------------------------------------------------- Incoming
void DeviceLink::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    if (! m.isSysEx()) return; // controllers etc. are not needed for the editor
    {
        const juce::ScopedLock sl (inboxLock);
        if (inbox.size() < 4096) inbox.push_back (m);
    }
    triggerAsyncUpdate();
}

void DeviceLink::handleAsyncUpdate()
{
    std::vector<juce::MidiMessage> msgs;
    {
        const juce::ScopedLock sl (inboxLock);
        msgs.swap (inbox);
    }
    for (auto& m : msgs)
    {
        auto p = proto::parse (m.getSysExData(), m.getSysExDataSize());
        bool quiet = false;
        if (p.kind == proto::Parsed::ParamValue && p.param >= 0)
        {
            const juce::ScopedLock sl (modelLock);
            auto it = quietReplies.find (key (p.domain, p.param));
            if (it != quietReplies.end())
            {
                quiet = true;
                if (--it->second <= 0) quietReplies.erase (it);
            }
        }
        if (! quiet) addLog ("<- " + proto::toHex (m.getRawData(), m.getRawDataSize()));
        apply (p);
        if (onMessage) onMessage (p);
    }
}

void DeviceLink::apply (const proto::Parsed& p)
{
    using P = proto::Parsed;
    const juce::ScopedLock sl (modelLock);
    ++model.rxCount;
    model.lastRx = juce::Time::getMillisecondCounterHiRes();
    if (p.kind != P::Unknown && p.kind != P::None) model.online = true;

    switch (p.kind)
    {
        case P::Inquiry:
            model.deviceName = p.familyMember;
            model.softwareRev = p.softwareRev;
            break;
        case P::ParamValue:
        {
            int k = p.param >= 0 ? key (p.domain, p.param) : -1;
            if (p.param < 0 && ! valueRequestFifo.empty()) k = valueRequestFifo.front();
            if (! valueRequestFifo.empty() && (k == valueRequestFifo.front())) valueRequestFifo.pop_front();
            if (k >= 0) model.values[k] = p.value;
            break;
        }
        case P::ValueString:
            if (p.opcode == proto::OpValueLong) model.longStrings[key (p.domain, p.param)] = p.text;
            else model.strings[key (p.domain, p.param)] = p.text;
            break;
        case P::ParamLimit:
            model.limits[key (p.domain, p.param)] = p.value;
            break;
        case P::Meter:
            model.meterL = p.meterL; model.meterR = p.meterR;
            model.meterMax = juce::jmax (model.meterMax, p.meterL, p.meterR);
            break;
        case P::ActiveEffect:
        {
            const int mach = p.domain == 4 ? 1 : 0;
            model.algorithm[mach] = p.algorithm;
            model.effectName[mach] = p.name;
            for (size_t i = 0; i < p.paramValues.size(); ++i)
                model.values[key (p.domain, (int) i)] = p.paramValues[i];
            break;
        }
        case P::DisplayText:
        {
            juce::String d = model.display.paddedRight (' ', 40).substring (0, 40);
            if (p.displayOp == 0)
                d = d.substring (0, p.column) + p.text + d.substring (juce::jmin (40, p.column + p.text.length()));
            else if (p.displayOp == 3)
                d = d.substring (0, p.column) + juce::String::repeatedString (" ", juce::jmax (0, p.value))
                    + d.substring (juce::jmin (40, p.column + p.value));
            model.display = d.paddedRight (' ', 40).substring (0, 40);
            model.displayValid = true;
            break;
        }
        default: break;
    }
    ++modelVersion;
}

// ---------------------------------------------------------------- Model
DeviceLink::Snapshot DeviceLink::snapshot() const
{
    const juce::ScopedLock sl (modelLock);
    return model;
}

int DeviceLink::getValue (int domain, int param, int fallback) const
{
    const juce::ScopedLock sl (modelLock);
    auto it = model.values.find (key (domain, param));
    return it == model.values.end() ? fallback : it->second;
}

void DeviceLink::setLocalValue (int domain, int param, int value, bool clearString)
{
    const juce::ScopedLock sl (modelLock);
    model.values[key (domain, param)] = value;
    if (clearString)
    {
        model.strings.erase (key (domain, param));
        model.longStrings.erase (key (domain, param));
    }
    ++modelVersion;
}

juce::String DeviceLink::getString (int domain, int param) const
{
    const juce::ScopedLock sl (modelLock);
    auto it = model.strings.find (key (domain, param));
    return it == model.strings.end() ? juce::String() : it->second;
}

void DeviceLink::setAlgorithm (int machine, int alg)
{
    const juce::ScopedLock sl (modelLock);
    model.algorithm[juce::jlimit (0, 1, machine)] = alg;
    ++modelVersion;
}

int DeviceLink::getAlgorithm (int machine) const
{
    const juce::ScopedLock sl (modelLock);
    return model.algorithm[juce::jlimit (0, 1, machine)];
}

void DeviceLink::addLog (const juce::String& s)
{
    const juce::ScopedLock sl (modelLock);
    model.log.add (juce::Time::getCurrentTime().formatted ("%H:%M:%S ") + s);
    if (model.log.size() > 300) model.log.removeRange (0, model.log.size() - 300);
    ++modelVersion;
}
