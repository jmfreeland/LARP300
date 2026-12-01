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

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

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

    std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
