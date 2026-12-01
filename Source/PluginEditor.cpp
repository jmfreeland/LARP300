#include "PluginEditor.h"

using namespace m300;

namespace col
{
const juce::Colour bg        { 0xff1b1a19 };
const juce::Colour body      { 0xffcdc9c1 };
const juce::Colour bodyLight { 0xffdcd8d0 };
const juce::Colour bodyDark  { 0xffa9a49b };
const juce::Colour tray      { 0xff121212 };
const juce::Colour keyDark   { 0xff5a5855 };
const juce::Colour keyLight  { 0xffdedad3 };
const juce::Colour ink       { 0xff1c1b1a };
const juce::Colour ledOn     { 0xffff3324 };
const juce::Colour ledOff    { 0xff5a1a14 };
const juce::Colour ledAmber  { 0xffffaa22 };
const juce::Colour glass     { 0xff070606 };
} // namespace col

static juce::Font helv (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions ("Helvetica", h, bold ? juce::Font::bold : juce::Font::plain));
}

// ================================================================ LookAndFeel
ConsoleLookAndFeel::ConsoleLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2927));
    setColour (juce::ComboBox::textColourId, col::bodyLight);
    setColour (juce::ComboBox::arrowColourId, col::bodyLight);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff222120));
    setColour (juce::PopupMenu::textColourId, col::bodyLight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff7a1d16));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xf5080303));
    setColour (juce::TextEditor::textColourId, juce::Colour (0xffff6a55));
    setColour (juce::TextEditor::outlineColourId, juce::Colours::black);
}

void ConsoleLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = x + w * 0.5f;
    const float top = (float) y + 6, bot = (float) (y + h) - 6;
    // tick marks to the right of the slot, as on the LARC
    g.setColour (col::ink.withAlpha (0.85f));
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = top + 10 + (bot - top - 20) * (i / 10.0f);
        g.fillRect (cx + 14, ty - 0.75f, 20.0f, 1.5f);
    }
    // slot
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (cx - 4.0f, top, 8.0f, bot - top, 4.0f);
    if (! s.isEnabled()) return;
    // cap
    const float capW = 42.0f, capH = 18.0f;
    juce::Rectangle<float> cap (cx - capW * 0.5f, pos - capH * 0.5f, capW, capH);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (cap.translated (1.5f, 2.5f), 4.0f);
    juce::ColourGradient cg (juce::Colour (0xfff0ede8), cap.getX(), cap.getY(), juce::Colour (0xffb9b4ab), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRoundedRectangle (cap, 4.0f);
    g.setColour (col::ink);
    g.drawRoundedRectangle (cap, 4.0f, 1.4f);
    g.fillRect (cap.getX() + 5, pos - 0.75f, capW - 10, 1.5f);
}

void ConsoleLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    juce::Rectangle<float> r (0, 0, (float) w, (float) h);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    juce::Path p;
    const float ax = w - 12.0f, ay = h * 0.5f;
    p.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (p);
}

juce::Font ConsoleLookAndFeel::getComboBoxFont (juce::ComboBox&) { return helv (12.0f, false); }

void ConsoleLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (down ? col::bodyDark : (on ? juce::Colour (0xff7a1d16) : (over ? col::keyLight : col::body)));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

void ConsoleLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? col::bodyLight : col::ink);
    g.setFont (helv (11.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, 1);
}

void ConsoleLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const float d = 9.0f, y = b.getHeight() * 0.5f - d * 0.5f;
    if (b.getToggleState())
    {
        g.setColour (col::ledOn.withAlpha (0.3f));
        g.fillEllipse (-1, y - 3, d + 6, d + 6);
    }
    g.setColour (b.getToggleState() ? col::ledOn : col::ledOff);
    g.fillEllipse (2, y, d, d);
    g.setColour (col::bodyLight);
    g.setFont (helv (11.0f));
    g.drawText (b.getButtonText(), 16, 0, b.getWidth() - 16, b.getHeight(), juce::Justification::centredLeft);
}

// ================================================================ Widgets
LarcKey::LarcKey (const juce::String& l, Style s, const juce::String& sb)
    : juce::Button (l), legend (l), sub (sb), style (s)
{
    setWantsKeyboardFocus (false);
}

void LarcKey::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const float press = down ? 1.2f : 0.0f;
    r = r.translated (0, press);
    const float corner = style == SliderKey ? 7.0f : 5.0f;

    juce::Colour base = style == Dark ? col::keyDark : col::keyLight;
    if (over) base = base.brighter (0.06f);
    if (down) base = base.darker (0.12f);
    juce::ColourGradient cg (base.brighter (0.08f), r.getX(), r.getY(), base.darker (0.12f), r.getX(), r.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRoundedRectangle (r, corner);
    g.setColour (style == SliderKey ? col::ink : juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, corner, style == SliderKey ? 1.6f : 1.0f);

    // status LEDs (top-right corner); alt LED (amber) for vernier
    auto drawLed = [&g] (juce::Rectangle<float> l, juce::Colour on, bool lit)
    {
        if (lit) { g.setColour (on.withAlpha (0.35f)); g.fillEllipse (l.expanded (2.5f)); }
        g.setColour (lit ? on : on.withMultipliedBrightness (0.25f));
        g.fillEllipse (l);
    };
    if (style == SliderKey)
    {
        drawLed ({ r.getCentreX() - 9.0f, r.getY() + 6.0f, 6.0f, 6.0f }, col::ledOn, led);
        drawLed ({ r.getCentreX() + 3.0f, r.getY() + 6.0f, 6.0f, 6.0f }, col::ledAmber, alt);
        return;
    }
    if (led) drawLed ({ r.getRight() - 9.0f, r.getY() + 4.0f, 5.0f, 5.0f }, col::ledOn, true);

    g.setColour (style == Dark ? juce::Colours::white : col::ink);
    const bool digitKey = legend.length() == 1;
    g.setFont (helv (digitKey ? 21.0f : 12.5f));
    auto textArea = r;
    if (sub.isNotEmpty()) textArea = textArea.withTrimmedBottom (9);
    g.drawText (legend, textArea, juce::Justification::centred);
    if (sub.isNotEmpty())
    {
        g.setFont (helv (8.5f));
        g.drawText (sub, r.withTrimmedTop (r.getHeight() - 14), juce::Justification::centred);
    }
}

void HeadroomMeter::setLevels (float l, float r)
{
    if (std::abs (l - lv) > 0.01f || std::abs (r - rv) > 0.01f) { lv = l; rv = r; repaint(); }
}

void HeadroomMeter::paint (juce::Graphics& g)
{
    // Two rows of 8 LED bars with the LARC scale between them: -24 18 12 6 0 6 +12 ovld
    static const char* scale[] = { "-24", "18", "12", "6", "0", "6", "+12", "ovld" };
    auto b = getLocalBounds().toFloat();
    const float labelW = 20.0f;
    auto bars = b.withTrimmedRight (labelW);
    const float cellW = bars.getWidth() / 8.0f;
    const float rowH = b.getHeight() * 0.32f;
    auto row = [&] (float y, float level)
    {
        const int lit = juce::roundToInt (level * 8.0f);
        for (int i = 0; i < 8; ++i)
        {
            juce::Rectangle<float> seg (bars.getX() + i * cellW + cellW * 0.38f, y, cellW * 0.24f, rowH);
            const auto c = i == 7 ? col::ledOn.brighter (0.2f) : (i >= 6 ? col::ledAmber : col::ledOn);
            const bool on = i < lit;
            if (on) { g.setColour (c.withAlpha (0.25f)); g.fillRect (seg.expanded (2.0f, 1.5f)); }
            g.setColour (on ? c : c.withMultipliedBrightness (0.16f));
            g.fillRect (seg);
        }
    };
    row (b.getY(), lv);
    row (b.getBottom() - rowH, rv);
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (helv (9.0f));
    const float ly = b.getCentreY() - 6.0f;
    for (int i = 0; i < 8; ++i)
        g.drawText (scale[i], juce::Rectangle<float> (bars.getX() + i * cellW - 4, ly, cellW + 8, 12), juce::Justification::centred);
    g.drawText ("dB", juce::Rectangle<float> (bars.getRight(), ly, labelW, 12), juce::Justification::centred);
    g.drawText ("L", juce::Rectangle<float> (bars.getRight(), b.getY() - 2, labelW, 12), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (bars.getRight(), b.getBottom() - 10, labelW, 12), juce::Justification::centred);
}

// ================================================================ Layout constants
namespace L
{
const juce::Rectangle<int> chassis { 20, 16, 600, 1000 };
const juce::Rectangle<int> window  { 46, 96, 548, 178 };
const juce::Rectangle<int> mainTxt { 64, 120, 330, 76 };
const juce::Rectangle<int> meter   { 404, 120, 172, 96 };
const juce::Rectangle<int> panel   { 38, 300, 564, 700 };
const juce::Rectangle<int> progTray { 62, 382, 140, 58 };
const juce::Rectangle<int> numTray { 248, 318, 336, 122 };
const juce::Rectangle<int> fnTray  { 56, 458, 528, 60 };
const juce::Rectangle<int> sldWin  { 56, 532, 528, 78 };
constexpr int sliderTop = 626, sliderH = 286, keyY = 928, keyH = 52;
inline int sliderCentre (int i) { return 56 + 44 * (2 * i + 1); }
} // namespace L

// ================================================================ Editor
Larp300Editor::Larp300Editor (Larp300Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (console);
    console.addAndMakeVisible (mainDisplay);
    console.addAndMakeVisible (sliderDisplay);
    console.addAndMakeVisible (meters);
    mainDisplay.addMouseListener (this, false);

    for (int i = 0; i < kSliders; ++i)
    {
        auto& s = strips[(size_t) i];
        s.slider = std::make_unique<juce::Slider> (juce::Slider::LinearVertical, juce::Slider::NoTextBox);
        s.slider->setWantsKeyboardFocus (false);
        s.slider->setMouseDragSensitivity (300);
        s.slider->onDragStart = [this, i] { selected = i; touchUntil = juce::Time::getMillisecondCounterHiRes() + 2500; };
        s.slider->onValueChange = [this, i]
        {
            auto& st = strips[(size_t) i];
            if (! st.slider->isMouseButtonDown()) return;
            setBindingValue (st.b, (int) st.slider->getValue());
            touchUntil = juce::Time::getMillisecondCounterHiRes() + 2500;
            refreshDisplays();
        };
        s.key = std::make_unique<LarcKey> ("", LarcKey::SliderKey);
        s.key->onClick = [this, i] { sliderKey (i); };
        console.addAndMakeVisible (*s.slider);
        console.addAndMakeVisible (*s.key);
    }

    for (auto* k : { &kProg, &kReg, &kBank, &kSetup, &kSto, &kCtrl, &kMach, &kMute, &kEnter, &kPage })
        console.addAndMakeVisible (*k);
    kProg.onClick  = [this] { progKey (false); };
    kReg.onClick   = [this] { progKey (true); };
    kBank.onClick  = [this] { bankKey(); };
    kSetup.onClick = [this]
    {
        if (mode == Mode::Setup && pageOf[(int) Mode::Setup] == 0) { varView = ! varView; refreshDisplays(); return; }
        setMode (Mode::Setup, 0);
    };
    kSto.onClick   = [this] { flash ("STORE", "USE 300 PANEL TO STO"); };
    kCtrl.onClick  = [this] { if (mode == Mode::Control) setMode (prevMode); else { prevMode = mode; setMode (Mode::Control); } };
    kMach.onClick  = [this]
    {
        if (proc.config() == 0) { proc.uiMachine = 0; flash ("SINGLE SETUP", "MACHINE A ONLY"); return; }
        proc.uiMachine = 1 - proc.uiMachine;
        cueEffect = -1;
        bindPage (true);
        flash (proc.uiMachine == 0 ? "MACHINE A" : "MACHINE B", "SELECTED");
    };
    kMute.onClick  = [this]
    {
        const int prm = proc.uiMachine == 0 ? 48 : 49;
        proc.userSet (Utility, prm, proc.link.getValue (Utility, prm, 0) ? 0 : 1);
    };
    kEnter.onClick = [this] { enterKey(); };
    kPage.onClick  = [this] { pageKey(); };

    for (int d : { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0 })
    {
        auto k = std::make_unique<LarcKey> (juce::String (d), LarcKey::Dark);
        k->onClick = [this, d] { digit (d); };
        console.addAndMakeVisible (*k);
        numKeys.push_back (std::move (k));
    }

    // ---- MIDI setup strip (below the console)
    for (auto* c : { &midiIn, &midiOut, &sysCh }) console.addAndMakeVisible (*c);
    for (int ch = 1; ch <= 16; ++ch) sysCh.addItem ("SYS CH " + juce::String (ch), ch);
    sysCh.setSelectedId (proc.link.sysChannel.load() + 1, juce::dontSendNotification);
    sysCh.onChange = [this] { proc.link.sysChannel = sysCh.getSelectedId() - 1; proc.resync(); };
    auto portChanged = [this]
    {
        const int i = midiIn.getSelectedId() - 2, o = midiOut.getSelectedId() - 2;
        proc.applyPorts (juce::isPositiveAndBelow (i, inDevices.size()) ? inDevices[i].identifier : juce::String(),
                         juce::isPositiveAndBelow (o, outDevices.size()) ? outDevices[o].identifier : juce::String());
    };
    midiIn.onChange = portChanged;
    midiOut.onChange = portChanged;
    nrpnToggle.setToggleState (proc.link.useNrpn.load(), juce::dontSendNotification);
    nrpnToggle.onClick = [this] { proc.link.useNrpn = nrpnToggle.getToggleState(); };
    hostToggle.setToggleState (proc.link.routeViaHost.load(), juce::dontSendNotification);
    hostToggle.onClick = [this] { proc.link.routeViaHost = hostToggle.getToggleState(); };
    rescanBtn.onClick = [this] { refreshPorts(); };
    resyncBtn.onClick = [this] { proc.resync(); flash ("READING 300", "PLEASE WAIT"); };
    sendAllBtn.onClick = [this] { proc.sendAll(); flash ("SENDING SESSION", "TO 300..."); };
    logBtn.setClickingTogglesState (true);
    logBtn.onClick = [this] { if (logBtn.getToggleState()) showBrowser (false); logView.setVisible (logBtn.getToggleState()); lastLogSize = -1; };
    browseBtn.setClickingTogglesState (true);
    browseBtn.onClick = [this] { showBrowser (browseBtn.getToggleState()); };
    browser.onClose = [this] { showBrowser (false); };
    browser.onLoaded = [this] (const juce::String& a, const juce::String& b) { flash (a, b); };
    console.addChildComponent (browser);
    for (auto* c : std::initializer_list<juce::Component*> { &nrpnToggle, &hostToggle, &rescanBtn, &resyncBtn, &sendAllBtn, &logBtn, &browseBtn })
    {
        c->setWantsKeyboardFocus (false);
        console.addAndMakeVisible (*c);
    }
    logView.setMultiLine (true);
    logView.setReadOnly (true);
    logView.setScrollbarsShown (true);
    logView.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
    console.addChildComponent (logView);

    refreshPorts();
    layoutConsole();

    setResizable (true, true);
    setResizeLimits (kW * 4 / 10, kH * 4 / 10, kW * 2, kH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / kH);
    setSize (kW * 3 / 4, kH * 3 / 4);
    setWantsKeyboardFocus (true);

    setMode (Mode::Setup, 0);
    startTimerHz (30);
}

Larp300Editor::~Larp300Editor()
{
    mainDisplay.removeMouseListener (this);
    setLookAndFeel (nullptr);
}

void Larp300Editor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

void Larp300Editor::resized()
{
    console.setBounds (0, 0, kW, kH);
    console.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
}

void Larp300Editor::layoutConsole()
{
    mainDisplay.setBounds (L::mainTxt);
    meters.setBounds (L::meter);
    sliderDisplay.setBounds (L::sldWin.reduced (8, 8));

    kProg.setBounds (L::progTray.getX() + 6, L::progTray.getY() + 6, 62, 46);
    kReg.setBounds (L::progTray.getX() + 72, L::progTray.getY() + 6, 62, 46);
    for (int i = 0; i < (int) numKeys.size(); ++i)
        numKeys[(size_t) i]->setBounds (L::numTray.getX() + 6 + (i % 5) * 65, L::numTray.getY() + 6 + (i / 5) * 56, 61, 52);
    LarcKey* fn[] = { &kBank, &kSetup, &kSto, &kCtrl, &kMach, &kMute, &kEnter, &kPage };
    for (int i = 0; i < 8; ++i)
        fn[i]->setBounds (L::fnTray.getX() + 5 + i * 65, L::fnTray.getY() + 6, 63, 48);

    for (int i = 0; i < kSliders; ++i)
    {
        const int cx = L::sliderCentre (i);
        strips[(size_t) i].slider->setBounds (cx - 30, L::sliderTop, 60, L::sliderH);
        strips[(size_t) i].key->setBounds (cx - 32, L::keyY, 64, L::keyH);
    }

    int y = 1030;
    midiIn.setBounds (20, y, 236, 26);
    midiOut.setBounds (262, y, 236, 26);
    sysCh.setBounds (504, y, 116, 26);
    y = 1064;
    nrpnToggle.setBounds (20, y, 64, 26);
    hostToggle.setBounds (86, y, 168, 26);
    rescanBtn.setBounds (262, y, 66, 26);
    resyncBtn.setBounds (332, y, 66, 26);
    sendAllBtn.setBounds (402, y, 70, 26);
    logBtn.setBounds (476, y, 70, 26);
    browseBtn.setBounds (550, y, 70, 26);
    browser.setBounds (L::panel.reduced (4, 0).withTrimmedBottom (4));
    logView.setBounds (L::sldWin.getX(), L::sldWin.getY(), L::sldWin.getWidth(), L::keyY + L::keyH - L::sldWin.getY());
}

void Larp300Editor::paintConsole (juce::Graphics& g)
{
    g.fillAll (col::bg);
    auto ch = L::chassis.toFloat();

    // chassis body + drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (ch.translated (0, 7).expanded (3), 8.0f);
    juce::ColourGradient body (col::bodyLight, ch.getX(), ch.getY(), col::body.darker (0.05f), ch.getX(), ch.getBottom(), false);
    g.setGradientFill (body);
    g.fillRoundedRectangle (ch, 6.0f);
    g.setColour (col::ink);
    g.drawRoundedRectangle (ch, 6.0f, 2.0f);

    // display hood: slanted brow over the window
    juce::Path hood;
    hood.startNewSubPath (ch.getX() + 34, ch.getY() + 14);
    hood.lineTo (ch.getRight() - 34, ch.getY() + 14);
    hood.lineTo (ch.getRight() - 18, ch.getY() + 66);
    hood.lineTo (ch.getX() + 18, ch.getY() + 66);
    hood.closeSubPath();
    juce::ColourGradient hg (col::bodyLight.brighter (0.06f), 0, ch.getY() + 14, col::body.darker (0.08f), 0, ch.getY() + 66, false);
    g.setGradientFill (hg);
    g.fillPath (hood);
    g.setColour (col::ink.withAlpha (0.75f));
    g.strokePath (hood, juce::PathStrokeType (1.4f));
    g.drawLine (ch.getX() + 18, ch.getY() + 66, ch.getX() + 18, (float) L::window.getBottom() + 10, 1.4f);
    g.drawLine (ch.getRight() - 18, ch.getY() + 66, ch.getRight() - 18, (float) L::window.getBottom() + 10, 1.4f);
    g.drawLine (ch.getX() + 18, (float) L::window.getBottom() + 10, ch.getRight() - 18, (float) L::window.getBottom() + 10, 1.4f);

    // display window
    auto w = L::window.toFloat();
    g.setColour (col::glass);
    g.fillRoundedRectangle (w, 10.0f);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.07f), w.getX(), w.getY(), juce::Colours::transparentWhite, w.getX(), w.getY() + 60, false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (w.reduced (2), 9.0f);

    // status line inside the window (dim)
    auto snap = proc.link.snapshot();
    const double now = juce::Time::getMillisecondCounterHiRes();
    const bool online = snap.online && (now - snap.lastRx) < 20000.0;
    g.setFont (helv (9.5f));
    auto statusLed = [&g] (float x, float y, bool on, juce::Colour c, const juce::String& t)
    {
        g.setColour (on ? c : c.withMultipliedBrightness (0.25f));
        g.fillEllipse (x, y, 6, 6);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (t, (int) x + 10, (int) y - 3, 200, 12, juce::Justification::centredLeft);
    };
    const float sy = (float) L::window.getBottom() - 24;
    statusLed (68, sy, online, col::ledOn, online ? ("300 ONLINE  " + snap.softwareRev).trim() : juce::String ("300 OFFLINE"));
    statusLed (220, sy, proc.link.hasOutput(), col::ledOn, "MIDI OUT");
    statusLed (300, sy, snap.rxCount > 0 && (now - snap.lastRx) < 250, col::ledAmber, "MIDI IN");
    const int mach = proc.uiMachine;
    statusLed (380, sy, true, col::ledOn, proc.config() == 0 ? "SINGLE" : (mach == 0 ? "MACH A" : "MACH B"));

    // lower panel inset
    auto pn = L::panel.toFloat();
    g.setColour (col::ink.withAlpha (0.7f));
    g.drawRoundedRectangle (pn, 5.0f, 1.4f);

    // wordmark
    g.setColour (col::ink);
    g.setFont (juce::Font (juce::FontOptions ("Helvetica", 40.0f, juce::Font::bold)).withExtraKerningFactor (-0.04f));
    g.drawText ("larp", 62, 316, 160, 46, juce::Justification::centredLeft);
    g.fillRect (64, 360, 104, 3);
    g.setFont (helv (10.0f));
    g.drawText ("300 REMOTE", 64, 364, 140, 14, juce::Justification::centredLeft);

    // trays
    for (auto t : { L::progTray, L::numTray, L::fnTray })
    {
        g.setColour (col::tray);
        g.fillRoundedRectangle (t.toFloat(), 7.0f);
    }
    // slider display window
    g.setColour (col::glass);
    g.fillRoundedRectangle (L::sldWin.toFloat(), 6.0f);
}

// ================================================================ Pages & bindings
std::vector<Page> Larp300Editor::pages() const
{
    switch (mode)
    {
        case Mode::Setup:   return setupPages (proc.config());
        case Mode::Control: return controlPages();
        case Mode::Program:
        {
            std::vector<Page> v { programSelectPage() };
            if (auto* a = algorithm (proc.algorithmFor (proc.uiMachine)))
                v.insert (v.end(), a->pages.begin(), a->pages.end());
            v.push_back (effectPatchPage());
            return v;
        }
    }
    return {};
}

Larp300Editor::Binding Larp300Editor::resolve (int code, const char* label) const
{
    Binding b;
    b.code = code;
    b.label = label != nullptr ? juce::String (label) : juce::String();
    if (code == kNone) return b;
    const int mach = proc.uiMachine;
    const bool setupPatch = (mode == Mode::Setup);

    switch (code)
    {
        case kVSetupPre:   b.max = 99; return b;
        case kVSetupReg:   b.max = 49; return b;
        case kVProgPre:    b.max = proc.config() == 0 ? 49 : 49; return b; // 50 single or 50 split presets
        case kVProgReg:    b.max = 49; return b;
        case kVSoftSlider: b.domain = Run; b.param = 2; b.max = 127; return b;
        case kVPatchSel:   b.max = setupPatch ? 1 : 3; return b;
        default: break;
    }
    if (code >= kVPatchSrc && code < kVPatchSrc + 5)
    {
        const int f = code - kVPatchSrc;
        if (setupPatch) { b.domain = Setup; b.param = 20 + patchSel * 5 + f; }
        else            { b.domain = ModA + mach; b.param = patchSel * 5 + f; }
        b.max = proc.maxFor (b.domain, b.param);
        return b;
    }
    b.domain = mode == Mode::Setup ? Setup : (mode == Mode::Control ? Utility : EffectA + mach);
    b.param = code;
    b.max = proc.maxFor (b.domain, b.param);
    if (b.label.isEmpty())
    {
        const ParamDef* d = nullptr;
        if (b.domain == Setup) { auto it = setupParams().find (code); d = it != setupParams().end() ? &it->second : nullptr; }
        else if (b.domain == Utility) { auto it = utilParams().find (code); d = it != utilParams().end() ? &it->second : nullptr; }
        else if (auto* a = algorithm (proc.algorithmFor (mach))) d = a->find (code);
        if (d) b.label = d->shortName;
    }
    return b;
}

int Larp300Editor::bindingValue (const Binding& b) const
{
    const int curSetup = proc.link.getValue (Run, 0, 0);
    const int curEff = proc.link.getValue (Setup, 13 + proc.uiMachine, 0);
    const int effBase = proc.config() == 0 ? 0 : 50;
    switch (b.code)
    {
        case kVSetupPre: { const int s = cueSetup >= 0 ? cueSetup : curSetup; return s < 100 ? s : 0; }
        case kVSetupReg: { const int s = cueSetup >= 0 ? cueSetup : curSetup; return s >= 100 ? s - 100 : 0; }
        case kVProgPre:  { const int e = cueEffect >= 0 ? cueEffect : curEff; return e < 100 ? juce::jlimit (0, 49, e - effBase) : 0; }
        case kVProgReg:  { const int e = cueEffect >= 0 ? cueEffect : curEff; return e >= 100 ? e - 100 : 0; }
        case kVPatchSel: return patchSel;
        default: return b.param >= 0 ? proc.link.getValue (b.domain, b.param, 0) : 0;
    }
}

void Larp300Editor::setBindingValue (const Binding& b, int v)
{
    v = juce::jlimit (0, juce::jmax (0, b.max), v);
    switch (b.code)
    {
        case kVSetupPre: cueSetup = v; return;
        case kVSetupReg: cueSetup = 100 + v; return;
        case kVProgPre:  cueEffect = (proc.config() == 0 ? 0 : 50) + v; return;
        case kVProgReg:  cueEffect = 100 + v; return;
        case kVPatchSel: if (patchSel != v) { patchSel = v; bindPage (true); } return;
        default: if (b.param >= 0) proc.userSet (b.domain, b.param, v); return;
    }
}

juce::String Larp300Editor::bindingText (const Binding& b, bool compact) const
{
    if (! b.active()) return {};
    const int v = bindingValue (b);
    switch (b.code)
    {
        case kVSetupPre: case kVSetupReg:
        {
            auto s = setupLabel (b.code == kVSetupPre ? v : 100 + v);
            return compact ? s.upToFirstOccurrenceOf (" ", false, false) : s;
        }
        case kVProgPre: case kVProgReg:
        {
            auto s = effectLabel (b.code == kVProgPre ? (proc.config() == 0 ? 0 : 50) + v : 100 + v);
            return compact ? s.upToFirstOccurrenceOf (" ", false, false) : s;
        }
        case kVPatchSel: return "#" + juce::String (v + 1);
        default: break;
    }
    auto dev = proc.link.getString (b.domain, b.param);
    if (dev.isNotEmpty()) return dev;
    const ParamDef* d = nullptr;
    if (b.domain == Setup) { auto it = setupParams().find (b.param); d = it != setupParams().end() ? &it->second : nullptr; }
    else if (b.domain == Utility) { auto it = utilParams().find (b.param); d = it != utilParams().end() ? &it->second : nullptr; }
    else if (b.domain == ModA || b.domain == ModB) { auto it = modParams().find (b.param); d = it != modParams().end() ? &it->second : nullptr; }
    else if (b.domain == Run) return juce::String (v);
    else if (auto* a = algorithm (proc.algorithmFor (b.domain - EffectA))) d = a->find (b.param);
    if (d == nullptr) return juce::String (v);
    const int destMach = (b.domain == ModB) ? 1 : 0;
    auto s = formatValue (*d, v, proc.config(), algorithm (proc.algorithmFor (destMach)));
    if (compact && d->fmt == Fmt::Effect) s = s.upToFirstOccurrenceOf (" ", false, false);
    return s;
}

juce::String Larp300Editor::longLabel (const Binding& b) const
{
    switch (b.code)
    {
        case kVSetupPre: return "SETUP PRESET";
        case kVSetupReg: return "SETUP REGISTER";
        case kVProgPre:  return "PROGRAM PRESET";
        case kVProgReg:  return "PROGRAM REGISTER";
        case kVSoftSlider: return "SOFT SLIDER";
        case kVPatchSel: return "PATCH SELECT";
        default: break;
    }
    if (b.domain == Setup)
    {
        auto it = setupParams().find (b.param);
        return it == setupParams().end() ? b.label : setupLevelLongName (proc.config(), b.param, it->second.longName);
    }
    if (b.domain == Utility) { auto it = utilParams().find (b.param); return it == utilParams().end() ? b.label : it->second.longName; }
    if (b.domain == ModA || b.domain == ModB) { auto it = modParams().find (b.param); return it == modParams().end() ? b.label : it->second.longName; }
    if (auto* a = algorithm (proc.algorithmFor (b.domain - EffectA)))
        if (auto* d = a->find (b.param)) return d->longName;
    return b.label;
}

void Larp300Editor::setMode (Mode m, int page)
{
    mode = m;
    entry.clear();
    pageOf[(int) m] = page;
    cueSetup = -1;
    cueEffect = -1;
    patchSel = 0;
    bindPage (true);
}

void Larp300Editor::gotoPage (int p)
{
    const int n = (int) pages().size();
    if (n == 0) return;
    pageOf[(int) mode] = ((p % n) + n) % n;
    patchSel = 0;
    bindPage (true);
    auto pg = pages()[(size_t) pageOf[(int) mode]];
    flash (pg.name, "PAGE " + juce::String (pageOf[(int) mode] + 1) + " OF " + juce::String (n));
}

void Larp300Editor::bindPage (bool request)
{
    if (proc.config() == 0) proc.uiMachine = 0;
    const auto pg = pages();
    const int idx = pg.empty() ? 0 : juce::jlimit (0, (int) pg.size() - 1, pageOf[(int) mode]);
    pageOf[(int) mode] = idx;
    std::vector<int> toRequest;
    int reqDomain = -1;

    for (int i = 0; i < kSliders; ++i)
    {
        auto& s = strips[(size_t) i];
        s.vernier = false;
        s.b = pg.empty() ? Binding() : resolve (pg[(size_t) idx].slots[(size_t) i], pg[(size_t) idx].labels[(size_t) i]);
        s.slider->setEnabled (s.b.active());
        s.slider->setRange (0.0, (double) juce::jmax (1, s.b.max), 1.0);
        s.slider->setValue (s.b.active() ? bindingValue (s.b) : 0, juce::dontSendNotification);
        if (s.b.param >= 0 && s.b.param < 128 && s.b.domain >= 0)
        {
            proc.link.requestValue (s.b.domain, s.b.param);
            if (request) proc.link.requestValueString (s.b.domain, s.b.param, false);
            reqDomain = s.b.domain;
            toRequest.push_back (s.b.param);
        }
    }
    juce::ignoreUnused (reqDomain, toRequest);
    if (! strips[(size_t) selected].b.active())
        for (int i = 0; i < kSliders; ++i)
            if (strips[(size_t) i].b.active()) { selected = i; break; }

    lastConfig = proc.config();
    lastAlg[0] = proc.algorithmFor (0);
    lastAlg[1] = proc.algorithmFor (1);
    refreshDisplays();
}

// ================================================================ Keys
void Larp300Editor::sliderKey (int i)
{
    auto& s = strips[(size_t) i];
    if (! s.b.active()) return;
    if (selected == i && s.b.max > 127)
    {
        // second press: vernier (fine) mode — slider travel spans +/-64 steps around the value
        s.vernier = ! s.vernier;
        const int v = bindingValue (s.b);
        s.vernierLo = s.vernier ? juce::jmax (0, v - 64) : 0;
        s.vernierHi = s.vernier ? juce::jmin (s.b.max, v + 64) : s.b.max;
        s.slider->setRange (s.vernierLo, juce::jmax (s.vernierLo + 1, s.vernierHi), 1.0);
        s.slider->setValue (v, juce::dontSendNotification);
    }
    for (int k = 0; k < kSliders; ++k)
        if (k != i && strips[(size_t) k].vernier)
        {
            auto& o = strips[(size_t) k];
            o.vernier = false;
            o.slider->setRange (0, juce::jmax (1, o.b.max), 1.0);
        }
    selected = i;
    touchUntil = juce::Time::getMillisecondCounterHiRes() + 4000;
    refreshDisplays();
}

namespace
{
// Bank = group of effect presets sharing the hundreds digit (1xx Halls, 2xx Ambience ...)
int effectBankOf (int idx) { return idx < 100 ? effectPresets()[(size_t) idx].number / 100 : 10 + (idx - 100) / 10; }
} // namespace

void Larp300Editor::progKey (bool registers)
{
    const bool split = proc.config() != 0;
    const int lo = registers ? 100 : (split ? 50 : 0);
    const int hi = registers ? 149 : (split ? 99 : 49);
    if (mode != Mode::Program || pageOf[(int) Mode::Program] != 0)
    {
        setMode (Mode::Program, 0);
        const int cur = proc.link.getValue (Setup, 13 + proc.uiMachine, lo);
        cueEffect = (cur >= lo && cur <= hi) ? cur : lo;
    }
    else
    {
        // pressing again scrolls through the programs in the current bank
        int e = cueEffect >= 0 ? cueEffect : lo;
        if (e < lo || e > hi) e = lo;
        const int bank = effectBankOf (e);
        int next = e + 1;
        if (next > hi || effectBankOf (next) != bank)
            while (next - 1 >= lo && effectBankOf (next - 1) == bank) --next;
        cueEffect = next;
    }
    bindPage (false);
}

void Larp300Editor::bankKey()
{
    if (mode == Mode::Program)
    {
        const bool split = proc.config() != 0;
        int e = cueEffect >= 0 ? cueEffect : proc.link.getValue (Setup, 13 + proc.uiMachine, 0);
        const bool reg = e >= 100;
        const int lo = reg ? 100 : (split ? 50 : 0), hi = reg ? 149 : (split ? 99 : 49);
        if (e < lo || e > hi) e = lo;
        const int bank = effectBankOf (e);
        int n = e;
        while (n <= hi && effectBankOf (n) == bank) ++n;
        cueEffect = n > hi ? lo : n;
        pageOf[(int) Mode::Program] = 0;
        bindPage (false);
        return;
    }
    if (mode == Mode::Setup)
    {
        // Setup banks: 101-150 single, 201-225 dual mono, 301-325 cascade, then registers by 10
        static const int starts[] = { 0, 10, 20, 30, 40, 50, 60, 75, 85, 100, 110, 120, 130, 140 };
        int s = cueSetup >= 0 ? cueSetup : proc.link.getValue (Run, 0, 0);
        int next = 0;
        for (int st : starts) if (st > s) { next = st; break; }
        cueSetup = next;
        pageOf[(int) Mode::Setup] = 0;
        bindPage (false);
    }
}

void Larp300Editor::digit (int d)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (pagePending && now < pagePendingUntil)
    {
        pagePending = false;
        gotoPage ((d == 0 ? 10 : d) - 1);
        return;
    }
    if (mode == Mode::Program && pageOf[(int) Mode::Program] == 0)
    {
        // keypad loads program n of the current bank directly (LARC behaviour)
        const bool split = proc.config() != 0;
        int e = cueEffect >= 0 ? cueEffect : proc.link.getValue (Setup, 13 + proc.uiMachine, split ? 50 : 0);
        const bool reg = e >= 100;
        const int lo = reg ? 100 : (split ? 50 : 0), hi = reg ? 149 : (split ? 99 : 49);
        if (e < lo || e > hi) e = lo;
        int first = e;
        while (first - 1 >= lo && effectBankOf (first - 1) == effectBankOf (e)) --first;
        const int target = first + (d == 0 ? 9 : d - 1);
        if (target > hi || effectBankOf (target) != effectBankOf (e)) { flash ("NO PROGRAM", juce::String (d) + " IN THIS BANK"); return; }
        cueEffect = target;
        enterKey();
        return;
    }
    if (entry.length() < 5) entry << d;
    refreshDisplays();
}

void Larp300Editor::enterKey()
{
    if (entry.isNotEmpty())
    {
        const int n = entry.getIntValue();
        entry.clear();
        if (mode == Mode::Setup && pageOf[(int) Mode::Setup] == 0)
        {
            // 101-150 / 201-225 / 301-325 presets; 1-50 registers
            const int idx = n >= 101 ? setupNumberToIndex (n) : (n >= 1 && n <= 50 ? 99 + n : -1);
            if (idx < 0) { flash ("NO SUCH SETUP", juce::String (n)); return; }
            cueSetup = idx;
        }
        else
        {
            auto& s = strips[(size_t) selected];
            if (s.b.active()) setBindingValue (s.b, n);
            refreshDisplays();
            return;
        }
    }
    if (mode == Mode::Setup && cueSetup >= 0)
    {
        proc.userSet (Run, 0, cueSetup);
        flash ("LOADING", setupLabel (cueSetup));
        cueSetup = -1;
        return;
    }
    if (mode == Mode::Program && cueEffect >= 0)
    {
        proc.userSet (Setup, 13 + proc.uiMachine, cueEffect);
        flash ("LOADING", effectLabel (cueEffect));
        cueEffect = -1;
    }
}

void Larp300Editor::pageKey()
{
    // PAGE then a number jumps to that page; PAGE alone steps forward.
    pagePending = true;
    pagePendingUntil = juce::Time::getMillisecondCounterHiRes() + 1500;
    gotoPage (pageOf[(int) mode] + 1);
}

void Larp300Editor::flash (const juce::String& l1, const juce::String& l2)
{
    flash1 = l1; flash2 = l2;
    flashUntil = juce::Time::getMillisecondCounterHiRes() + 1800;
    refreshDisplays();
}

// ================================================================ Displays
void Larp300Editor::refreshDisplays()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const int cfg = proc.config();
    const int mach = proc.uiMachine;
    static const char* cfgTag[] = { "SG:", "DM:", "CC:" };
    auto stripPrefix = [] (juce::String s) { return s.fromFirstOccurrenceOf (" ", false, false).trim(); };

    juce::String l1, l2;
    auto& sel = strips[(size_t) selected];

    if (flashUntil > now) { l1 = flash1; l2 = flash2; }
    else if (entry.isNotEmpty()) { l1 = "ENTER NUMBER"; l2 = entry + "_"; }
    else if (touchUntil > now && sel.b.active() && ! sel.b.isVirtual())
    {
        l1 = longLabel (sel.b).toUpperCase();
        l2 = bindingText (sel.b, false);
        if (sel.vernier) l2 = l2.paddedRight (' ', 13) + "VERNIER";
    }
    else
    {
        const int curSetup = proc.link.getValue (Run, 0, -1);
        const int curEff = proc.link.getValue (Setup, 13 + mach, -1);
        const juce::String machTag = cfg == 0 ? "EA" : (mach == 0 ? "EA" : "EB");
        switch (mode)
        {
            case Mode::Setup:
            {
                const bool cued = cueSetup >= 0 && cueSetup != curSetup;
                const int show = cued ? cueSetup : curSetup;
                auto lbl = setupLabel (show);
                juce::String name = cued ? stripPrefix (lbl) : proc.link.snapshot().longStrings[DeviceLink::key (Run, 0)];
                if (name.isEmpty()) name = stripPrefix (lbl);
                l1 = name.toUpperCase();
                juce::String num = lbl.upToFirstOccurrenceOf (" ", false, false);
                if (cued && blinkPhase) num = juce::String::repeatedString (" ", num.length());
                l2 = juce::String (cfgTag[cfg]) + " SET " + num;
                if (pageOf[(int) Mode::Setup] > 0) l2 = l2.paddedRight (' ', 14) + "PAGE " + juce::String (pageOf[(int) Mode::Setup] + 1);
                break;
            }
            case Mode::Program:
            {
                const bool cued = cueEffect >= 0 && cueEffect != curEff;
                const int show = cued ? cueEffect : curEff;
                auto lbl = effectLabel (show);
                juce::String name = cued ? stripPrefix (lbl) : proc.link.snapshot().longStrings[DeviceLink::key (Setup, 13 + mach)];
                if (name.isEmpty()) name = stripPrefix (lbl);
                l1 = name.toUpperCase();
                juce::String num = lbl.upToFirstOccurrenceOf (" ", false, false);
                if (cued && blinkPhase) num = juce::String::repeatedString (" ", num.length());
                const auto* alg = algorithm (proc.algorithmFor (mach));
                l2 = machTag + ": PRG " + num;
                l2 = l2.paddedRight (' ', 14) + (pageOf[(int) Mode::Program] > 0
                        ? "PG " + juce::String (pageOf[(int) Mode::Program] + 1)
                        : (alg ? alg->shortName : juce::String ("?")));
                break;
            }
            case Mode::Control:
            {
                const auto pg = pages();
                l1 = "CONTROL  PAGE " + juce::String (pageOf[(int) Mode::Control] + 1);
                l2 = pg.empty() ? juce::String() : pg[(size_t) pageOf[(int) Mode::Control]].name;
                break;
            }
        }
    }
    mainDisplay.setLine (0, l1.substring (0, 20));
    mainDisplay.setLine (1, l2.substring (0, 20));

    // Slider display line: abbreviated names (row 1) and values (row 2, VAR on)
    juce::String names, values;
    int ulFrom = -1, ulLen = 0;
    auto centre = [] (juce::String t)
    {
        t = t.substring (0, 6);
        const int pad = (6 - t.length()) / 2;
        return (juce::String::repeatedString (" ", pad) + t).paddedRight (' ', 6);
    };
    for (int i = 0; i < kSliders; ++i)
    {
        auto& s = strips[(size_t) i];
        const auto n = s.b.active() ? centre (s.b.label) : juce::String ("      ");
        if (i == selected && s.b.active())
        {
            const int lead = n.length() - n.trimStart().length();
            ulFrom = i * 6 + lead;
            ulLen = s.b.label.substring (0, 6).length();
        }
        names << n;
        values << (s.b.active() && varView ? centre (bindingText (s.b, true)) : juce::String ("      "));
        s.key->setLed (i == selected && s.b.active());
        s.key->setAltLed (s.vernier);
    }
    sliderDisplay.setLine (0, names, ulFrom, ulLen);
    sliderDisplay.setLine (1, values);

    // key LEDs
    kSetup.setLed (mode == Mode::Setup);
    kProg.setLed (mode == Mode::Program && (cueEffect < 0 || cueEffect < 100));
    kReg.setLed (mode == Mode::Program && cueEffect >= 100);
    kCtrl.setLed (mode == Mode::Control);
    kMach.setLed (mach == 1);
    kMute.setLed (proc.link.getValue (Utility, mach == 0 ? 48 : 49, 0) != 0);
    kPage.setLed (pagePending && now < pagePendingUntil);
    kEnter.setLed ((mode == Mode::Setup && cueSetup >= 0) || (mode == Mode::Program && cueEffect >= 0));
}

void Larp300Editor::timerCallback()
{
    if (++blinkCounter >= 12) { blinkCounter = 0; blinkPhase = ! blinkPhase; }

    if (proc.config() != lastConfig || proc.algorithmFor (0) != lastAlg[0] || proc.algorithmFor (1) != lastAlg[1])
        bindPage (true);

    const auto v = proc.link.version();
    if (v != lastVersion)
    {
        lastVersion = v;
        for (auto& s : strips)
            if (s.b.active() && ! s.slider->isMouseButtonDown())
                s.slider->setValue (bindingValue (s.b), juce::dontSendNotification);

        const auto snap = proc.link.snapshot();
        const int mx = snap.meterMax;
        const float denom = (float) (mx <= 8 ? 8 : (mx <= 127 ? 127 : 16383));
        meters.setLevels (juce::jlimit (0.0f, 1.0f, snap.meterL / denom), juce::jlimit (0.0f, 1.0f, snap.meterR / denom));

        if (logView.isVisible() && snap.log.size() != lastLogSize)
        {
            lastLogSize = snap.log.size();
            logView.setText (snap.log.joinIntoString ("\n"), false);
            logView.moveCaretToEnd();
        }
    }
    if (browser.isVisible() && blinkCounter % 4 == 0) browser.refresh();
    if (pagePending && juce::Time::getMillisecondCounterHiRes() > pagePendingUntil) pagePending = false;
    refreshDisplays();
    if (blinkCounter % 6 == 0) console.repaint (L::window.withTop (L::window.getBottom() - 30));
}

void Larp300Editor::showBrowser (bool show, bool setups)
{
    browseBtn.setToggleState (show, juce::dontSendNotification);
    if (show)
    {
        if (logBtn.getToggleState()) { logBtn.setToggleState (false, juce::dontSendNotification); logView.setVisible (false); }
        browser.showSetups (setups);
        browser.setVisible (true);
        browser.toFront (true);
    }
    else
    {
        browser.setVisible (false);
        grabKeyboardFocus();
    }
}

bool Larp300Editor::keyPressed (const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (c == 'b' || c == 'B') { showBrowser (! browser.isVisible(), mode != Mode::Program); return true; }
    if (c >= '0' && c <= '9') { digit (c - '0'); return true; }
    if (k == juce::KeyPress::returnKey) { enterKey(); return true; }
    if (k == juce::KeyPress::backspaceKey || k == juce::KeyPress::escapeKey) { entry.clear(); cueSetup = cueEffect = -1; refreshDisplays(); return true; }
    if (k == juce::KeyPress::pageDownKey || c == 'p' || c == 'P') { pageKey(); return true; }
    if (k == juce::KeyPress::pageUpKey) { gotoPage (pageOf[(int) mode] - 1); return true; }
    const int step = k.getModifiers().isShiftDown() ? 10 : 1;
    auto nudge = [this] (int d)
    {
        auto& s = strips[(size_t) selected];
        if (! s.b.active()) return;
        setBindingValue (s.b, bindingValue (s.b) + d);
        touchUntil = juce::Time::getMillisecondCounterHiRes() + 2500;
        bindPage (false);
    };
    if (k.getKeyCode() == juce::KeyPress::upKey)   { nudge (step); return true; }
    if (k.getKeyCode() == juce::KeyPress::downKey) { nudge (-step); return true; }
    if (k.getKeyCode() == juce::KeyPress::leftKey)  { for (int i = selected - 1; i >= 0; --i) if (strips[(size_t) i].b.active()) { selected = i; break; } touchUntil = juce::Time::getMillisecondCounterHiRes() + 2500; refreshDisplays(); return true; }
    if (k.getKeyCode() == juce::KeyPress::rightKey) { for (int i = selected + 1; i < kSliders; ++i) if (strips[(size_t) i].b.active()) { selected = i; break; } touchUntil = juce::Time::getMillisecondCounterHiRes() + 2500; refreshDisplays(); return true; }
    if (k == juce::KeyPress::tabKey) { kMach.triggerClick(); return true; }
    return false;
}

// ================================================================ Ports & menus
void Larp300Editor::refreshPorts()
{
    inDevices = juce::MidiInput::getAvailableDevices();
    outDevices = juce::MidiOutput::getAvailableDevices();
    midiIn.clear (juce::dontSendNotification);
    midiOut.clear (juce::dontSendNotification);
    midiIn.addItem ("MIDI IN: none", 1);
    midiOut.addItem ("MIDI OUT: none", 1);
    int inSel = 1, outSel = 1;
    for (int i = 0; i < inDevices.size(); ++i)
    {
        midiIn.addItem ("IN: " + inDevices[i].name, i + 2);
        if (inDevices[i].identifier == proc.link.inputId()) inSel = i + 2;
    }
    for (int i = 0; i < outDevices.size(); ++i)
    {
        midiOut.addItem ("OUT: " + outDevices[i].name, i + 2);
        if (outDevices[i].identifier == proc.link.outputId()) outSel = i + 2;
    }
    midiIn.setSelectedId (inSel, juce::dontSendNotification);
    midiOut.setSelectedId (outSel, juce::dontSendNotification);
}

void Larp300Editor::showAlgorithmMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Algorithm for Machine " + juce::String (proc.uiMachine == 0 ? "A" : "B"));
    m.addItem (1000, "Auto-detect from 300");
    for (auto& [id, a] : algorithms())
        m.addItem (id + 1, a.name, true, proc.algorithmFor (proc.uiMachine) == id);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&mainDisplay), [this] (int r)
    {
        if (r == 0) return;
        proc.setAlgorithmOverride (proc.uiMachine, r == 1000 ? -1 : r - 1);
        bindPage (true);
    });
}

void Larp300Editor::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &mainDisplay) showAlgorithmMenu();
}
