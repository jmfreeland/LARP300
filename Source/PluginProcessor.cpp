#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace m300;
using P = m300::proto::Parsed;

namespace
{
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

struct HostParamSpec { const char* id; const char* name; int domain, num, max; };
const HostParamSpec kFixedParams[] = {
    { "setup",    "Setup Select",      Run,     0, 149 },
    { "softknob", "Soft Knob",         Run,     2, 127 },
    { "bypassA",  "Bypass A",          Utility, 48, 1 },
    { "bypassB",  "Bypass B",          Utility, 49, 1 },
    { "stp10",    "Input Level 0",     Setup,   10, 25 },
    { "stp11",    "Input Level 1",     Setup,   11, 25 },
    { "stp4",     "Input Balance 0",   Setup,   4, 127 },
    { "stp5",     "Input Balance 1",   Setup,   5, 127 },
    { "stp6",     "Cascade Feedback",  Setup,   6, 198 },
    { "stp7",     "Master Mix",        Setup,   7, 127 },
    { "stp8",     "Mach A Mix",        Setup,   8, 127 },
    { "stp9",     "Mach B Mix",        Setup,   9, 127 },
    { "stp19",    "LFO Rate",          Setup,   19, 250 },
};
constexpr int kEffectSlots = 34;

// Effect slot whose host-visible text follows the algorithm currently running on the 300.
struct EffectSlotParam : juce::AudioParameterFloat
{
    using juce::AudioParameterFloat::AudioParameterFloat;
    std::function<juce::String (float)> textFn;
    juce::String getText (float v, int maxLen) const override
    {
        auto t = textFn ? textFn (v) : juce::String (v, 3);
        return maxLen > 0 ? t.substring (0, maxLen) : t;
    }
};
juce::String effectId (int mach, int i) { return juce::String (mach == 0 ? "a" : "b") + juce::String (i).paddedLeft ('0', 2); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout Larp300Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& s : kFixedParams)
    {
        if (s.max == 1)
            layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { s.id, 1 }, s.name, false));
        else
            layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { s.id, 1 }, s.name, 0, s.max, 0));
    }
    for (int mach = 0; mach < 2; ++mach)
        for (int i = 0; i < kEffectSlots; ++i)
            layout.add (std::make_unique<EffectSlotParam> (
                juce::ParameterID { effectId (mach, i), 1 },
                juce::String (mach == 0 ? "FX A " : "FX B ") + juce::String (i).paddedLeft ('0', 2),
                juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    return layout;
}

Larp300Processor::Larp300Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LARP300", createLayout())
{
    auto addMap = [this] (const juce::String& id, int domain, int num, bool norm)
    {
        auto m = std::make_unique<Mapped>();
        m->param = apvts.getParameter (id);
        m->domain = domain; m->num = num; m->normalized = norm;
        m->param->addListener (this);
        byIndex[m->param->getParameterIndex()] = m.get();
        byKey[DeviceLink::key (domain, num)] = m.get();
        mapped.push_back (std::move (m));
    };
    for (auto& s : kFixedParams) addMap (s.id, s.domain, s.num, false);
    for (int mach = 0; mach < 2; ++mach)
        for (int i = 0; i < kEffectSlots; ++i)
            addMap (effectId (mach, i), mach == 0 ? EffectA : EffectB, i, true);

    // Host-visible text for effect slots: "RTIM 2.0s" using the 300's own strings when known.
    for (auto& m : mapped)
    {
        m->lastSent = hostToDevice (*m);
        if (auto* ep = dynamic_cast<EffectSlotParam*> (m->param))
        {
            auto* mp = m.get();
            ep->textFn = [this, mp] (float v) -> juce::String
            {
                const int machine = mp->domain - EffectA;
                const auto* alg = algorithm (algorithmFor (machine));
                const auto* def = alg ? alg->find (mp->num) : nullptr;
                if (def == nullptr) return "--";
                const int iv = juce::roundToInt (v * (float) def->max);
                juce::String val;
                if (iv == link.getValue (mp->domain, mp->num, -1)) val = link.getString (mp->domain, mp->num);
                if (val.isEmpty()) val = formatValue (*def, iv, config(), alg);
                return def->shortName + " " + val;
            };
        }
    }

    link.onMessage = [this] (const P& p) { onDeviceMessage (p); };
    startTimer (10);
}

Larp300Processor::~Larp300Processor()
{
    stopTimer();
    link.onMessage = nullptr;
    for (auto& m : mapped) m->param->removeListener (this);
}

bool Larp300Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == l.getMainInputChannelSet()
        && ! l.getMainOutputChannelSet().isDisabled();
}

void Larp300Processor::processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer& midi)
{
    // Audio passes straight through; the plugin only controls the hardware.
    midi.clear();
    if (link.routeViaHost.load()) link.popHostMessages (midi);
}

juce::AudioProcessorEditor* Larp300Processor::createEditor() { return new Larp300Editor (*this); }

// ---------------------------------------------------------------- Model helpers
int Larp300Processor::config() const { return juce::jlimit (0, 2, link.getValue (Setup, 12, 0)); }

int Larp300Processor::algorithmFor (int machine) const
{
    machine = juce::jlimit (0, 1, machine);
    if (algOverride[machine] >= 0) return algOverride[machine];
    const int a = link.getAlgorithm (machine);
    if (a >= 0) return a;
    return effectAlgorithmForIndex (link.getValue (Setup, machine == 0 ? 13 : 14, -1));
}

void Larp300Processor::setAlgorithmOverride (int machine, int alg) { algOverride[juce::jlimit (0, 1, machine)] = alg; }

int Larp300Processor::maxFor (int domain, int param) const
{
    switch (domain)
    {
        case Utility: { auto it = utilParams().find (param); return it == utilParams().end() ? 127 : it->second.max; }
        case Run: return param == 2 ? 127 : 149;
        case Setup: { auto it = setupParams().find (param); return it == setupParams().end() ? 127 : it->second.max; }
        case EffectA: case EffectB:
        {
            if (auto* a = algorithm (algorithmFor (domain - EffectA)))
                if (auto* d = a->find (param)) return d->max;
            return 0;
        }
        case ModA: case ModB: { auto it = modParams().find (param); return it == modParams().end() ? 127 : it->second.max; }
        default: return 127;
    }
}

int Larp300Processor::hostToDevice (const Mapped& m) const
{
    const float v = m.param->getValue();
    if (m.normalized)
    {
        const int mx = maxFor (m.domain, m.num);
        return mx > 0 ? juce::roundToInt (v * (float) mx) : -1;
    }
    return juce::roundToInt (m.param->convertFrom0to1 (v));
}

Larp300Processor::Mapped* Larp300Processor::findMapped (int domain, int param)
{
    auto it = byKey.find (DeviceLink::key (domain, param));
    return it == byKey.end() ? nullptr : it->second;
}

// ---------------------------------------------------------------- Host -> device
void Larp300Processor::parameterValueChanged (int index, float)
{
    auto it = byIndex.find (index);
    if (it != byIndex.end()) it->second->dirty = true; // flushed on the message thread
}

void Larp300Processor::userSet (int domain, int param, int value)
{
    value = juce::jlimit (0, juce::jmax (0, maxFor (domain, param)), value);
    if (auto* m = findMapped (domain, param))
    {
        const float norm = m->normalized ? (float) value / (float) juce::jmax (1, maxFor (domain, param))
                                         : m->param->convertTo0to1 ((float) value);
        m->param->beginChangeGesture();
        m->param->setValueNotifyingHost (norm);
        m->param->endChangeGesture();
    }
    else
        link.sendParam (domain, param, value);

    link.setLocalValue (domain, param, value, true);
    scheduleString (domain, param, 120);

    if ((domain == Run && param == 0) || (domain == Setup && (param == 12 || param == 13 || param == 14)))
        scheduleResync (700);
}

void Larp300Processor::timerCallback()
{
    const double t = nowMs();

    for (auto& m : mapped)
    {
        if (! m->dirty.exchange (false)) continue;
        const int v = hostToDevice (*m);
        if (v < 0 || v == m->lastSent) continue;
        m->lastSent = v;
        link.sendParam (m->domain, m->num, v);
        scheduleString (m->domain, m->num, 150);
        if (m->domain == Run && m->num == 0) scheduleResync (900);
    }

    for (auto it = pendingStrings.begin(); it != pendingStrings.end();)
    {
        if (it->second <= t)
        {
            const int domain = it->first >> 8, param = it->first & 0xFF;
            const bool longForm = (domain == Run && param == 0) || (domain == Setup && (param == 13 || param == 14));
            link.requestValueString (domain, param, longForm);
            it = pendingStrings.erase (it);
        }
        else ++it;
    }

    if (resyncDue > 0 && t >= resyncDue) { resyncDue = 0; resync(); }

    if (cap.active)
    {
        const bool complete = cap.expected.empty() && ! cap.wantEffect[0] && ! cap.wantEffect[1];
        const bool stalled = t - cap.lastReply > 1500.0;      // the 300 stopped answering
        if (complete || stalled || t >= cap.deadline) finishCapture();
    }

    while (! recallSteps.empty() && t >= recallDue)
    {
        auto step = std::move (recallSteps.front());
        recallSteps.pop_front();
        recallDue = t + step();
        if (recallDue > t) break;
    }

    // Keepalive: the 300 never transmits on its own, so poll the current setup. This keeps the
    // ONLINE indicator alive and catches front-panel setup changes even with automation OFF.
    if (t >= nextKeepalive)
    {
        nextKeepalive = t + kKeepaliveMs;
        if (link.hasOutput()) link.requestValue (Run, 0, true);
    }

    if (sendAllStage2 > 0 && t >= sendAllStage2)
    {
        sendAllStage2 = 0;
        for (auto& m : mapped)
        {
            if (m->domain == Run && m->num == 0) continue;
            const int v = hostToDevice (*m);
            if (v < 0) continue;
            m->lastSent = v;
            link.sendParam (m->domain, m->num, v);
        }
        scheduleResync (1500);
    }
}

void Larp300Processor::scheduleResync (int ms) { resyncDue = nowMs() + ms; }
void Larp300Processor::scheduleString (int domain, int param, int ms) { pendingStrings[DeviceLink::key (domain, param)] = nowMs() + ms; }

void Larp300Processor::resync()
{
    algOverride[0] = algOverride[1] = -1;
    link.setAlgorithm (0, -1);
    link.setAlgorithm (1, -1);
    link.sendInquiry();
    link.requestValue (Run, 0);
    for (int p : { 12, 13, 14, 4, 5, 6, 7, 8, 9, 10, 11, 18, 19 }) link.requestValue (Setup, p);
    link.request (EffectA, proto::OpActiveEffect);
    link.request (EffectB, proto::OpActiveEffect);
    for (int p : { 48, 49, 7, 8 }) link.requestValue (Utility, p);
    link.requestValue (Run, 2);
}

void Larp300Processor::requestPage (int domain, const Slots& slots)
{
    for (int s : slots)
        if (s >= 0 && s < 128) // skip console-only virtual slots
        {
            link.requestValue (domain, s);
            link.requestValueString (domain, s, false);
        }
}

void Larp300Processor::sendAll()
{
    if (auto* m = findMapped (Run, 0))
    {
        const int v = hostToDevice (*m);
        m->lastSent = v;
        link.sendParam (Run, 0, v);
    }
    sendAllStage2 = nowMs() + 1200; // let the setup load before pushing parameters
}

void Larp300Processor::applyPorts (const juce::String& inId, const juce::String& outId)
{
    link.openInput (inId);
    link.openOutput (outId);
    scheduleResync (300);
}

// ---------------------------------------------------------------- Device -> host
void Larp300Processor::pushFromDevice (int domain, int param, int value)
{
    auto* m = findMapped (domain, param);
    if (m == nullptr) return;
    float norm;
    if (m->normalized)
    {
        const int mx = maxFor (domain, param);
        if (mx <= 0) return;
        norm = juce::jlimit (0.0f, 1.0f, (float) value / (float) mx);
    }
    else norm = m->param->convertTo0to1 ((float) value);
    m->lastSent = value;           // suppress echo back to the 300
    m->param->setValueNotifyingHost (norm);
    m->dirty = false;
}

void Larp300Processor::onDeviceMessage (const P& p)
{
    if (cap.active) captureReply (p);
    switch (p.kind)
    {
        case P::ParamValue:
        {
            int param = p.param;
            if (param < 0) break;
            pushFromDevice (p.domain, param, p.value);
            // Front-panel setup/effect/config change => re-read everything. Only on an actual
            // change: resync itself requests these values, so resyncing on every reply would loop.
            if ((p.domain == Run && param == 0) || (p.domain == Setup && (param == 12 || param == 13 || param == 14)))
            {
                const int k = DeviceLink::key (p.domain, param);
                auto it = structural.find (k);
                const bool first = it == structural.end();
                const bool changed = ! first && it->second != p.value;
                structural[k] = p.value;
                if (changed) scheduleResync (600);
                else if (first && p.domain == Setup && param == 12 && p.value > 0)
                    link.request (EffectB, proto::OpActiveEffect);   // resync could not ask yet
            }
            break;
        }
        case P::ActiveEffect:
            for (size_t i = 0; i < p.paramValues.size() && i < (size_t) kEffectSlots; ++i)
                pushFromDevice (p.domain, (int) i, p.paramValues[i]);
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- Local library
void Larp300Processor::capture (std::function<void (bool, UserPreset)> done)
{
    if (cap.active) { if (done) done (false, {}); return; }
    cap.active = true;
    cap.done = std::move (done);
    cap.expected.clear();
    cap.missingNames.clear();
    cap.preset = {};
    const double t = nowMs();
    cap.lastReply = t;
    cap.deadline = t + 8000;

    // Effect B / Mod B exist only in a split config (asking in Single raises MIDI GENERAL ERROR)
    const bool split = link.getValue (Setup, 12, 0) > 0;
    auto ask = [this] (int d, int p) { cap.expected.insert (DeviceLink::key (d, p)); link.requestValue (d, p, true); };
    ask (Run, 0);
    for (auto& kv : setupParams()) ask (Setup, kv.first);
    for (auto& kv : modParams()) ask (ModA, kv.first);
    if (split) for (auto& kv : modParams()) ask (ModB, kv.first);
    cap.wantEffect[0] = true;
    cap.wantEffect[1] = split;
    link.request (EffectA, proto::OpActiveEffect);
    if (split) link.request (EffectB, proto::OpActiveEffect);
    link.addLog ("== capturing " + juce::String ((int) cap.expected.size()) + " values + active effect"
                 + juce::String (split ? "s" : ""));
}

void Larp300Processor::captureReply (const P& p)
{
    if (p.kind == P::ParamValue && p.param >= 0)
    {
        const int k = DeviceLink::key (p.domain, p.param);
        if (cap.expected.erase (k) == 0) return;
        cap.preset.values[k] = p.value;
        cap.lastReply = nowMs();
    }
    else if (p.kind == P::ActiveEffect && (p.domain == EffectA || p.domain == EffectB))
    {
        const int m = p.domain - EffectA;
        if (! cap.wantEffect[m]) return;
        cap.wantEffect[m] = false;
        cap.lastReply = nowMs();
        (m == 0 ? cap.preset.algA : cap.preset.algB) = p.algorithm;
        // Only parameters the algorithm defines: setting an undefined one is an error on the 300.
        if (auto* alg = algorithm (p.algorithm))
            for (auto& d : alg->params)
                if (juce::isPositiveAndBelow (d.num, (int) p.paramValues.size()))
                    cap.preset.values[DeviceLink::key (p.domain, d.num)] = p.paramValues[(size_t) d.num];
    }
}

void Larp300Processor::finishCapture()
{
    auto& pr = cap.preset;
    for (int k : cap.expected)
    {
        const int d = k >> 8, n = k & 0xFF;
        const char* dn[] { "Util", "Run", "Setup", "EffA", "EffB", "ModA", "ModB" };
        cap.missingNames.add (juce::String (juce::isPositiveAndBelow (d, 7) ? dn[d] : "?") + " " + juce::String (n));
    }
    for (int m = 0; m < 2; ++m) if (cap.wantEffect[m]) cap.missingNames.add (m == 0 ? "Active Effect A" : "Active Effect B");

    auto take = [&pr] (int d, int n) { auto it = pr.values.find (DeviceLink::key (d, n)); int v = -1;
                                       if (it != pr.values.end()) { v = it->second; pr.values.erase (it); } return v; };
    pr.baseSetup = take (Run, 0);
    pr.config = juce::jmax (0, take (Setup, 12));
    pr.effA = take (Setup, 13);
    pr.effB = take (Setup, 14);
    if (pr.config == 0) pr.effB = -1;

    // Must have: where to start from, what runs, and the effect parameters.
    const bool ok = pr.baseSetup >= 0 && pr.effA >= 0 && pr.algA >= 0 && ! cap.wantEffect[0];
    link.addLog ("== capture " + juce::String (ok ? "complete: " : "FAILED: ") + juce::String ((int) pr.values.size())
                 + " values" + (cap.missingNames.isEmpty() ? juce::String() : ", no reply for " + cap.missingNames.joinIntoString (", ")));
    cap.active = false;
    auto done = std::move (cap.done);
    cap.done = nullptr;
    if (done) done (ok, pr);
}

void Larp300Processor::recall (const UserPreset& preset)
{
    if (preset.baseSetup < 0) return;
    recallSteps.clear();
    const auto p = preset;

    // 1. load the base setup; forget what we knew of config/effects so step 2 compares fresh replies
    recallSteps.push_back ([this, p]
    {
        link.addLog ("== recall '" + p.name + "' over " + setupLabel (p.baseSetup));
        // Always send it, even when that setup is already running: it discards edits on the unit
        // so the values below land on a known base. (userSet would skip an unchanged value.)
        link.sendParam (Run, 0, p.baseSetup);
        pushFromDevice (Run, 0, p.baseSetup);            // host parameter follows, without an echo
        structural[DeviceLink::key (Run, 0)] = p.baseSetup;
        for (int n : { 12, 13, 14 }) link.setLocalValue (Setup, n, -1);
        scheduleResync (700);                            // re-reads config / effects for steps 2-3
        return 1500;
    });
    // 2. config, if the snapshot changed it from the base setup's
    recallSteps.push_back ([this, p]
    {
        if (link.getValue (Setup, 12, -1) == p.config) return 0;
        link.sendParam (Setup, 12, p.config);          // (sendParam also updates the local model)
        for (int n : { 13, 14 }) { link.setLocalValue (Setup, n, -1); link.requestValue (Setup, n); }
        return 1200;
    });
    // 3. effect selections
    recallSteps.push_back ([this, p]
    {
        bool sent = false;
        auto pick = [&] (int n, int v)
        {
            if (v < 0 || link.getValue (Setup, n, -1) == v) return;
            link.sendParam (Setup, n, v);
            sent = true;
        };
        pick (13, p.effA);
        if (p.config > 0) pick (14, p.effB);
        return sent ? 1200 : 0;
    });
    // 4. every captured value
    recallSteps.push_back ([this, p]
    {
        // Setup, then Mod, then Effect: setting a patch re-applies it to its destination, so the
        // effect parameters go last or a patch would overwrite them.
        int n = 0;
        for (int d : { (int) Setup, (int) ModA, (int) ModB, (int) EffectA, (int) EffectB })
        {
            if (p.config == 0 && (d == EffectB || d == ModB)) continue;
            for (auto& [k, v] : p.values)
                if ((k >> 8) == d) { link.sendParam (d, k & 0xFF, v); ++n; }
        }
        link.addLog ("== recall sent " + juce::String (n) + " values");
        return 400;
    });
    // 5. read everything back so the console and host parameters follow
    recallSteps.push_back ([this] { scheduleResync (600); return 0; });
    recallDue = 0;
}

// ---------------------------------------------------------------- State
void Larp300Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("midiIn", link.inputId(), nullptr);
    state.setProperty ("midiOut", link.outputId(), nullptr);
    state.setProperty ("sysCh", link.sysChannel.load(), nullptr);
    state.setProperty ("nrpn", link.useNrpn.load(), nullptr);
    state.setProperty ("viaHost", link.routeViaHost.load(), nullptr);
    state.setProperty ("gapMs", link.gapMs.load(), nullptr);
    state.setProperty ("uiMachine", uiMachine, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Larp300Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;

    link.sysChannel = (int) state.getProperty ("sysCh", 0);
    link.useNrpn = (bool) state.getProperty ("nrpn", false);
    link.routeViaHost = (bool) state.getProperty ("viaHost", false);
    link.gapMs = (int) state.getProperty ("gapMs", 12);
    uiMachine = (int) state.getProperty ("uiMachine", 0);

    apvts.replaceState (state);
    // Restoring a session must not blast the hardware; use SEND ALL for that.
    for (auto& m : mapped) { m->dirty = false; m->lastSent = hostToDevice (*m); }

    applyPorts (state.getProperty ("midiIn").toString(), state.getProperty ("midiOut").toString());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Larp300Processor(); }
