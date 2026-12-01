#include "M300Protocol.h"

namespace m300::proto
{
using u8 = juce::uint8;

static juce::MidiMessage sysex (std::initializer_list<int> body)
{
    std::vector<u8> b;
    b.reserve (body.size());
    for (int v : body) b.push_back ((u8) (v & 0x7F));
    return juce::MidiMessage::createSysExMessage (b.data(), (int) b.size());
}

juce::MidiMessage paramSet (int sysCh, int domain, int param, int value)
{
    // Verified on hardware: a Param Set carries the value MSB first (the 300's own value replies
    // are LSB first). F0 06 03 20 03 00 00 3B F7 sets Effect A param 0 to 59.
    value = juce::jlimit (0, kMaxWireValue, value);
    return sysex ({ kLexiconId, kM300Id, (ParamData << 4) | (sysCh & 0x0F), (0 << 4) | (domain & 0x0F),
                    param, (value >> 7) & 0x7F, value & 0x7F });
}

juce::MidiMessage request (int sysCh, int domain, int opcode, int arg, bool withArg)
{
    if (withArg)
        return sysex ({ kLexiconId, kM300Id, (Request << 4) | (sysCh & 0x0F), domain & 0x0F, opcode,
                        arg & 0x7F, (arg >> 7) & 0x7F });
    return sysex ({ kLexiconId, kM300Id, (Request << 4) | (sysCh & 0x0F), domain & 0x0F, opcode });
}

juce::MidiMessage deviceInquiry (int sysCh)
{
    return sysex ({ 0x7E, sysCh & 0x0F, 0x06, 0x01 });
}

std::vector<juce::MidiMessage> nrpn (int midiCh, int domain, int param, int value)
{
    const int ch = juce::jlimit (1, 16, midiCh);
    value = juce::jlimit (0, kMaxWireValue, value);
    return { juce::MidiMessage::controllerEvent (ch, 99, domain & 0x7F),
             juce::MidiMessage::controllerEvent (ch, 98, param & 0x7F),
             juce::MidiMessage::controllerEvent (ch, 6, (value >> 7) & 0x7F),
             juce::MidiMessage::controllerEvent (ch, 38, value & 0x7F) };
}

bool stringRequestSupported (int domain, bool longForm)
{
    juce::ignoreUnused (longForm);
    return domain == 3 || domain == 4;
}

std::vector<u8> denibblize (const u8* d, int n)
{
    std::vector<u8> out;
    out.reserve ((size_t) n / 2);
    for (int i = 0; i + 1 < n; i += 2)
        out.push_back ((u8) ((d[i] & 0x0F) | ((d[i + 1] & 0x0F) << 4))); // LSB nibble first
    return out;
}

juce::String toHex (const u8* d, int n, int maxBytes)
{
    juce::String s;
    for (int i = 0; i < juce::jmin (n, maxBytes); ++i)
        s << juce::String::toHexString ((int) d[i]).paddedLeft ('0', 2).toUpperCase() << ' ';
    if (n > maxBytes) s << "... (" << n << " bytes)";
    return s.trimEnd();
}

// Locate the 8-byte bulk flag (0B 09 06 0D 0B 06 09 0D); returns index or -1.
static int findBulkFlag (const u8* d, int n, int from)
{
    static const u8 flag[8] = { 0x0B, 0x09, 0x06, 0x0D, 0x0B, 0x06, 0x09, 0x0D };
    for (int i = n - 8; i >= from; --i)
        if (std::equal (flag, flag + 8, d + i)) return i;
    return -1;
}

static juce::String readString (const u8* d, int n)
{
    juce::String s;
    for (int i = 0; i < n && d[i] != 0; ++i)
        s += (juce::juce_wchar) (d[i] >= 0x20 && d[i] < 0x7F ? d[i] : ' ');
    return s;
}

// Active / stored effect register (V3.00, unnibblized):
//  1-12 name, 13 = 0, 14 algorithm id, 15-82 params 0-33 (16-bit MSB first), 83.. patches
static void parseEffectRegister (Parsed& p)
{
    auto& d = p.data;
    if (d.size() < 14) return;
    p.name = readString (d.data(), 12).trimEnd();
    p.algorithm = d[13];
    for (size_t i = 14; i + 1 < d.size() && p.paramValues.size() < 34; i += 2)
        p.paramValues.push_back ((d[i] << 8) | d[i + 1]);
}

Parsed parse (const u8* d, int n)
{
    Parsed p;
    if (n < 3) return p;

    // Universal non-real-time device inquiry response: 7E ch 06 02 06 ...
    if (d[0] == 0x7E && n >= 4 && d[2] == 0x06 && d[3] == 0x02)
    {
        p.kind = Parsed::Inquiry;
        p.channel = d[1];
        if (n >= 9)
        {
            static const char* fam[] = { "PCM70", "480L", "LXP1", "M300", "MRC", "LXP5", "LXP15" };
            const int m = d[7];
            p.familyMember = m < 7 ? fam[m] : ("ID " + juce::String (m));
        }
        if (n >= 13) p.softwareRev = readString (d + 9, 4);
        return p;
    }

    if (d[0] != kLexiconId || d[1] != kM300Id || n < 4)
    {
        p.kind = Parsed::Unknown;
        return p;
    }

    const int cls = (d[2] >> 4) & 0x07;
    p.channel = d[2] & 0x0F;
    p.subclass = (d[3] >> 4) & 0x07;
    p.domain = d[3] & 0x0F;

    switch (cls)
    {
        case ParamData:
            // Verified on a V3 unit: the 300 answers Param Value / Limit / Count requests with
            // class 2 messages whose subclass says what they carry:
            //   0 = set (what we send; also front-panel automation), 1 = value reply,
            //   2 = limit reply, 3 = count reply.   e.g. F0 06 03 20 13 00 3B 00 F7 = EffA p0 = 59
            if (n < 7) { p.kind = Parsed::Unknown; return p; }
            p.param = d[4];
            p.value = d[5] | (d[6] << 7);
            switch (p.subclass)
            {
                case 0: case 1: p.kind = Parsed::ParamValue; break;
                case 2:         p.kind = Parsed::ParamLimit; break;
                case 3:         p.kind = Parsed::ParamCount; break;
                default:        p.kind = Parsed::Unknown; break;
            }
            return p;

        case ActiveBulk:
        case StoredBulk:
        {
            // F0 06 03 cls|ch type index count <nibbles...> <flag x8> checksum F7
            const int type = d[3];
            p.index = n > 4 ? d[4] : 0;
            const int start = 6;
            int flag = findBulkFlag (d, n, start);
            if (flag < 0) flag = juce::jmax (start, n - 1);
            p.data = denibblize (d + start, flag - start);
            if (cls == ActiveBulk && (type == 0x33 || type == 0x34))
            {
                p.kind = Parsed::ActiveEffect;
                p.domain = type == 0x33 ? 3 : 4;
                parseEffectRegister (p);
            }
            else if (cls == ActiveBulk && type == 0x32)
            {
                p.kind = Parsed::ActiveSetup;
                if (p.data.size() >= 12) p.name = readString (p.data.data(), 12).trimEnd();
            }
            else p.kind = Parsed::Unknown;
            return p;
        }

        case Response:
        {
            if (n < 5) { p.kind = Parsed::Unknown; return p; }
            p.opcode = d[4];
            const u8* a = d + 5;
            const int an = n - 5;
            switch (p.opcode)
            {
                case OpParamValue:
                    // Assumed: param#, LSB, MSB (format not published)
                    if (an >= 3) { p.kind = Parsed::ParamValue; p.param = a[0]; p.value = a[1] | (a[2] << 7); }
                    else if (an == 2) { p.kind = Parsed::ParamValue; p.param = -1; p.value = a[0] | (a[1] << 7); }
                    break;
                case OpParamLimit:
                    if (an >= 3) { p.kind = Parsed::ParamLimit; p.param = a[0]; p.value = a[1] | (a[2] << 7); }
                    break;
                case OpParamCount:
                    if (an >= 1) { p.kind = Parsed::ParamCount; p.value = a[0] | (an > 1 ? a[1] << 7 : 0); }
                    break;
                case OpNameShort: case OpNameLong: case OpValueShort: case OpValueLong:
                    if (an >= 2)
                    {
                        p.kind = (p.opcode >= OpValueShort) ? Parsed::ValueString : Parsed::NameString;
                        p.param = a[0];
                        p.text = readString (a + 2, juce::jmin ((int) a[1], an - 2)).trim();
                    }
                    break;
                case OpSetupId: case OpEffectId:
                    if (an >= 2)
                    {
                        p.kind = p.opcode == OpSetupId ? Parsed::SetupId : Parsed::EffectId;
                        p.regType = a[0]; p.index = a[1];
                    }
                    break;
                case OpMeterData:
                    if (an >= 4) { p.kind = Parsed::Meter; p.meterL = a[0] | (a[1] << 7); p.meterR = a[2] | (a[3] << 7); }
                    break;
                case OpActiveEffectData:
                    if (an >= 3)
                    {
                        p.kind = Parsed::ActiveEffectData;
                        p.index = a[0]; p.value = a[1];
                        int flag = findBulkFlag (a, an, 3);
                        if (flag < 0) flag = an;
                        p.data = denibblize (a + 3, flag - 3);
                    }
                    break;
                case OpNack: p.kind = Parsed::Nack; break;
                default: p.kind = Parsed::Unknown; break;
            }
            if (p.kind == Parsed::None) p.kind = Parsed::Unknown;
            return p;
        }

        case Display:
        {
            if (n < 5) { p.kind = Parsed::Unknown; return p; }
            p.kind = Parsed::DisplayText;
            p.displayOp = d[4];
            if (n >= 7)
            {
                p.column = d[5];
                if (p.displayOp == 0) p.text = readString (d + 7, juce::jmin ((int) d[6], n - 7));
                else p.value = d[6];
            }
            return p;
        }

        default:
            p.kind = Parsed::Unknown;
            return p;
    }
}
} // namespace m300::proto
