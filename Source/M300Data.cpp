#include "M300Data.h"

namespace m300
{
namespace
{
ParamDef P (int n, const char* s, const char* l, int max, Fmt f = Fmt::Raw, juce::StringArray e = {})
{
    ParamDef d;
    d.num = n; d.shortName = s; d.longName = l; d.max = max; d.fmt = f; d.enumNames = std::move (e);
    if (d.enumNames.size() > 0 && f == Fmt::Raw) d.fmt = Fmt::Enum;
    return d;
}
const juce::StringArray kOnOff { "OFF", "ON" };
const juce::StringArray kLink { "UNLINK", "LINK" };
constexpr int N = kNone;
} // namespace

const ParamDef* Algorithm::find (int num) const
{
    for (auto& p : params)
        if (p.num == num) return &p;
    return nullptr;
}

const std::map<int, Algorithm>& algorithms()
{
    static const std::map<int, Algorithm> algs = []
    {
        std::map<int, Algorithm> m;
        auto add = [&m] (int id, const char* name, const char* sh, bool single,
                         std::vector<ParamDef> ps, std::vector<Page> pages)
        {
            Algorithm a; a.id = id; a.name = name; a.shortName = sh; a.single = single;
            a.params = std::move (ps); a.pages = std::move (pages);
            m[id] = std::move (a);
        };

        add (0, "Random Hall", "HALL", true, {
            P(0,"SIZE","Room Size",63), P(2,"RTIM","Mid Reverb Time",63), P(3,"XOVR","Bass Crossover",62),
            P(4,"BASS","Bass Multiply",9), P(5,"ROLL","Hi-Freq Rolloff",63), P(6,"TDCY","Treble Decay",15),
            P(7,"DIFF","Diffusion",99), P(8,"PDLY","Predelay",500), P(9,"LINK","Size-Rtim-Sprd Link",1,Fmt::Enum,kLink),
            P(10,"SPRD","Early Echo Spread",255), P(11,"SHAP","Decay Envelope Shape",255),
            P(12,"DLY1","Echo Delay 1",500), P(13,"LVL1","Echo Level 1",15), P(14,"DLY2","Echo Delay 2",500),
            P(15,"LVL2","Echo Level 2",15), P(16,"DLY3","Echo Delay 3",1400), P(17,"LVL3","Echo Level 3",15),
            P(18,"DLY4","Echo Delay 4",1400), P(19,"LVL4","Echo Level 4",15), P(20,"SPIN","Spin",48),
            P(21,"WAND","Wander",255), P(22,"FBK3","Echo Feedback 3",30), P(23,"FBK4","Echo Feedback 4",30),
            P(24,"RLVL","Reverb Level",25), P(25,"SHLF","Shelf",25) },
            { {"COARSE",{2,11,10,0,5,8},{"RTM","SHP","SPR","SIZ","HFC","PDLY"}},
              {"DECAY",{4,3,6,7,9,24},{"BAS","XOV","TDC","DIF","LNK","RLVL"}},
              {"MOTION",{20,21,2,25,N,N},{"SPN","WAN","RTM","SHLF",nullptr,nullptr}},
              {"ECHOES 1-2",{12,13,14,15,2,24},{"DL1","LV1","DL2","LV2","RTM","RLVL"}},
              {"ECHOES 3-4",{16,17,22,18,19,23},{"DL3","LV3","FB3","DL4","LV4","FB4"}} });

        add (1, "Random Ambience", "AMB", true, {
            P(0,"SIZE","Room Size",63), P(2,"RTIM","Reverb Time",63), P(3,"RLVL","Reverb Level",25),
            P(4,"ROLL","Hi Freq Rolloff",15), P(5,"SPIN","Spin",48), P(6,"WAND","Wander",255),
            P(7,"DIFF","Diffusion",99), P(8,"PDLY","Predelay",1199), P(9,"DDLY","Dry Delay",1199) },
            { {"COARSE",{2,3,0,4,7,8},{"RT","RVL","SIZ","ROL","DIF","PDLY"}},
              {"FINE",{5,6,9,N,N,N},{"SPN","WAN","DDLY",nullptr,nullptr,nullptr}} });

        add (2, "Rich Plate", "PLAT", true, {
            P(0,"SIZE","Room Size",63), P(2,"RTIM","Mid Reverb Time",63), P(3,"XOVR","Bass Crossover",62),
            P(4,"BASS","Bass Multiply",9), P(5,"ROLL","Hi-Freq Rolloff",63), P(6,"TDCY","Treble Decay",15),
            P(7,"DIFF","Diffusion",99), P(8,"PDLY","Predelay",500), P(9,"LINK","Size-RTim-Sprd Link",1,Fmt::Enum,kLink),
            P(10,"SPRD","Early Echo Spread",255), P(11,"SHAP","Decay Envelope Shape",255),
            P(12,"DLY1","Echo Delay 1",1000), P(13,"FBK1","Echo Feedback 1",30), P(14,"DLY2","Echo Delay 2",1000),
            P(15,"FBK2","Echo Feedback 2",30), P(16,"DLY3","Echo Delay 3",500), P(17,"LVL3","Echo Level 3",15),
            P(18,"DLY4","Echo Delay 4",500), P(19,"LVL4","Echo Level 4",15), P(20,"DLY5","Echo Delay 5",1400),
            P(21,"LVL5","Echo Level 5",15), P(22,"FBK5","Echo Feedback 5",30), P(23,"DLY6","Echo Delay 6",1400),
            P(24,"LVL6","Echo Level 6",15), P(25,"FBK6","Echo Feedback 6",30), P(26,"SPIN","Spin",255),
            P(27,"WAND","Wander",255), P(28,"RLVL","Reverb Level",25), P(29,"RAND","Randomization",99) },
            { {"COARSE",{2,11,10,0,5,8},{"RTM","SHP","SPR","SIZ","HFC","PDLY"}},
              {"DECAY",{4,3,6,7,9,28},{"BAS","XOV","TDC","DIF","LNK","RLVL"}},
              {"ECHOES 1-2",{29,N,12,13,14,15},{"RAN",nullptr,"DL1","FB1","DL2","FB2"}},
              {"ECHOES 3-4",{16,17,18,19,2,28},{"DL3","LV3","DL4","LV4","RTM","RLVL"}},
              {"ECHOES 5-6",{20,21,22,23,24,25},{"DL5","LV5","FB5","DL6","LV6","FB6"}},
              {"MOTION",{26,27,N,N,N,N},{"SPN","WAN",nullptr,nullptr,nullptr,nullptr}} });

        add (3, "Stereo Adjust", "SADJ", true, {
            P(0,"MSTR","Master Stereo Level",220), P(1,"BASS","Stereo Bass",49), P(2,"LTRB","Treble Left",49),
            P(3,"RTRB","Treble Right",49), P(4,"SPEQ","Spatial Equalization",49), P(5,"BXOV","Bass Crossover",62),
            P(6,"TXOV","Treble Crossover",62), P(7,"TXLR","L&R Treble Crossover",62), P(8,"TREB","Stereo Treble",49),
            P(9,"ROT","Rotation",127), P(10,"BAL","Balance",255), P(11,"D-EM","De-Emphasis",1,Fmt::Enum,kOnOff),
            P(12,"11uS","Lch 1/2 Sample Dly",1,Fmt::Enum,kOnOff), P(13,"RFnS","Rch Flip'n'Swap",3),
            P(14,"DLAY","Lch 5sec Dly Rch",500), P(15,"LDLY","Lch Delay-#Samples",500),
            P(16,"RDLY","Rch Delay-#Samples",500), P(17,"LFIN","Lch Fine Delay",500),
            P(18,"RFIN","Rch Fine Delay",500), P(19,"LFBK","Lch Coarse Feedback",198),
            P(20,"Lfbk","Lch Fine Feedback",198), P(21,"RFBK","Rch Coarse Feedback",198),
            P(22,"Rfbk","Rch Fine Feedback",198), P(23,"L-DC","Lch DC Offset",198),
            P(24,"R-DC","Rch DC Offset",198), P(25,"DCSW","DC Offset Nulling",2) },
            { {"MASTER",{0,10,9,1,8,4},{"LVL","BAL","ROT","BAS","TRB","SPEQ"}},
              {"EQ/DELAY",{14,5,6,7,2,3},{"DLY","BXO","TXO","TXLR","TBL","TBR"}},
              {"UTILITY",{12,11,13,25,23,24},{"SAM","DEMP","RFS","DC","DCL","DCR"}},
              {"DELAYS",{15,19,16,21,N,N},{"LDL","LFB","RDL","RFB",nullptr,nullptr}},
              {"FINE DLY",{17,20,18,22,N,N},{"LFD","LFF","RFD","RFF",nullptr,nullptr}} });

        add (4, "Stereo Pitch Shift", "SPCH", true, {
            P(0,"BNPS","Bandpass",1,Fmt::Enum,kOnOff), P(6,"RDLY","Right Predelay",255), P(7,"LDLY","Left Predelay",255),
            P(8,"RFBK","R Shifter Feedback",127), P(9,"LFBK","L Shifter Feedback",127),
            P(10,"MODE","Mono/Stereo",1,Fmt::Enum,{"MONO","STEREO"}), P(11,"SYNC","Auto Reset",1,Fmt::Enum,kOnOff),
            P(12,"GLDL","Pitch Glide L & L/R",10), P(13,"PCHL","Pitch Shift L & L/R",36),
            P(14,"FINL","Fine Pitch L & L/R",64), P(15,"GLDR","Pitch Glide R",10),
            P(16,"PCHR","Pitch Shift R",36), P(17,"FINR","Fine Pitch R",64) },
            { {"PITCH",{10,11,13,14,16,17},{"MOD","SNC","PCH","FIN","PCH","FIN"}},
              {"DELAY",{7,9,6,8,N,0},{"LDL","FBL","RDL","FBR",nullptr,"BNPS"}},
              {"GLIDE",{12,15,N,N,N,N},{"GLL","GLR",nullptr,nullptr,nullptr,nullptr}} });

        add (5, "Dual Delays", "DDLY", false, {
            P(0,"FDLY","Flange Glide Delay",959), P(1,"LFBD","L Flange Base Delay",959),
            P(2,"RFBD","R Flange Base Delay",959), P(3,"LFLG","L Flange Gain",198), P(4,"RFLG","R Flange Gain",198),
            P(5,"APD1","L All-Pass Delay",479), P(6,"APG1","L All-Pass Gain",191), P(7,"APD2","R All-Pass Delay",479),
            P(8,"APG2","R All-Pass Gain",191), P(9,"DLY1","L->L Delay",29999), P(10,"FBK1","L->L Feedback",198),
            P(11,"DLY2","R->R Delay",29999), P(12,"FBK2","R->R Feedback",198), P(13,"DLY3","L->R Delay",29999),
            P(14,"FBK3","L->R Feedback",198), P(15,"DLY4","R->L Delay",29999), P(16,"FBK4","R->L Feedback",198),
            P(17,"LDLY","Left Out Delay",29999), P(18,"RDLY","Right Out Delay",29999),
            P(19,"LPAN","Left Out Pan L-R",127), P(20,"RPAN","Right Out Pan R-L",127) },
            { {"FLANGE",{0,1,2,3,4,N},{"FDL","FBD","FBD","LFG","RFG",nullptr}},
              {"MAIN",{9,10,11,12,N,N},{"DL1","FB1","DL2","FB2",nullptr,nullptr}},
              {"ALLPASS",{6,5,N,8,7,N},{"AP1","APD1",nullptr,"AP2","APD2",nullptr}},
              {"CROSS",{13,14,15,16,N,N},{"DL3","FB3","DL4","FB4",nullptr,nullptr}},
              {"OUTPUT",{17,19,N,18,20,N},{"LDL","LPAN",nullptr,"RDL","RPAN",nullptr}} });

        add (6, "Split Chamber", "CHMB", false, {
            P(0,"SIZE","Room Size",111), P(1,"XOVR","Bass Crossover",62), P(2,"BASS","Bass Multiply",9),
            P(3,"TDCY","Treble Decay",15), P(4,"PDLY","Predelay",500), P(5,"RTIM","Mid Reverb Time",63),
            P(6,"RAND","Randomization",99), P(7,"SPRD","Early Echo Spread",255),
            P(8,"SHAP","Decay Envelope Shape",255), P(9,"LINK","Size-RTim-Sprd Link",1,Fmt::Enum,kLink),
            P(10,"DIFF","Diffusion",99) },
            { {"COARSE",{5,2,1,0,3,4},{"RTM","BAS","XOV","SIZ","TDC","PDLY"}},
              {"FINE",{6,10,8,7,9,N},{"RAN","DIF","SHP","SPR","LNK",nullptr}} });

        add (7, "Mono Pitch Shift", "MPCH", false, {
            P(0,"DLY","Predelay",255), P(1,"FBK","Shifter Feedback",127),
            P(2,"MODE","Stereo/Mono",1,Fmt::Enum,{"STEREO","MONO"}), P(3,"SYNC","Mono Pitch Sync",1,Fmt::Enum,kOnOff),
            P(4,"RATE","Pitch Glide",447), P(5,"PCH","Coarse Pitch Shift",36), P(6,"FIN","Fine Pitch Shift",64),
            P(7,"BNPS","Bandpass",1,Fmt::Enum,kOnOff) },
            { {"PITCH",{5,6,0,1,N,7},{"PCH","FIN","DLY","FBK",nullptr,"BNPS"}},
              {"MODE",{4,2,3,N,N,N},{"GLD","MOD","SNC",nullptr,nullptr,nullptr}} });

        add (8, "Compressor", "COMP", false, {
            P(0,"DLY","Front End Delay",24), P(1,"SLP","Compressor Slope",254), P(2,"GAIN","Compressor Max Gain",24),
            P(3,"THRS","Compressor Threshold",40), P(4,"ATC","Attack Time",7), P(5,"REL","Release Time",22),
            P(6,"EXS","Expander Slope",254), P(7,"EXG","Expander Max Gain",24), P(8,"EXT","Expander Threshold",70) },
            { {"COMPRESSOR",{3,1,2,4,5,0},{"THR","SLP","GAIN","ATC","RTC","DLY"}},
              {"EXPANDER",{8,6,7,N,N,N},{"EXT","EXS","EXG",nullptr,nullptr,nullptr}} });

        add (9, "PONS", "PONS", false, { P(0,"PONS","PONS On/Off",1,Fmt::Enum,kOnOff), P(1,"DITH","Dither Gain",254) },
            { {"PONS",{0,1,N,N,N,N},{"DITH","GAIN",nullptr,nullptr,nullptr,nullptr}} });

        add (10, "Small Stereo Adjust", "SSAJ", false, {
            P(0,"MSTR","Master Stereo Level",220), P(1,"BAL","Balance",255), P(2,"ROT","Rotation",127),
            P(3,"SPEQ","Spatial EQ",49), P(4,"BASL","Bass Left",49), P(5,"BASR","Bass Right",49),
            P(6,"LTRB","Treble Left",49), P(7,"RTRB","Treble Right",49), P(8,"BXOV","Bass Crossover",62),
            P(9,"TXLR","L&R Treble Crossover",62), P(10,"RFnS","Rch Flip and Swap",3) },
            { {"MASTER",{0,1,4,5,8,3},{"MST","BAL","BAS","BAS","BXO","SPEQ"}},
              {"TREBLE",{9,6,7,2,10,N},{"TXO","TBL","TBR","ROT","RFS",nullptr}} });
        return m;
    }();
    return algs;
}

const Algorithm* algorithm (int id)
{
    auto& a = algorithms();
    auto it = a.find (id);
    return it == a.end() ? nullptr : &it->second;
}

const juce::StringArray& patchSources()
{
    static const juce::StringArray s = []
    {
        juce::StringArray a { "OFF", "Cntlr-0", "ModWheel", "Breath", "Cntlr-3", "FootPedal", "PortaTime",
                              "Volume", "Balance", "Cntlr-9", "Pan", "Expression", "Cntlr-12", "Cntlr-13",
                              "Cntlr-14", "Cntlr-15", "GP Cntlr-1", "GP Cntlr-2", "GP Cntlr-3", "GP Cntlr-4" };
        for (int c = 20; c <= 31; ++c) a.add ("Cntlr-" + juce::String (c));
        a.addArray (juce::StringArray { "Sustain", "PortaSw", "SostenSw", "SoftPedal" });
        for (int c = 68; c <= 79; ++c) a.add ("Switch-" + juce::String (c));
        a.addArray (juce::StringArray { "GP Cntlr-5", "GP Cntlr-6", "GP Cntlr-7", "GP Cntlr-8" });
        for (int c = 84; c <= 95; ++c) a.add ("Switch-" + juce::String (c));
        a.addArray (juce::StringArray { "PitchWheel", "AfterTouch", "LastNote", "LastVel", "MidiClock",
                                        "SoftKnob", "L-Envelope", "R-Envelope", "LFO_1" });
        return a;
    }();
    return s;
}

const juce::StringArray& configNames()
{
    static const juce::StringArray c { "SINGLE", "DUAL-MONO", "CASCADE" };
    return c;
}

const std::map<int, ParamDef>& setupParams()
{
    static const std::map<int, ParamDef> m = []
    {
        std::map<int, ParamDef> s;
        auto add = [&s] (ParamDef d) { s[d.num] = d; };
        add (P(0,"LMTR","L Meter Select",2,Fmt::Meter));
        add (P(1,"RMTR","R Meter Select",2,Fmt::Meter));
        add (P(4,"BAL0","Input Balance 0",127));
        add (P(5,"BAL1","Input Balance 1",127));
        add (P(6,"FDBK","Cascade Feedback",198));
        add (P(7,"OMIX","Master Mix Out",127));
        add (P(8,"AMIX","Mach A Mix",127));
        add (P(9,"BMIX","Mach B Mix",127));
        add (P(10,"LVL0","Input Level 0",25));
        add (P(11,"LVL1","Input Level 1",25));
        add (P(12,"CONF","Machine Config",2,Fmt::Enum,configNames()));
        add (P(13,"EFFA","Effect A Select",149,Fmt::Effect));
        add (P(14,"EFFB","Effect B Select",149,Fmt::Effect));
        add (P(18,"LFOS","LFO Shape",3,Fmt::Enum,{"SINE","TRIANGLE","SQUARE","RANDOM"}));
        add (P(19,"LFOR","LFO Rate",250,Fmt::Lfo));
        for (int k = 0; k < 2; ++k)
        {
            const int b = 20 + k * 5; const juce::String n (k + 1);
            add (P(b,   ("SRC" + n).toRawUTF8(), ("Patch " + n + " Source").toRawUTF8(), 72, Fmt::Source));
            add (P(b+1, ("DST" + n).toRawUTF8(), ("Patch " + n + " Dest").toRawUTF8(), 33, Fmt::Dest));
            add (P(b+2, ("SCL" + n).toRawUTF8(), ("Patch " + n + " Scale").toRawUTF8(), 255));
            add (P(b+3, ("THR" + n).toRawUTF8(), ("Patch " + n + " Thres").toRawUTF8(), 127));
            add (P(b+4, ("VAL" + n).toRawUTF8(), ("Patch " + n + " Value").toRawUTF8(), 255));
        }
        return s;
    }();
    return m;
}

std::vector<Page> setupPages (int config)
{
    Page levels, mix;
    switch (config)
    {
        case 1:
            levels = { "LEVELS", { 10, 4, 11, 5, N, N }, { "AIN", "ABAL", "BIN", "BBAL", nullptr, nullptr } };
            mix    = { "MIX", { 8, 9, N, N, N, N }, { "AMIX", "BMIX", nullptr, nullptr, nullptr, nullptr } };
            break;
        case 2:
            levels = { "LEVELS", { 10, 4, 6, N, N, N }, { "INPT", "BAL", "FDBK", nullptr, nullptr, nullptr } };
            mix    = { "MIX", { 8, 9, 7, N, N, N }, { "AMIX", "BMIX", "OMIX", nullptr, nullptr, nullptr } };
            break;
        default:
            levels = { "LEVELS", { 10, 4, 11, 5, N, N }, { "ALVL", "ABAL", "DLVL", "DBAL", nullptr, nullptr } };
            mix    = { "MIX", { 7, N, N, N, N, N }, { "OMIX", nullptr, nullptr, nullptr, nullptr, nullptr } };
            break;
    }
    return { { "SETUP", { kVSetupPre, kVSetupReg, 13, config == 0 ? N : 14, N, kVSoftSlider },
               { "PRE", "REG", "EFA", "EFB", nullptr, "SOFT" } },
             levels, mix,
             { "LFO/METERS", { 18, 19, N, N, 0, 1 }, { "SHP", "RATE", nullptr, nullptr, "LMTR", "RMTR" } },
             { "MIDI/MOD", { kVPatchSel, kVPatchSrc, kVPatchSrc + 1, kVPatchSrc + 2, kVPatchSrc + 3, kVPatchSrc + 4 },
               { "SEL", "SRC", "DEST", "SCL", "THR", "VAL" } } };
}

const Page& programSelectPage()
{
    static const Page p { "PROGRAM", { kVProgPre, kVProgReg, N, N, N, kVSoftSlider },
                          { "PRE", "REG", nullptr, nullptr, nullptr, "SOFT" } };
    return p;
}

const Page& effectPatchPage()
{
    static const Page p { "MIDI/MOD", { kVPatchSel, kVPatchSrc, kVPatchSrc + 1, kVPatchSrc + 2, kVPatchSrc + 3, kVPatchSrc + 4 },
                          { "SEL", "SRC", "DEST", "SCL", "THR", "VAL" } };
    return p;
}

namespace
{
const char* levelName (int config, int param, bool longName)
{
    struct E { int c, p; const char* s; const char* l; };
    static const E table[] = {
        {0,10,"ALVL","Analog Level"},{0,4,"ABAL","Analog Balance"},{0,11,"DLVL","Digital Level"},
        {0,5,"DBAL","Digital Balance"},{0,7,"OMIX","Wet Dry Mix"},
        {1,10,"AIN","Mach A Input"},{1,4,"ABAL","Mach A Balance"},{1,11,"BIN","Mach B Input"},
        {1,5,"BBAL","Mach B Balance"},{1,8,"AMIX","Mach A Mix"},{1,9,"BMIX","Mach B Mix"},
        {2,10,"INPT","Mach A Input"},{2,4,"BAL","Mach A Balance"},{2,6,"FDBK","Mach A Feedback"},
        {2,8,"AMIX","Mach A Mix"},{2,9,"BMIX","Mach B Mix"},{2,7,"OMIX","Master Mix"} };
    for (auto& e : table)
        if (e.c == config && e.p == param) return longName ? e.l : e.s;
    return nullptr;
}
} // namespace

juce::String setupLevelShortName (int config, int param, const juce::String& fb)
{
    auto* n = levelName (config, param, false); return n ? juce::String (n) : fb;
}
juce::String setupLevelLongName (int config, int param, const juce::String& fb)
{
    auto* n = levelName (config, param, true); return n ? juce::String (n) : fb;
}

const std::map<int, ParamDef>& modParams()
{
    static const std::map<int, ParamDef> m = []
    {
        std::map<int, ParamDef> s;
        for (int k = 0; k < 4; ++k)
        {
            const int b = k * 5; const juce::String n (k + 1);
            s[b]   = P(b,   ("SRC" + n).toRawUTF8(), ("Patch " + n + " Source").toRawUTF8(), 72, Fmt::Source);
            s[b+1] = P(b+1, ("DST" + n).toRawUTF8(), ("Patch " + n + " Dest").toRawUTF8(), 33, Fmt::Dest);
            s[b+2] = P(b+2, ("SCL" + n).toRawUTF8(), ("Patch " + n + " Scale").toRawUTF8(), 255);
            s[b+3] = P(b+3, ("THR" + n).toRawUTF8(), ("Patch " + n + " Thres").toRawUTF8(), 127);
            s[b+4] = P(b+4, ("VAL" + n).toRawUTF8(), ("Patch " + n + " Value").toRawUTF8(), 255);
        }
        return s;
    }();
    return m;
}

const std::vector<Page>& modPages()
{
    static const std::vector<Page> pages { effectPatchPage() };
    return pages;
}

const std::map<int, ParamDef>& utilParams()
{
    static const std::map<int, ParamDef> m = []
    {
        juce::StringArray ch;
        for (int i = 1; i <= 16; ++i) ch.add ("CH " + juce::String (i));
        ch.add ("OMNI");
        std::map<int, ParamDef> s;
        auto add = [&s] (ParamDef d) { s[d.num] = d; };
        add (P(0,"LDLT","Level Delta",200,Fmt::Db200));
        add (P(5,"CHNG","Change Mode",1,Fmt::Enum,{"BYPASS","MUTE"}));
        add (P(6,"BYPM","Bypass Mode",1,Fmt::Enum,{"BYPASS","INMUTE"}));
        add (P(7,"AUTO","Automation Mode",3,Fmt::Enum,{"OFF","NREG-PARAM","SYSEX","PGM-CHANGE"}));
        add (P(8,"SYSC","MIDI System Chnl",16,Fmt::Enum,ch));
        add (P(9,"ACH","MIDI Mach A Chnl",16,Fmt::Enum,ch));
        add (P(10,"BCH","MIDI Mach B Chnl",16,Fmt::Enum,ch));
        add (P(11,"MAPA","Map Table A Mode",2,Fmt::Enum,{"OFF","FIX","MAP"}));
        add (P(12,"MAPB","Map Table B Mode",2,Fmt::Enum,{"OFF","FIX","MAP"}));
        add (P(18,"EVNT","Event List Mode",2,Fmt::Enum,{"OFF","STC","MTC"}));
        add (P(25,"COPY","Copy Protect",1,Fmt::Enum,{"DISABLE","ENABLE"}));
        add (P(32,"DUNT","Delay Units",2,Fmt::Enum,{"TIME","FRAMES","BEAT/MIN"}));
        add (P(33,"PUNT","Pitch Units",1,Fmt::Enum,{"INTERVAL","%-CPEX"}));
        add (P(34,"DDLY","Bulk Dump Delay",3,Fmt::Enum,{"2ms","50ms","100ms","200ms"}));
        add (P(35,"IN","Input Routing",3,Fmt::InRoute));
        add (P(36,"OUT","Output Routing",3));
        add (P(37,"DCON","Digital Input Conn",2,Fmt::Enum,{"XLR","RCA","OPT"}));
        add (P(38,"DFMT","Digital Out Format",1,Fmt::Enum,{"SPDIF","AES"}));
        add (P(39,"RATE","Sample Rate",1,Fmt::Enum,{"48kHz","44.1kHz"}));
        add (P(40,"AEMP","Analog Emphasis",1,Fmt::Enum,{"N","Y"}));
        add (P(41,"DEMP","Digital Emphasis",1,Fmt::Enum,{"N","Y"}));
        add (P(42,"SCMS","SCMS Protection",3,Fmt::Enum,{"NO-COPY","ONE-COPY","MULT-COPY","AES-PRO"}));
        add (P(43,"LOCK","Panel Lock",1,Fmt::Enum,kOnOff));
        add (P(44,"IN L","MDAC L-Input Lvl",200,Fmt::Db200));
        add (P(45,"IN R","MDAC R-Input Lvl",200,Fmt::Db200));
        add (P(46,"OUTL","MDAC L-Output Lvl",200,Fmt::Db200));
        add (P(47,"OUTR","MDAC R-Output Lvl",200,Fmt::Db200));
        add (P(48,"BYPA","Bypass A",1,Fmt::Enum,kOnOff));
        add (P(49,"BYPB","Bypass B",1,Fmt::Enum,kOnOff));
        add (P(50,"XMTR","Transmit Meter",1,Fmt::Enum,kOnOff));
        add (P(51,"XTC","Transmit Timecode",1,Fmt::Enum,kOnOff));
        return s;
    }();
    return m;
}

const std::vector<Page>& controlPages()
{
    // After the 300L LARC Control mode pages
    static const std::vector<Page> v {
        { "I/O", { 39, 37, 35, 36, 38, N }, { "CLK", "DIN", "INP", "OUT", "OFMT", nullptr } },
        { "EMPH/SCMS", { 40, 42, N, N, 41, N }, { "AEMP", "SCMS", nullptr, nullptr, "DEMP", nullptr } },
        { "BYPASS/LOAD", { 25, 6, 5, N, 48, 49 }, { "COPY", "BYP", "LOAD", nullptr, "BYPA", "BYPB" } },
        { "MIDI", { 7, 8, 9, 10, 34, 50 }, { "AUTO", "SYS", "MCHA", "MCHB", "DDLY", "XMTR" } },
        { "MIDI MAPS", { 11, 12, N, N, N, N }, { "MAPA", "MAPB", nullptr, nullptr, nullptr, nullptr } },
        { "UNITS/TC", { 32, 33, 18, 51, N, 43 }, { "DUNT", "PUNT", "TC", "XTC", nullptr, "LOCK" } },
        { "LEVELS", { 44, 45, 46, 47, N, 0 }, { "INL", "INR", "OUTL", "OUTR", nullptr, "TRIM" } } };
    return v;
}

const std::vector<Page>& levelPages() { return controlPages(); }

const std::vector<Preset>& setupPresets()
{
    // Read from a V3 unit's ROM (Preset Setup requests, opcode 0x04): number, name, config, and the
    // effect indexes it loads into machines A and B (-1 = unused).
    static const std::vector<Preset> v {
        {101,"Large Hall",0,0,-1},{102,"Medium Hall",0,1,-1},{103,"Small Hall",0,2,-1},{104,"*Church",0,3,-1},{105,"*Rooms",0,4,-1},
        {106,"RehursalRoom",0,5,-1},{107,"*Chamber",0,6,-1},{108,"LiveDrumRoom",0,7,-1},{109,"*Studio A",0,8,-1},{110,"*Studio B",0,9,-1},
        {111,"*Brick Wall",0,10,-1},{112,"*Deep End",0,11,-1},{113,"Oil Tanker",0,12,-1},{114,"*Synth Hall",0,13,-1},{115,"Dance Hall",0,14,-1},
        {116,"*Ambience",0,15,-1},{117,"In A Room",0,16,-1},{118,"Stairwell",0,17,-1},{119,"*Hangar",0,18,-1},{120,"MarbleFoyer",0,19,-1},
        {121,"EarlyReflect",0,20,-1},{122,"Lecture Hall",0,21,-1},{123,"*CarInterior",0,22,-1},{124,"Score Stage",0,23,-1},{125,"Gate It!!",0,24,-1},
        {126,"*Rich Plate",0,25,-1},{127,"Glossy Plate",0,26,-1},{128,"Warm Plate",0,27,-1},{129,"Perc Plate",0,28,-1},{130,"Contem-Plate",0,29,-1},
        {131,"*EKO Plate",0,30,-1},{132,"Bright Plate",0,31,-1},{133,"*Round Plate",0,32,-1},{134,"StereoAdjust",0,33,-1},{135,"Phase Invert",0,34,-1},
        {136,"2 Frame Dly",0,35,-1},{137,"3 Frame Dly",0,36,-1},{138,"4 Frame Dly",0,37,-1},{139,"MS Decode",0,38,-1},{140,"*MultiEchoes",0,39,-1},
        {141,"LFO Panner",0,40,-1},{142,"Telephone",0,41,-1},{143,"*StereoShift",0,42,-1},{144,"Octave Down",0,43,-1},{145,"Vox Chorus",0,44,-1},
        {146,"Pole Flange",0,45,-1},{147,"Bulkie Roll",0,46,-1},{148,"Heavy Roll",0,47,-1},{149,"*Going,Going",0,48,-1},{150,"Zorch!",0,49,-1},
        {201,"Rev/Rev",1,65,66},{202,"Rev/Dly",1,67,56},{203,"Rev/Pch",1,69,86},{204,"Rev/Comp",1,71,95},{205,"Dly/Dly",1,58,61},
        {206,"*Dly/Pch",1,50,88},{207,"Dly/Comp",1,51,96},{208,"*Pch/Pch",1,87,90},{209,"Pch/Comp",1,94,96},{210,"Comp/Comp",1,95,96},
        {211,"Slow Spin",1,56,58},{212,"WideFlang",1,54,55},{213,"X-Traffic",1,61,59},{214,"*GearUp",1,87,89},{215,"TwoRooms",1,79,73},
        {216,"TwoHalls",1,84,74},{217,"*Verbs",1,81,75},{218,"*RevPan",1,71,72},{219,"Up&Down",1,91,92},{220,"MyGuitar",1,86,63},
        {221,"EnvSpooge",1,63,57},{222,"Flng&Dlys",1,64,51},{223,"*Dly Daze",1,53,52},{224,"Clusters",1,61,53},{225,"2 Flanges",1,55,88},
        {301,"Rev->*Dly",2,65,50},{302,"*Dly->*Rev",2,50,78},{303,"Rev->Pch",2,71,86},{304,"Pch->Rev",2,88,67},{305,"Rev->Comp",2,69,95},
        {306,"Comp->Rev",2,96,73},{307,"Dly->Pch",2,58,85},{308,"Pch->*Dly",2,94,52},{309,"*Dly->Comp",2,53,95},{310,"Comp->*Dly",2,95,62},
        {311,"Pch->Comp",2,86,95},{312,"*SurrVerb",2,84,98},{313,"*V3Comp",2,98,95},{314,"V3Chamber",2,65,97},{315,"*SpaceOut",2,75,53},
        {316,"*JetVerb",2,76,64},{317,"BigBricks",2,77,96},{318,"Rev->EKOz",2,74,61},{319,"REV->Korus",2,70,58},{320,"Over!Top",2,54,55},
        {321,"GuitarXP",2,60,56},{322,"*EKO->Faze",2,89,57},{323,"Verb->Down",2,84,90},{324,"*The Sky",2,88,59},{325,"Spinola",2,58,99} };
    return v;
}

const std::vector<Preset>& effectPresets()
{
    // Read from a V3 unit's ROM (Preset Effect requests, opcode 0x05), index 0-99 = Effect Select
    // value. 0-49 load in Single setups, 50-99 in split setups. The manual's split list is wrong here:
    // there is no 616, and 011 Panola exists.
    static const std::vector<Preset> v {
        {101,"Large Hall",0},{102,"Medium Hall",0},{103,"Small Hall",0},{104,"*Church",0},{105,"*Rooms",0},
        {106,"RehursalRoom",0},{107,"*Chamber",0},{108,"LiveDrumroom",0},{109,"*Studio A",0},{110,"*Studio B",0},
        {111,"*Brick Wall",0},{112,"*Deep End",0},{113,"Oil Tanker",0},{114,"*Synth Hall",0},{115,"Dance Hall",0},
        {201,"*Ambience",1},{202,"In A Room",1},{203,"Stairwell",1},{204,"*Hangar",1},{205,"MarbleFoyer",1},
        {206,"EarlyReflect",1},{207,"Lecture Hall",1},{208,"*CarInterior",1},{209,"Score Stage",1},{210,"Gate It!!",1},
        {301,"*Rich Plate",2},{302,"Glossy Plate",2},{303,"Warm Plate",2},{304,"Perc Plate",2},{305,"Contem-Plate",2},
        {306,"*EKO Plate",2},{307,"Bright Plate",2},{308,"*Round Plate",2},{401,"StereoAdjust",3},{402,"Phase Invert",3},
        {403,"2 Frame Dly",3},{404,"3 Frame Dly",3},{405,"4 Frame Dly",3},{406,"MS Decode",3},{407,"*MultiEchoes",3},
        {408,"LFO Panner",3},{409,"Telephone",3},{501,"*StereoShift",4},{502,"Octave Down",4},{503,"Vox Chorus",4},
        {504,"Pole Flange",4},{505,"Bulkie Roll",4},{506,"Heavy Roll",4},{507,"*Going,Going",4},{508,"Zorch!",4},
        {601,"*Dual Delays",5},{602,"Space Delays",5},{603,"*Pingo Pongo",5},{604,"*3Voice Dlys",5},{605,"OverTheTop1",5},
        {606,"OverTheTop2",5},{607,"LFO:FazeDlys",5},{608,"Env:Phazer",5},{609,"Chorus",5},{610,"*Sky Delays",5},
        {611,"LFO:Pan&Faze",5},{612,"Chorus+EKOz",5},{613,"*Wall Slaps",5},{614,"Env:Peak",5},{615,"NegativeFlng",5},
        {701,"Chamber",6},{702,"Key Chamber",6},{703,"Drum Chamber",6},{704,"Plate",6},{705,"Guitar Room",6},
        {706,"Big & Short",6},{707,"\"U\"Chamber",6},{708,"*'L'chamber",6},{709,"Basement",6},{710,"Big Hall",6},
        {711,"*Great Room",6},{712,"*Great Hall",6},{713,"Big Bricks",6},{714,"*Joe's B&G",6},{715,"Joe's Garage",6},
        {716,"Sizzle City",6},{717,"*Drum Rooms",6},{718,"*BigBathroom",6},{719,"*Delay Room",6},{720,"Recital Hall",6},
        {801,"Mono Shift",7},{802,"Guit Shift",7},{803,"*Up Shift",7},{804,"Sky Down",7},{805,"Env*EKOShift",7},
        {806,"Echo Down",7},{807,"HalfStepsUp",7},{808,"HalfStepsDn",7},{809,"Octave Down",7},{810,"Vocal Shift",7},
        {901,"EZ Comp 2:1",8},{902,"DrumComp 3:1",8},{1,"PONS+Dither",9},{10,"*SmallStAdj",10},{11,"Panola",10} };
    return v;
}

juce::String setupLabel (int idx)
{
    if (idx < 0) return "---";
    if (idx < 100 && idx < (int) setupPresets().size())
        return "P" + juce::String (setupPresets()[(size_t) idx].number) + " " + setupPresets()[(size_t) idx].name;
    return "R" + juce::String (idx - 99).paddedLeft ('0', 3) + " Register";
}

juce::String effectLabel (int idx)
{
    if (idx < 0) return "---";
    if (idx < 100 && idx < (int) effectPresets().size())
        return "P" + juce::String (effectPresets()[(size_t) idx].number).paddedLeft ('0', 3) + " "
               + effectPresets()[(size_t) idx].name;
    return "R" + juce::String (idx - 99).paddedLeft ('0', 3) + " Register";
}

int setupNumberToIndex (int number)
{
    auto& s = setupPresets();
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i].number == number) return (int) i;
    return -1;
}

int effectAlgorithmForIndex (int idx)
{
    if (idx < 0 || idx >= (int) effectPresets().size()) return -1;
    return effectPresets()[(size_t) idx].alg;
}

juce::String formatValue (const ParamDef& d, int v, int config, const Algorithm* destAlg)
{
    switch (d.fmt)
    {
        case Fmt::Enum:
            return juce::isPositiveAndBelow (v, d.enumNames.size()) ? d.enumNames[v] : juce::String (v);
        case Fmt::Meter:
        {
            static const juce::StringArray m[3] = { { "ANA-IN", "DIG-IN", "FX-OUT" },
                                                    { "LCH-IN", "RCH-IN", "FXOUT" },
                                                    { "INPUT", "MID-PT", "OUTPUT" } };
            auto& a = m[juce::jlimit (0, 2, config)];
            return juce::isPositiveAndBelow (v, a.size()) ? a[v] : juce::String (v);
        }
        case Fmt::InRoute:
        {
            static const juce::StringArray r[3] = { { "ANALOG", "DIGITAL", "ANA+DIG" },
                                                    { "ANALOG", "DIGITAL", "A>L D>R", "D>L A>R" },
                                                    { "ANALOG", "DIGITAL" } };
            auto& a = r[juce::jlimit (0, 2, config)];
            return juce::isPositiveAndBelow (v, a.size()) ? a[v] : juce::String (v);
        }
        case Fmt::Effect: return effectLabel (v);
        case Fmt::Source: return juce::isPositiveAndBelow (v, patchSources().size()) ? patchSources()[v] : juce::String (v);
        case Fmt::Dest:
            if (destAlg != nullptr)
                if (auto* p = destAlg->find (v)) return p->shortName;
            return "P" + juce::String (v);
        case Fmt::Db200: return juce::String ((v - 100) / 10.0, 1) + "dB";
        case Fmt::Lfo:   return v == 0 ? juce::String ("OFF") : juce::String (v * 0.02, 2) + "Hz";
        case Fmt::Raw:
        default:         return juce::String (v);
    }
}
} // namespace m300
