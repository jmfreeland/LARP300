// LARC-style remote console for the Lexicon 300 (layout after the 300L LARC).
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "DotMatrix.h"
#include "PresetBrowser.h"

class ConsoleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ConsoleLookAndFeel();
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

// LARC key: dark (white legend) or light (black legend) cap, optional sub-legend and LED.
class LarcKey : public juce::Button
{
public:
    enum Style { Dark, Light, SliderKey };
    LarcKey (const juce::String& legend, Style s, const juce::String& sub = {});
    void setLed (bool on) { if (led != on) { led = on; repaint(); } }
    void setAltLed (bool on) { if (alt != on) { alt = on; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::String legend, sub;
    Style style;
    bool led = false, alt = false;
};

class HeadroomMeter : public juce::Component
{
public:
    void setLevels (float l, float r);
    void paint (juce::Graphics&) override;
private:
    float lv = 0, rv = 0;
};

class Larp300Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Larp300Editor (Larp300Processor&);
    ~Larp300Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int kW = 640, kH = 1100;

private:
    enum class Mode { Setup, Program, Control };

    // What a slider is bound to after resolving the page's virtual slot codes.
    struct Binding
    {
        int code = m300::kNone;   // raw slot code from the page
        int domain = -1, param = -1, max = 0;
        juce::String label;
        bool isVirtual() const { return code >= 900; }
        bool active() const { return code != m300::kNone && max > 0; }
    };

    struct Strip
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<LarcKey> key;
        Binding b;
        bool vernier = false;
        int vernierLo = 0, vernierHi = 0;
    };

    struct Console : juce::Component
    {
        Larp300Editor& ed;
        explicit Console (Larp300Editor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintConsole (g); }
    };

    void timerCallback() override;
    void paintConsole (juce::Graphics&);
    void layoutConsole();

    // modes / pages
    void setMode (Mode m, int page = 0);
    std::vector<m300::Page> pages() const;
    void gotoPage (int p);
    void bindPage (bool request);
    Binding resolve (int code, const char* label) const;
    int  bindingValue (const Binding&) const;
    void setBindingValue (const Binding&, int v);
    juce::String bindingText (const Binding&, bool compact) const;
    juce::String longLabel (const Binding&) const;

    // keys
    void sliderKey (int i);
    void progKey (bool registers);
    void bankKey();
    void digit (int d);
    void enterKey();
    void pageKey();
    void flash (const juce::String& l1, const juce::String& l2 = {});
    void refreshDisplays();
    void refreshPorts();
    void showAlgorithmMenu();
    void mouseDown (const juce::MouseEvent&) override;
public:
    void showBrowser (bool show, bool setups = true);
    void browseTo (bool setups, int index) { browser.select (setups, index); }
    void browseLibrary (int index = 0) { showBrowser (true); browser.select (PresetBrowser::Tab::Library, index); }
private:

    Larp300Processor& proc;
    ConsoleLookAndFeel lnf;
    Console console { *this };

    DotMatrixDisplay mainDisplay { 20, 2 };
    DotMatrixDisplay sliderDisplay { 36, 2 };
    HeadroomMeter meters;
    std::array<Strip, m300::kSliders> strips;

    LarcKey kProg { "PROG", LarcKey::Dark }, kReg { "REG", LarcKey::Dark };
    LarcKey kBank { "BANK", LarcKey::Dark }, kSetup { "SETUP", LarcKey::Light, "VAR" },
            kSto { "STO", LarcKey::Light }, kCtrl { "CTRL", LarcKey::Light }, kMach { "MACH", LarcKey::Light },
            kMute { "MUTE", LarcKey::Light }, kEnter { "ENTER", LarcKey::Light }, kPage { "PAGE", LarcKey::Light };
    std::vector<std::unique_ptr<LarcKey>> numKeys;

    juce::ComboBox midiIn, midiOut, sysCh;
    juce::ToggleButton nrpnToggle { "NRPN" }, hostToggle { "ALSO VIA DAW MIDI OUT" };
    juce::TextButton rescanBtn { "RESCAN" }, resyncBtn { "RESYNC" }, sendAllBtn { "SEND ALL" }, logBtn { "MIDI LOG" },
                     browseBtn { "BROWSE" };
    PresetBrowser browser { proc };
    juce::TextEditor logView;
    juce::Array<juce::MidiDeviceInfo> inDevices, outDevices;

    Mode mode = Mode::Setup, prevMode = Mode::Setup;
    std::map<int, int> pageOf;          // per-mode page
    int selected = 0;
    bool varView = true;                // SETUP/VAR: show values under slider names
    int cueSetup = -1, cueEffect = -1;  // -1 = nothing cued
    int patchSel = 0;
    juce::String entry;
    bool pagePending = false;
    double pagePendingUntil = 0, touchUntil = 0, flashUntil = 0;
    juce::String flash1, flash2;
    juce::uint32 lastVersion = 0;
    int lastLogSize = -1, lastConfig = -1, lastAlg[2] { -2, -2 };
    bool blinkPhase = false;
    int blinkCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Larp300Editor)
};
