// Offline tests: message encoding and parsing checked against bytes captured from a real 300,
// plus the processor behaviours that depend on them. No MIDI hardware needed.
//   ctest --test-dir build -C Release      or run LARP300Tests directly
#include "../Source/PluginProcessor.h"
#include "Fixtures.h"
#include "../Source/PresetText.h"
#include <iostream>

using namespace m300;
using P = proto::Parsed;

namespace
{
int failures = 0, checks = 0;
juce::String current;

#define CHECK(cond) check ((cond), #cond, __LINE__)
#define CHECK_EQ(a, b) checkEq ((a), (b), #a " == " #b, __LINE__)

void check (bool ok, const char* what, int line)
{
    ++checks;
    if (! ok) { ++failures; std::cout << "  FAIL [" << current << "] line " << line << ": " << what << "\n"; }
}
template <typename A, typename B>
void checkEq (const A& a, const B& b, const char* what, int line)
{
    ++checks;
    if (! (a == b))
    {
        ++failures;
        std::cout << "  FAIL [" << current << "] line " << line << ": " << what
                  << "  (got " << juce::String (a) << ", want " << juce::String (b) << ")\n";
    }
}

juce::MidiMessage msg (const fixtures::Bytes& b) { return juce::MidiMessage (b.data(), (int) b.size()); }
P parse (const fixtures::Bytes& b) { auto m = msg (b); return proto::parse (m.getSysExData(), m.getSysExDataSize()); }
bool same (const juce::MidiMessage& m, const fixtures::Bytes& b)
{
    return m.getRawDataSize() == (int) b.size() && std::equal (b.begin(), b.end(), m.getRawData());
}
void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

void test (const char* name, std::function<void()> fn)
{
    current = name;
    const int before = failures;
    fn();
    std::cout << (failures == before ? "PASS  " : "FAIL  ") << name << "\n";
}
} // namespace

namespace
{
// value reply as the 300 sends it: F0 06 03 20 1d pp LSB MSB F7
juce::MidiMessage valueReply (int domain, int param, int value)
{
    const fixtures::Bytes b { 0xF0, 0x06, 0x03, 0x20, (juce::uint8) (0x10 | domain), (juce::uint8) param,
                              (juce::uint8) (value & 0x7F), (juce::uint8) ((value >> 7) & 0x7F), 0xF7 };
    return msg (b);
}

// Param Sets the link transmitted (observed through the host MIDI route), in order: key -> value
std::vector<std::pair<int, int>> sentSets (DeviceLink& link)
{
    juce::MidiBuffer buf;
    link.popHostMessages (buf);
    std::vector<std::pair<int, int>> out;
    for (const auto meta : buf)
    {
        const auto m = meta.getMessage();
        const auto* d = m.getRawData();
        if (m.getRawDataSize() == 9 && d[0] == 0xF0 && d[3] >> 4 == 2 && d[4] >> 4 == 0)   // class 2, subclass 0 = set
            out.push_back ({ DeviceLink::key (d[4] & 0x0F, d[5]), (d[6] << 7) | d[7] });     // MSB first
    }
    return out;
}

juce::File tempRoot()
{
    static const juce::File f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                    .getChildFile ("LARP300Tests-" + juce::String (juce::Time::currentTimeMillis()));
    return f;
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    // never read or write the real preset library
    setenv ("LARP300_LIBRARY_ROOT", tempRoot().getChildFile ("default").getFullPathName().toRawUTF8(), 1);

    // ------------------------------------------------------------ encoding
    test ("encode: requests match bytes the 300 answered", []
    {
        CHECK (same (proto::deviceInquiry (0), fixtures::inquiryReq));
        CHECK (same (proto::request (0, Run, proto::OpParamValue, 0, true), fixtures::run0ValueReq));
        CHECK (same (proto::request (0, EffectA, proto::OpParamValue, 0, true), fixtures::effA0ValueReq));
        CHECK (same (proto::request (0, EffectA, proto::OpActiveEffect), fixtures::effABulkReq));
        CHECK (same (proto::request (0, EffectA, proto::OpParamCount), fixtures::effACountReq));
    });

    test ("encode: param set / channel / 14-bit value", []
    {
        CHECK (same (proto::paramSet (0, EffectA, 0, 59), fixtures::effA0Set59));   // MSB first (verified)
        auto m = proto::paramSet (4, EffectA, 10, 170);
        CHECK (same (m, { 0xF0, 0x06, 0x03, 0x24, 0x03, 0x0A, 0x01, 0x2A, 0xF7 }));
        auto big = proto::paramSet (0, EffectA, 0, 99999); // clamps to 16383
        CHECK (same (big, { 0xF0, 0x06, 0x03, 0x20, 0x03, 0x00, 0x7F, 0x7F, 0xF7 }));
    });

    // ------------------------------------------------------------ parsing
    test ("parse: device inquiry reply", []
    {
        auto p = parse (fixtures::inquiryReply);
        CHECK_EQ ((int) p.kind, (int) P::Inquiry);
        CHECK_EQ (p.familyMember, juce::String ("M300"));
    });

    test ("parse: param value replies (class 2 subclass 1)", []
    {
        struct { const fixtures::Bytes* b; int domain, param, value; } cases[] = {
            { &fixtures::run0ValueReply,  Run,     0,  0 },
            { &fixtures::run2ValueReply,  Run,     2,  127 },
            { &fixtures::setup12Reply,    Setup,   12, 0 },
            { &fixtures::setup7Reply,     Setup,   7,  127 },
            { &fixtures::util48Reply,     Utility, 48, 0 },
            { &fixtures::effA0ValueReply, EffectA, 0,  59 },
        };
        for (auto& c : cases)
        {
            auto p = parse (*c.b);
            CHECK_EQ ((int) p.kind, (int) P::ParamValue);
            CHECK_EQ (p.domain, c.domain);
            CHECK_EQ (p.param, c.param);
            CHECK_EQ (p.value, c.value);
        }
    });

    test ("parse: param limit (subclass 2) and count (subclass 3)", []
    {
        auto a = parse (fixtures::run0LimitReply);
        CHECK_EQ ((int) a.kind, (int) P::ParamLimit); CHECK_EQ (a.domain, (int) Run); CHECK_EQ (a.value, 152);
        auto b = parse (fixtures::util0LimitReply);
        CHECK_EQ ((int) b.kind, (int) P::ParamLimit); CHECK_EQ (b.value, 201);
        auto c = parse (fixtures::effA0LimitReply);
        CHECK_EQ ((int) c.kind, (int) P::ParamLimit); CHECK_EQ (c.domain, (int) EffectA); CHECK_EQ (c.value, 64);
        auto d = parse (fixtures::effACountReply);
        CHECK_EQ ((int) d.kind, (int) P::ParamCount); CHECK_EQ (d.value, 30);
    });

    test ("parse: name / value strings", []
    {
        auto n = parse (fixtures::effA0NameShort);
        CHECK_EQ ((int) n.kind, (int) P::NameString); CHECK_EQ (n.domain, (int) EffectA); CHECK_EQ (n.text, juce::String ("SIZE"));
        auto s = parse (fixtures::effA0ValueShort);
        CHECK_EQ ((int) s.kind, (int) P::ValueString); CHECK_EQ (s.param, 0); CHECK_EQ (s.text, juce::String ("37.1M"));
        auto l = parse (fixtures::effA0ValueLong);
        CHECK_EQ ((int) l.kind, (int) P::ValueString); CHECK_EQ (l.opcode, (int) proto::OpValueLong);
        CHECK_EQ (l.text, juce::String ("37.1 Meters"));
        auto w = parse (fixtures::setup7ValueShort);
        CHECK_EQ (w.domain, (int) Setup); CHECK_EQ (w.param, 7); CHECK_EQ (w.text, juce::String ("WET"));
    });

    test ("parse: ids and NACK", []
    {
        CHECK_EQ ((int) parse (fixtures::effAIdReply).kind, (int) P::EffectId);
        CHECK_EQ ((int) parse (fixtures::setupIdReply).kind, (int) P::SetupId);
        CHECK_EQ ((int) parse (fixtures::nackReply).kind, (int) P::Nack);
    });

    test ("parse: active effect A bulk dump", []
    {
        auto p = parse (fixtures::effABulkReply);
        CHECK_EQ ((int) p.kind, (int) P::ActiveEffect);
        CHECK_EQ (p.domain, (int) EffectA);
        CHECK_EQ (p.name, juce::String ("Large Hall"));
        CHECK_EQ (p.algorithm, 0);
        CHECK_EQ ((int) p.paramValues.size(), 34);
        for (int i = 0; i < (int) std::size (fixtures::effABulkParams) && i < (int) p.paramValues.size(); ++i)
            CHECK_EQ (p.paramValues[(size_t) i], fixtures::effABulkParams[i]);
        // the bulk and the single-value read must agree
        CHECK_EQ (p.paramValues[0], parse (fixtures::effA0ValueReply).value);
    });

    test ("parse: garbage does not crash", []
    {
        for (int len = 0; len < 40; ++len)
        {
            std::vector<juce::uint8> junk ((size_t) len);
            juce::Random r (len);
            for (auto& b : junk) b = (juce::uint8) r.nextInt (128);
            if (len > 0) junk[0] = 0x06;
            if (len > 1) junk[1] = 0x03;
            proto::parse (junk.data(), len);
        }
        CHECK (true);
    });

    test ("string requests only where the 300 supports them", []
    {
        CHECK (proto::stringRequestSupported (EffectA, false));
        CHECK (proto::stringRequestSupported (EffectB, true));
        CHECK (! proto::stringRequestSupported (Setup, false));    // only 5 of 20 answer on the unit
        CHECK (! proto::stringRequestSupported (Setup, true));
        CHECK (! proto::stringRequestSupported (Run, false));      // Run 2 short: MIDI GENERAL ERROR on the unit
        CHECK (! proto::stringRequestSupported (Utility, false));
        CHECK (! proto::stringRequestSupported (ModA, false));
    });

    test ("link: unsupported string requests are never transmitted", []
    {
        DeviceLink link;
        link.requestValueString (Run, 2, false);
        link.requestValueString (Run, 0, true);
        link.requestValueString (Setup, 13, true);
        pump (200);
        CHECK_EQ (link.snapshot().txCount, 0);
        link.requestValueString (EffectA, 0, false);
        pump (200);
        CHECK_EQ (link.snapshot().txCount, 1);
    });

    test ("link: no Effect B / Mod B traffic unless the 300 is in a split config", []
    {
        DeviceLink link;
        link.request (EffectB, proto::OpActiveEffect);         // config unknown
        link.requestValue (EffectB, 0);
        link.sendParam (ModB, 3, 10);
        pump (200);
        CHECK_EQ (link.snapshot().txCount, 0);
        link.injectIncoming (msg (fixtures::setup12Reply));    // config 0 = single
        pump (50);
        link.request (EffectB, proto::OpActiveEffect);
        pump (200);
        CHECK_EQ (link.snapshot().txCount, 0);
        auto dual = fixtures::setup12Reply; dual[6] = 1;       // config 1 = dual mono
        link.injectIncoming (msg (dual));
        pump (50);
        link.request (EffectB, proto::OpActiveEffect);
        link.request (EffectA, proto::OpActiveEffect);
        pump (200);
        CHECK_EQ (link.snapshot().txCount, 2);
    });

    test ("preset tables match the unit's ROM", []
    {
        auto& e = effectPresets();
        auto& s = setupPresets();
        CHECK_EQ ((int) e.size(), 100);
        CHECK_EQ ((int) s.size(), 100);
        CHECK_EQ (e[29].number, 305);  CHECK_EQ (e[29].name, juce::String ("Contem-Plate")); // loaded + read back
        CHECK_EQ (e[64].number, 615);  // NegativeFlng; there is no 616
        CHECK_EQ (e[65].number, 701);  CHECK_EQ (e[65].name, juce::String ("Chamber"));
        CHECK_EQ (e[97].number, 1);    CHECK_EQ (e[99].name, juce::String ("Panola"));
        CHECK_EQ (s[76].number, 302);  CHECK_EQ (s[76].effA, 50); CHECK_EQ (s[76].effB, 78);  // Dual Delays + Joe's B&G
        CHECK_EQ (s[90].effB, 64);     // JetVerb uses NegativeFlng (manual misprints 616)
        for (int i = 0; i < 100; ++i)
        {
            if (s[(size_t) i].alg == 0) { CHECK_EQ (s[(size_t) i].effA, i); CHECK_EQ (s[(size_t) i].effB, -1); }
            else { CHECK (s[(size_t) i].effA >= 50); CHECK (s[(size_t) i].effB >= 50); }
        }
    });

    test ("every factory preset has a manual description", []
    {
        for (auto& p : setupPresets())  CHECK (juce::String (setupDescription (p.number)).length() > 5);
        for (auto& p : effectPresets()) CHECK (juce::String (effectDescription (p.number)).length() > 5);
    });

    // ------------------------------------------------------------ link + processor
    test ("link: replies land in the model and mark the unit online", []
    {
        DeviceLink link;
        link.injectIncoming (msg (fixtures::effA0ValueReply));
        link.injectIncoming (msg (fixtures::effA0ValueShort));
        pump (50);
        auto s = link.snapshot();
        CHECK (s.online);
        CHECK_EQ (link.getValue (EffectA, 0), 59);
        CHECK_EQ (link.getString (EffectA, 0), juce::String ("37.1M"));
        CHECK_EQ (s.limits.count (DeviceLink::key (EffectA, 0)), (size_t) 0); // value is not mistaken for a limit
    });

    test ("link: bulk dump sets algorithm and all values", []
    {
        DeviceLink link;
        link.injectIncoming (msg (fixtures::effABulkReply));
        pump (50);
        CHECK_EQ (link.getAlgorithm (0), 0);
        CHECK_EQ (link.snapshot().effectName[0], juce::String ("Large Hall"));
        CHECK_EQ (link.getValue (EffectA, 10), 170);
    });

    test ("processor: unchanged setup replies do not trigger a resync loop", []
    {
        Larp300Processor proc;           // no ports open: transmit still counts messages
        pump (100);
        const int base = proc.link.snapshot().txCount;
        for (int i = 0; i < 3; ++i) { proc.link.injectIncoming (msg (fixtures::run0ValueReply)); pump (300); }
        pump (900);
        CHECK_EQ (proc.link.snapshot().txCount, base);   // first sighting + repeats: no resync

        auto changed = fixtures::run0ValueReply;
        changed[6] = 5;                                  // front panel moved to setup 5
        proc.link.injectIncoming (msg (changed));
        pump (1200);
        CHECK (proc.link.snapshot().txCount > base);     // real change: resync issued
    });

    test ("processor: device values reach host parameters", []
    {
        Larp300Processor proc;
        proc.link.injectIncoming (msg (fixtures::setup7Reply));      // Master Mix = 127
        proc.link.injectIncoming (msg (fixtures::run2ValueReply));   // Soft knob = 127
        pump (100);
        auto* mix = proc.apvts.getParameter ("stp7");
        auto* soft = proc.apvts.getParameter ("softknob");
        CHECK_EQ (juce::roundToInt (mix->convertFrom0to1 (mix->getValue())), 127);
        CHECK_EQ (juce::roundToInt (soft->convertFrom0to1 (soft->getValue())), 127);
    });

    // ------------------------------------------------------------ local library
    test ("library: saved preset survives a round trip through disk", []
    {
        const auto root = tempRoot().getChildFile ("roundtrip");
        PresetLibrary lib (root);
        CHECK (lib.presets().empty());
        UserPreset p;
        p.name = "Big / Wash: test";          // characters that are illegal in file names
        p.notes = "line one\nline \"two\"";
        p.baseSetup = 4; p.config = 1; p.effA = 50; p.effB = 51; p.algA = 1; p.algB = 3;
        p.values[DeviceLink::key (Setup, 7)] = 127;
        p.values[DeviceLink::key (EffectA, 10)] = 300;     // > 127: needs both wire bytes
        p.values[DeviceLink::key (EffectB, 0)] = 5;
        p.values[DeviceLink::key (ModA, 2)] = 255;
        const auto f = lib.save (p);
        CHECK (f.existsAsFile());
        CHECK (f.isAChildOf (lib.directory()));

        PresetLibrary again (root);                        // fresh read from disk
        CHECK_EQ ((int) again.presets().size(), 1);
        if (again.presets().empty()) return;
        const auto& q = again.presets()[0];
        CHECK_EQ (q.name, p.name);
        CHECK_EQ (q.notes, p.notes);
        CHECK_EQ (q.baseSetup, 4);  CHECK_EQ (q.config, 1);
        CHECK_EQ (q.effA, 50);      CHECK_EQ (q.effB, 51);
        CHECK_EQ (q.algA, 1);       CHECK_EQ (q.algB, 3);
        CHECK (q.values == p.values);
        CHECK_EQ (q.count (EffectA) + q.count (EffectB), 2);

        UserPreset dup = p;                                // same name: new file, not an overwrite
        dup.file = juce::File();
        lib.save (dup);
        CHECK_EQ ((int) lib.presets().size(), 2);
        CHECK (lib.rename (lib.presets()[0], "Renamed"));
        CHECK (lib.presets()[(size_t) lib.indexOf (lib.presets()[0].file)].name.isNotEmpty());
        bool found = false;
        for (auto& x : lib.presets()) found = found || x.name == "Renamed";
        CHECK (found);

        // files that are not presets are ignored
        lib.directory().getChildFile ("junk.json").replaceWithText ("{\"hello\": 1}");
        lib.scan();
        CHECK_EQ ((int) lib.presets().size(), 2);
        root.deleteRecursively();
    });

    test ("library: favorites persist and follow deletes", []
    {
        const auto root = tempRoot().getChildFile ("favs");
        {
            PresetLibrary lib (root);
            lib.setFavorite (PresetLibrary::setupKey (305), true);
            lib.toggleFavorite (PresetLibrary::effectKey (615));
            lib.toggleFavorite (PresetLibrary::effectKey (101));
            lib.toggleFavorite (PresetLibrary::effectKey (101));   // off again
        }
        PresetLibrary lib (root);
        lib.useTrash = false;
        CHECK (lib.isFavorite ("S305"));
        CHECK (lib.isFavorite ("E615"));
        CHECK (! lib.isFavorite ("E101"));
        CHECK (! lib.isFavorite ("S615"));                // setups and effects do not collide

        UserPreset p; p.name = "Fav"; p.baseSetup = 0;
        lib.save (p);
        const auto k = PresetLibrary::userKey (lib.presets()[0]);
        lib.setFavorite (k, true);
        CHECK (PresetLibrary (root).isFavorite (k));
        CHECK (lib.remove (lib.presets()[0]));
        CHECK (! PresetLibrary (root).isFavorite (k));
        root.deleteRecursively();
    });

    test ("processor: capture reads the whole running state", []
    {
        Larp300Processor proc;
        auto& link = proc.link;
        link.injectIncoming (msg (fixtures::setup12Reply));            // Single
        pump (50);

        bool called = false, okay = false;
        UserPreset got;
        proc.capture ([&] (bool ok, UserPreset p) { called = true; okay = ok; got = p; });
        CHECK (proc.capturing());

        // answer like the unit: Run 0, every Setup + Mod A param, then the Effect A bulk
        link.injectIncoming (valueReply (Run, 0, 4));
        for (auto& kv : setupParams())
            link.injectIncoming (valueReply (Setup, kv.first, kv.first == 12 ? 0 : kv.first == 13 ? 4 : kv.first + 100));
        for (auto& kv : modParams()) link.injectIncoming (valueReply (ModA, kv.first, kv.first + 1));
        link.injectIncoming (msg (fixtures::effABulkReply));
        pump (200);

        CHECK (called);
        CHECK (okay);
        CHECK (! proc.capturing());
        CHECK_EQ (got.baseSetup, 4);
        CHECK_EQ (got.config, 0);
        CHECK_EQ (got.effA, 4);
        CHECK_EQ (got.effB, -1);                                       // not meaningful in Single
        CHECK_EQ (got.algA, 0);
        CHECK_EQ (got.value (Setup, 7), 107);
        CHECK_EQ (got.value (Setup, 22), 122);                         // patch 1 scale
        CHECK_EQ (got.value (Setup, 12), -1);                          // config/effects kept as fields, not values
        CHECK_EQ (got.count (Setup), (int) setupParams().size() - 3);
        CHECK_EQ (got.count (ModA), (int) modParams().size());
        CHECK_EQ (got.count (ModB), 0);                                // Single: never asked
        CHECK_EQ (got.count (EffectA), (int) algorithm (0)->params.size());
        CHECK_EQ (got.value (EffectA, 10), 170);
        CHECK (proc.captureMissing().isEmpty());
    });

    test ("processor: capture gives up when the 300 stops answering", []
    {
        Larp300Processor proc;
        proc.link.injectIncoming (msg (fixtures::setup12Reply));
        pump (50);
        bool called = false, okay = true;
        proc.capture ([&] (bool ok, UserPreset) { called = true; okay = ok; });
        proc.link.injectIncoming (valueReply (Run, 0, 4));               // one reply, then silence
        pump (2200);
        CHECK (called);
        CHECK (! okay);
        CHECK (proc.captureMissing().contains ("Active Effect A"));
        CHECK (proc.captureMissing().contains ("Setup 7"));
    });

    test ("processor: recall loads the base setup, then config, effects and values", []
    {
        Larp300Processor proc;
        auto& link = proc.link;
        link.routeViaHost = true;                                      // observe what is transmitted
        link.injectIncoming (msg (fixtures::setup12Reply));
        pump (50);
        sentSets (link);

        UserPreset p;
        p.name = "t"; p.baseSetup = 4; p.config = 1; p.effA = 50; p.effB = 51; p.algA = 1; p.algB = 1;
        p.values[DeviceLink::key (Setup, 7)] = 100;
        p.values[DeviceLink::key (EffectA, 2)] = 300;
        p.values[DeviceLink::key (EffectB, 3)] = 7;
        proc.recall (p);
        CHECK (proc.recalling());
        pump (5000);
        CHECK (! proc.recalling());

        const auto sets = sentSets (link);
        auto at = [&sets] (int d, int n) { for (size_t i = 0; i < sets.size(); ++i)
                                               if (sets[i].first == DeviceLink::key (d, n)) return (int) i;
                                           return -1; };
        auto val = [&sets, &at] (int d, int n) { const int i = at (d, n); return i < 0 ? -1 : sets[(size_t) i].second; };
        CHECK_EQ (val (Run, 0), 4);
        CHECK_EQ (val (Setup, 12), 1);
        CHECK_EQ (val (Setup, 13), 50);
        CHECK_EQ (val (Setup, 14), 51);
        CHECK_EQ (val (Setup, 7), 100);
        CHECK_EQ (val (EffectA, 2), 300);
        CHECK_EQ (val (EffectB, 3), 7);                                // split config reached before B values
        CHECK (at (Run, 0) < at (Setup, 12));
        CHECK (at (Setup, 12) < at (Setup, 13));
        CHECK (at (Setup, 13) < at (EffectA, 2));
    });

    std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
