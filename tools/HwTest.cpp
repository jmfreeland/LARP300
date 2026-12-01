// Hardware test: drives the real Larp300Processor / DeviceLink against a connected Lexicon 300.
//
//   LARP300HwTest --list                       list MIDI ports with their indexes
//   LARP300HwTest --port 10 [--ch 1]           read-only checks (in and out index the same)
//   LARP300HwTest --in 10 --out 10 --ch 1 --write [--nrpn] [--soak 30] [--tables] [--verbose]
//
//   --write    also change one Effect A parameter by one step, verify it, then restore it
//   --nrpn     run the write check using NRPN instead of SysEx
//   --library  capture the running state like SAVE CURRENT; with --write, also recall it and re-capture
//   --tables   compare every Effect A / Setup parameter limit the 300 reports with M300Data
//   --soak N   seconds to idle while checking the unit stays ONLINE (default 25, 0 = skip)
//   --verbose  print the full MIDI log at the end (paste replies into tests/Fixtures.h)
//
// Exit code 0 = all checks passed. WARN lines are informational (e.g. table mismatches).
#include "../Source/PluginProcessor.h"
#include <iostream>

using namespace m300;

namespace
{
int fails = 0, warns = 0;
void pass (const juce::String& s) { std::cout << "PASS  " << s << "\n"; }
void fail (const juce::String& s) { ++fails; std::cout << "FAIL  " << s << "\n"; }
void warn (const juce::String& s) { ++warns; std::cout << "WARN  " << s << "\n"; }
void info (const juce::String& s) { std::cout << "      " << s << "\n"; }

void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
bool waitFor (std::function<bool()> pred, int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (juce::Time::getMillisecondCounter() < end) { if (pred()) return true; pump (20); }
    return pred();
}
bool isOnline (const DeviceLink::Snapshot& s)
{
    // same rule as the editor's ONLINE indicator
    return s.online && (juce::Time::getMillisecondCounterHiRes() - s.lastRx) < 20000.0;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);
    auto opt = [&] (const char* name, int def)
    {
        const int i = args.indexOf (name);
        return i >= 0 && i + 1 < args.size() ? args[i + 1].getIntValue() : def;
    };

    const auto ins = juce::MidiInput::getAvailableDevices();
    const auto outs = juce::MidiOutput::getAvailableDevices();
    const int port = opt ("--port", -1);
    const int inIdx = opt ("--in", port), outIdx = opt ("--out", port);

    if (args.contains ("--list") || inIdx < 0 || outIdx < 0)
    {
        for (int i = 0; i < ins.size(); ++i)  std::cout << "IN  " << i << ": " << ins[i].name << "  [" << ins[i].identifier << "]\n";
        for (int i = 0; i < outs.size(); ++i) std::cout << "OUT " << i << ": " << outs[i].name << "  [" << outs[i].identifier << "]\n";
        if (! args.contains ("--list")) std::cout << "\nusage: LARP300HwTest --port N | --in N --out N  [--ch 1-16] [--write] [--nrpn] [--tables] [--library] [--soak S] [--verbose]\n";
        return args.contains ("--list") ? 0 : 2;
    }
    if (! juce::isPositiveAndBelow (inIdx, ins.size()) || ! juce::isPositiveAndBelow (outIdx, outs.size()))
    {
        std::cout << "port index out of range (use --list)\n";
        return 2;
    }

    Larp300Processor proc;
    auto& link = proc.link;
    link.sysChannel = juce::jlimit (1, 16, opt ("--ch", 1)) - 1;
    std::cout << "300 on IN " << inIdx << " / OUT " << outIdx << ", system channel " << link.sysChannel.load() + 1 << "\n\n";

    // 1. ports -------------------------------------------------------------------------
    const bool inOk = link.openInput (ins[inIdx].identifier);
    const bool outOk = link.openOutput (outs[outIdx].identifier);
    if (inOk && outOk) pass ("ports open"); else { fail ("could not open ports"); return 1; }

    // 2. inquiry -------------------------------------------------------------------------
    link.sendInquiry();
    if (waitFor ([&] { return link.snapshot().deviceName.isNotEmpty(); }, 1500))
        pass ("device inquiry answered: " + link.snapshot().deviceName + "  rev '" + link.snapshot().softwareRev + "'");
    else
    {
        fail ("no inquiry reply. Check cables (300 OUT -> interface IN), port, and that SYS CH = the 300's System channel");
        std::cout << "\nNothing else can work without replies; stopping.\n";
        return 1;
    }

    // 3. resync: what the plugin does on connect ------------------------------------------
    proc.resync();
    waitFor ([&] { return link.getAlgorithm (0) >= 0 && link.getValue (Setup, 14, -1) >= 0; }, 4000);
    pump (500);
    {
        const auto s = link.snapshot();
        const int setup = link.getValue (Run, 0), cfg = link.getValue (Setup, 12), effA = link.getValue (Setup, 13);
        if (setup >= 0) pass ("current setup read: index " + juce::String (setup) + " (" + setupLabel (setup) + ")");
        else fail ("current setup (Run 0) not read");
        if (cfg >= 0) pass ("config read: " + juce::String (cfg) + " (" + configNames()[cfg] + ")");
        else fail ("config (Setup 12) not read");
        if (effA >= 0) pass ("effect A selection read: " + juce::String (effA));
        else fail ("effect A selection (Setup 13) not read");
        if (s.algorithm[0] >= 0 && s.effectName[0].isNotEmpty())
            pass ("active effect A: '" + s.effectName[0] + "', algorithm " + juce::String (s.algorithm[0])
                  + (algorithm (s.algorithm[0]) ? " (" + algorithm (s.algorithm[0])->name + ")" : juce::String (" (UNKNOWN to M300Data)")));
        else fail ("active effect A bulk not received/parsed");
        if (cfg > 0)
        {
            if (s.algorithm[1] >= 0) pass ("active effect B: '" + s.effectName[1] + "', algorithm " + juce::String (s.algorithm[1]));
            else fail ("active effect B bulk not received/parsed (split config)");
        }
    }

    const auto* alg = algorithm (link.getAlgorithm (0));
    if (alg == nullptr) { fail ("effect A algorithm unknown; skipping parameter checks"); }
    else
    {
        // 4. single reads agree with the bulk dump ----------------------------------------
        std::map<int, int> bulk;
        for (auto& d : alg->params) bulk[d.num] = link.getValue (EffectA, d.num, -1);
        for (auto& d : alg->params) link.requestValue (EffectA, d.num);
        pump (alg->params.size() * 40 + 600);
        int agree = 0, missing = 0;
        juce::StringArray diffs;
        for (auto& d : alg->params)
        {
            const int v = link.getValue (EffectA, d.num, -1);
            if (v < 0) ++missing;
            else if (v == bulk[d.num]) ++agree;
            else diffs.add (d.shortName + " bulk " + juce::String (bulk[d.num]) + " vs read " + juce::String (v));
        }
        if (diffs.isEmpty() && missing == 0) pass ("all " + juce::String (agree) + " effect A params: single read == bulk dump");
        else fail ("param reads vs bulk: " + juce::String (agree) + " agree, " + juce::String (missing) + " missing; "
                   + diffs.joinIntoString ("; "));

        // 5. value strings -----------------------------------------------------------------
        for (auto& d : alg->params) link.requestValueString (EffectA, d.num, false);
        pump (alg->params.size() * 40 + 600);
        juce::StringArray shown, empty;
        for (auto& d : alg->params)
        {
            auto t = link.getString (EffectA, d.num);
            if (t.isEmpty()) empty.add (d.shortName); else shown.add (d.shortName + "=" + t);
        }
        if (empty.isEmpty()) pass ("value strings for all effect A params");
        else warn ("no value string for: " + empty.joinIntoString (", "));
        info (shown.joinIntoString ("  "));

        // 6. M300Data tables vs the unit's own limits --------------------------------------
        if (args.contains ("--tables"))
        {
            auto checkLimits = [&] (int domain, const juce::String& label, const std::vector<std::pair<int, const ParamDef*>>& defs)
            {
                for (auto& [num, def] : defs) link.request (domain, proto::OpParamLimit, num, true);
                pump ((int) defs.size() * 40 + 600);
                const auto lim = link.snapshot().limits;
                int ok = 0;
                for (auto& [num, def] : defs)
                {
                    auto it = lim.find (DeviceLink::key (domain, num));
                    if (it == lim.end()) warn (label + " " + def->shortName + " (#" + juce::String (num) + "): no limit reply");
                    // The 300's "limit" is the number of values (max + 1), verified on Hall.
                    else if (it->second != def->max + 1)
                        warn (label + " " + def->shortName + " (#" + juce::String (num) + "): table max "
                              + juce::String (def->max) + ", 300 reports " + juce::String (it->second) + " values (max "
                              + juce::String (it->second - 1) + ")");
                    else ++ok;
                }
                info (label + ": " + juce::String (ok) + "/" + juce::String ((int) defs.size()) + " limits match M300Data");
            };
            std::vector<std::pair<int, const ParamDef*>> a, s;
            for (auto& d : alg->params) a.push_back ({ d.num, &d });
            for (auto& [n, d] : setupParams()) s.push_back ({ n, &d });
            checkLimits (EffectA, alg->shortName, a);
            checkLimits (Setup, "Setup", s);
        }

        // 7. write round-trip --------------------------------------------------------------
        if (args.contains ("--write"))
        {
            link.useNrpn = args.contains ("--nrpn");
            // One small-range and one wide-range (> 127, exercises both 7-bit bytes) parameter.
            std::vector<const ParamDef*> targets;
            auto pick = [&] (std::function<bool (const ParamDef&, int)> ok)
            {
                for (auto& d : alg->params)
                    if (d.fmt == Fmt::Raw && ok (d, link.getValue (EffectA, d.num, -1))) return &d;
                return (const ParamDef*) nullptr;
            };
            if (auto* d = pick ([] (const ParamDef& d, int v) { return v >= 0 && d.max >= 2 && d.max <= 127; })) targets.push_back (d);
            auto* wide = pick ([] (const ParamDef& d, int v) { return v >= 128 && d.max > 128; });   // value uses the MSB
            if (wide == nullptr) wide = pick ([] (const ParamDef& d, int v) { return v >= 0 && d.max > 127; });
            if (wide != nullptr) targets.push_back (wide);
            if (targets.empty()) warn ("no suitable parameter for the write test");
            for (auto* target : targets)
            {
                const int orig = link.getValue (EffectA, target->num);
                const int want = orig < target->max ? orig + 1 : orig - 1;
                const auto via = juce::String (link.useNrpn ? "NRPN" : "SysEx");
                auto readBack = [&]
                {
                    link.setLocalValue (EffectA, target->num, -999, false);
                    link.requestValue (EffectA, target->num);
                    waitFor ([&] { return link.getValue (EffectA, target->num) != -999; }, 1000);
                    return link.getValue (EffectA, target->num);
                };
                proc.userSet (EffectA, target->num, want);
                pump (400);
                const int got = readBack();
                if (got == want) pass ("write via " + via + ": " + target->shortName + " " + juce::String (orig) + " -> " + juce::String (got));
                else fail ("write via " + via + ": " + target->shortName + " set " + juce::String (want) + ", read back " + juce::String (got));
                proc.userSet (EffectA, target->num, orig);
                pump (400);
                const int restored = readBack();
                if (restored == orig) pass ("restored " + target->shortName + " to " + juce::String (orig));
                else fail ("restore failed: " + target->shortName + " is " + juce::String (restored) + ", was " + juce::String (orig)
                           + "  <-- fix by hand on the 300");
            }
            link.useNrpn = false;
        }
    }

    // 7b. local library: capture (SAVE CURRENT) and recall -----------------------------------
    if (args.contains ("--library"))
    {
        auto captureNow = [&] (UserPreset& out)
        {
            bool done = false, ok = false;
            const auto t0 = juce::Time::getMillisecondCounter();
            proc.capture ([&] (bool good, UserPreset p) { done = true; ok = good; out = p; });
            waitFor ([&] { return done; }, 12000);
            const auto ms = juce::Time::getMillisecondCounter() - t0;
            if (! done) { fail ("capture never finished"); return false; }
            const auto miss = proc.captureMissing();
            if (ok) pass ("capture: " + juce::String ((int) out.values.size()) + " values in " + juce::String ((int) ms) + " ms  (setup "
                          + juce::String (out.count (Setup)) + ", mod " + juce::String (out.count (ModA) + out.count (ModB)) + ", effect "
                          + juce::String (out.count (EffectA) + out.count (EffectB)) + "), base " + setupLabel (out.baseSetup));
            else fail ("capture failed");
            if (! miss.isEmpty()) warn ("no reply for " + juce::String (miss.size()) + ": " + miss.joinIntoString (", "));
            return ok;
        };
        // With --write, first move one effect parameter off its stored value, so the snapshot
        // differs from the base setup and recall has something real to restore.
        const ParamDef* nudge = nullptr;
        int nudgeOrig = -1;
        if (args.contains ("--write") && alg != nullptr)
            for (auto& d : alg->params)
                if (d.fmt == Fmt::Raw && d.max >= 8 && (nudgeOrig = link.getValue (EffectA, d.num, -1)) >= 0) { nudge = &d; break; }
        if (nudge != nullptr)
        {
            proc.userSet (EffectA, nudge->num, nudgeOrig + (nudgeOrig + 3 <= nudge->max ? 3 : -3));
            pump (500);
            info ("nudged " + nudge->shortName + " " + juce::String (nudgeOrig) + " -> " + juce::String (link.getValue (EffectA, nudge->num)));
        }
        UserPreset first;
        if (captureNow (first) && args.contains ("--write"))
        {
            // Recall what was just captured: the unit should end up exactly where it was.
            proc.recall (first);
            waitFor ([&] { return ! proc.recalling(); }, 15000);
            pump (2500);                                    // final resync
            UserPreset second;
            if (captureNow (second))
            {
                juce::StringArray diffs;
                if (second.baseSetup != first.baseSetup) diffs.add ("base setup");
                if (second.config != first.config) diffs.add ("config");
                if (second.effA != first.effA || second.effB != first.effB) diffs.add ("effect select");
                for (auto& [k, v] : first.values)
                {
                    const int w = second.value (k >> 8, k & 0xFF, -1);
                    if (w != v) diffs.add (juce::String (k >> 8) + "/" + juce::String (k & 0xFF) + " " + juce::String (v) + "->" + juce::String (w));
                }
                if (diffs.isEmpty()) pass ("recall round trip: all " + juce::String ((int) first.values.size()) + " values identical");
                else fail ("recall round trip differs: " + diffs.joinIntoString (", "));
                if (nudge != nullptr && second.value (EffectA, nudge->num) == first.value (EffectA, nudge->num))
                    pass ("recall restored the edited " + nudge->shortName + " (" + juce::String (first.value (EffectA, nudge->num)) + ")");
            }
        }
        if (nudge != nullptr)
        {
            proc.userSet (EffectA, nudge->num, nudgeOrig);
            pump (500);
            link.requestValue (EffectA, nudge->num);
            pump (400);
            if (link.getValue (EffectA, nudge->num) == nudgeOrig) pass ("put " + nudge->shortName + " back to " + juce::String (nudgeOrig));
            else fail (nudge->shortName + " is " + juce::String (link.getValue (EffectA, nudge->num)) + ", was "
                       + juce::String (nudgeOrig) + "  <-- fix by hand on the 300");
        }
    }

    // 8. stays online while idle (keepalive) --------------------------------------------
    const int soak = opt ("--soak", 25);
    if (soak > 0)
    {
        std::cout << "      idling " << soak << " s (keepalive check)...\n";
        bool dropped = false;
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) soak * 1000;
        while (juce::Time::getMillisecondCounter() < end)
        {
            pump (250);
            if (! isOnline (link.snapshot())) { dropped = true; break; }
        }
        if (dropped) fail ("unit went OFFLINE while idle");
        else pass ("stayed ONLINE for " + juce::String (soak) + " s idle");
    }

    if (args.contains ("--verbose"))
    {
        std::cout << "\n---- MIDI log ----\n" << link.snapshot().log.joinIntoString ("\n") << "\n";
    }
    const auto s = link.snapshot();
    std::cout << "\n" << (fails == 0 ? "ALL PASSED" : juce::String (fails) + " FAILED") << ", " << warns << " warnings"
              << "   (tx " << s.txCount << ", rx " << s.rxCount << ")\n";
    return fails == 0 ? 0 : 1;
}
