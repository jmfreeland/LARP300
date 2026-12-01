#include "PresetBrowser.h"
#include "PresetText.h"

using namespace m300;

namespace
{
const juce::Colour glass   { 0xff0a0908 };
const juce::Colour red     { 0xffff6a55 };
const juce::Colour redDim  { 0xff7a2a22 };
const juce::Colour redHi   { 0xffff3324 };
const juce::Colour hilite  { 0xff3a110d };
const juce::Colour text    { 0xffdcd8d0 };
const juce::Colour muted   { 0xff8a857d };

juce::Font helv (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions ("Helvetica", h, bold ? juce::Font::bold : juce::Font::plain));
}

juce::String num3 (int n) { return "P" + juce::String (n).paddedLeft ('0', 3); }

const Preset& setupAt (int i)  { return setupPresets()[(size_t) i]; }
const Preset& effectAt (int i) { return effectPresets()[(size_t) i]; }

juce::String algName (int alg)
{
    if (auto* a = algorithm (alg)) return a->name;
    return "Algorithm " + juce::String (alg);
}

juce::String configName (int cfg)
{
    static const char* n[] { "Single", "Dual Mono", "Cascade" };
    return juce::isPositiveAndBelow (cfg, 3) ? n[cfg] : "?";
}

juce::String effectLine (int idx)
{
    if (! juce::isPositiveAndBelow (idx, (int) effectPresets().size())) return {};
    return num3 (effectAt (idx).number) + "  " + effectAt (idx).name;
}

// Group heading for a row: setups by type (singles also by algorithm), effects by bank.
juce::String setupGroup (int i)
{
    const auto& s = setupAt (i);
    if (s.alg == 1) return "2xx  DUAL MONO SETUPS";
    if (s.alg == 2) return "3xx  CASCADE SETUPS";
    return "1xx  SINGLE SETUPS - " + algName (effectAt (s.effA).alg).toUpperCase();
}

juce::String effectGroup (int i)
{
    const auto& e = effectAt (i);
    const int bank = e.number / 100;
    const juce::String where = i < 50 ? "SINGLE" : "SPLIT";
    const juce::String bankTxt = bank == 0 ? juce::String ("0xx") : juce::String (bank) + "xx";
    const juce::String alg = bank == 0 ? juce::String ("PONS / SMALL STEREO ADJUST") : algName (e.alg).toUpperCase();
    return bankTxt + "  " + alg + "  (" + where + ")";
}
} // namespace

PresetBrowser::PresetBrowser (Larp300Processor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    for (auto* b : { &setupsBtn, &effectsBtn, &closeBtn, &loadBtn, &linkA, &linkB }) addAndMakeVisible (*b);
    setupsBtn.setClickingTogglesState (false);
    setupsBtn.onClick = [this] { showSetups (true); };
    effectsBtn.onClick = [this] { showSetups (false); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    loadBtn.onClick = [this] { load(); };
    auto jump = [this] (bool a)
    {
        const int i = selectedIndex();
        if (i < 0) return;
        select (false, a ? setupAt (i).effA : setupAt (i).effB);
    };
    linkA.onClick = [jump] { jump (true); };
    linkB.onClick = [jump] { jump (false); };

    search.setTextToShowWhenEmpty ("search names and descriptions", muted);
    search.setFont (helv (14.0f, false));
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) { if (onClose) onClose(); } else search.clear(); };
    search.onReturnKey = [this] { list.grabKeyboardFocus(); };
    addAndMakeVisible (search);

    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setRowHeight (24);
    list.setMultipleSelectionEnabled (false);
    addAndMakeVisible (list);

    showSetups (true);
}

void PresetBrowser::showSetups (bool setups)
{
    setupsTab = setups;
    setupsBtn.setToggleState (setups, juce::dontSendNotification);
    effectsBtn.setToggleState (! setups, juce::dontSendNotification);
    rebuild();
    // start on whatever is running
    select (setups, running());
}

void PresetBrowser::select (bool setups, int index)
{
    if (setups != setupsTab) { setupsTab = setups; setupsBtn.setToggleState (setups, juce::dontSendNotification);
                               effectsBtn.setToggleState (! setups, juce::dontSendNotification); search.clear(); rebuild(); }
    for (int r = 0; r < (int) rows.size(); ++r)
        if (! rows[(size_t) r].header && rows[(size_t) r].index == index)
        {
            list.selectRow (r);
            list.scrollToEnsureRowIsOnscreen (juce::jmax (0, r - 1));
            return;
        }
    selectedRowsChanged (list.getSelectedRow());
}

void PresetBrowser::rebuild()
{
    const auto q = search.getText().trim().toLowerCase();
    const int keep = selectedIndex();
    rows.clear();
    const int n = setupsTab ? (int) setupPresets().size() : (int) effectPresets().size();
    juce::String lastGroup;
    for (int i = 0; i < n; ++i)
    {
        const auto& pr = setupsTab ? setupAt (i) : effectAt (i);
        const char* desc = setupsTab ? setupDescription (pr.number) : effectDescription (pr.number);
        if (q.isNotEmpty())
        {
            const auto hay = (num3 (pr.number) + " " + pr.name + " " + desc + " "
                              + (setupsTab ? configName (pr.alg) : algName (pr.alg))).toLowerCase();
            if (! hay.contains (q)) continue;
        }
        const auto group = setupsTab ? setupGroup (i) : effectGroup (i);
        if (group != lastGroup) { rows.push_back ({ true, group, -1 }); lastGroup = group; }
        rows.push_back ({ false, num3 (pr.number) + "   " + pr.name, i });
    }
    list.updateContent();
    list.deselectAllRows();
    if (keep >= 0) for (int r = 0; r < (int) rows.size(); ++r)
        if (! rows[(size_t) r].header && rows[(size_t) r].index == keep) { list.selectRow (r); break; }
    selectedRowsChanged (list.getSelectedRow());
    repaint();
}

void PresetBrowser::refresh()
{
    const int cfg = proc.config();
    if (cfg != lastConfig) { lastConfig = cfg; selectedRowsChanged (list.getSelectedRow()); }
    list.repaint();
    repaint (detailArea());
}

bool PresetBrowser::loadable (int idx) const
{
    // Effect Select 0-49 = single effects, 50-99 = split effects (registers aside)
    return proc.config() == 0 ? idx < 50 : idx >= 50;
}

int PresetBrowser::running() const
{
    if (setupsTab) return proc.link.getValue (Run, 0, -1);
    const int mach = proc.config() == 0 ? 0 : proc.uiMachine;
    return proc.link.getValue (Setup, 13 + mach, -1);
}

int PresetBrowser::selectedIndex() const
{
    const int r = list.getSelectedRow();
    return juce::isPositiveAndBelow (r, (int) rows.size()) && ! rows[(size_t) r].header ? rows[(size_t) r].index : -1;
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size())) return;
    const auto& r = rows[(size_t) row];
    if (r.header)
    {
        g.setColour (redDim);
        g.fillRect (0, h - 2, w, 1);
        g.setColour (red);
        g.setFont (helv (11.5f));
        g.drawText (r.text, 6, 0, w - 12, h - 3, juce::Justification::bottomLeft);
        return;
    }
    if (selected) { g.setColour (hilite); g.fillRect (0, 0, w, h); }
    const bool isRunning = r.index == running();
    const bool ok = setupsTab || loadable (r.index);
    if (isRunning)
    {
        g.setColour (redHi);
        g.fillEllipse (8.0f, h * 0.5f - 3.5f, 7.0f, 7.0f);
    }
    g.setColour (ok ? (selected ? juce::Colours::white : text) : muted.withAlpha (0.6f));
    g.setFont (helv (14.5f, isRunning));
    g.drawText (r.text, 24, 0, w - 30, h, juce::Justification::centredLeft);
}

void PresetBrowser::selectedRowsChanged (int)
{
    const int i = selectedIndex();
    const bool showLinks = setupsTab && i >= 0;
    linkA.setVisible (showLinks);
    linkB.setVisible (showLinks && setupAt (i).effB >= 0);
    if (showLinks)
    {
        const auto& s = setupAt (i);
        linkA.setButtonText ((s.effB >= 0 ? "A:  " : "") + effectLine (s.effA) + "  >");
        if (s.effB >= 0) linkB.setButtonText ("B:  " + effectLine (s.effB) + "  >");
    }
    if (i < 0) loadBtn.setButtonText ("LOAD");
    else if (setupsTab) loadBtn.setButtonText ("LOAD SETUP");
    else loadBtn.setButtonText (proc.config() == 0 ? "LOAD INTO A"
                                                    : (proc.uiMachine == 0 ? "LOAD INTO A" : "LOAD INTO B"));
    loadBtn.setEnabled (i >= 0 && (setupsTab || loadable (i)));
    loadBtn.setAlpha (loadBtn.isEnabled() ? 1.0f : 0.35f);
    resized();
    repaint();
}

void PresetBrowser::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { load(); }
void PresetBrowser::returnKeyPressed (int) { load(); }

void PresetBrowser::load()
{
    const int i = selectedIndex();
    if (i < 0) return;
    if (setupsTab)
    {
        proc.userSet (Run, 0, i);
        if (onLoaded) onLoaded ("LOADING", setupLabel (i));
    }
    else
    {
        if (! loadable (i)) return;
        const int mach = proc.config() == 0 ? 0 : proc.uiMachine;
        proc.userSet (Setup, 13 + mach, i);
        if (onLoaded) onLoaded ("LOADING", effectLabel (i));
    }
    list.repaint();
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k == juce::KeyPress::tabKey) { showSetups (! setupsTab); return true; }
    const auto c = k.getTextCharacter();
    if (c >= ' ' && ! k.getModifiers().isCommandDown() && c != 'b' && c != 'B')
    {
        // typing anywhere goes to the search box
        search.grabKeyboardFocus();
        search.insertTextAtCaret (juce::String::charToString (c));
        return true;
    }
    return false;
}

void PresetBrowser::visibilityChanged()
{
    if (isVisible()) { select (setupsTab, running()); list.grabKeyboardFocus(); }
}

juce::Rectangle<int> PresetBrowser::detailArea() const
{
    return getLocalBounds().reduced (12).withTop (list.getBottom() + 10).withTrimmedBottom (46);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (30);
    setupsBtn.setBounds (top.removeFromLeft (92));
    top.removeFromLeft (6);
    effectsBtn.setBounds (top.removeFromLeft (92));
    top.removeFromLeft (10);
    closeBtn.setBounds (top.removeFromRight (76));
    top.removeFromRight (10);
    search.setBounds (top);
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (36);
    loadBtn.setBounds (bottom.removeFromRight (150));
    r.removeFromBottom (10);
    list.setBounds (r.removeFromTop (juce::roundToInt (r.getHeight() * 0.56f)));

    // setup -> effect links sit under the title in the detail pane
    auto d = getLocalBounds().reduced (12).withTop (list.getBottom() + 10).withTrimmedBottom (46).reduced (10, 0);
    const int linkY = d.getY() + 56;
    linkA.setBounds (d.getX(), linkY, d.getWidth(), 22);
    linkB.setBounds (d.getX(), linkY + 24, d.getWidth(), 22);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (glass);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (b.reduced (1.0f), 8.0f, 2.0f);
    g.setColour (redDim);
    g.drawRect (list.getBounds().expanded (2), 1);

    auto d = detailArea();
    g.setColour (redDim);
    g.drawRect (d, 1);
    d = d.reduced (10, 8);

    const int i = selectedIndex();
    if (i < 0)
    {
        g.setColour (muted);
        g.setFont (helv (14.0f, false));
        g.drawText (rows.empty() ? "No presets match." : "Select a preset.", d, juce::Justification::centred);
        return;
    }
    const auto& pr = setupsTab ? setupAt (i) : effectAt (i);

    // title + number
    g.setColour (red);
    g.setFont (helv (22.0f));
    g.drawText (pr.name.toUpperCase(), d.getX(), d.getY(), d.getWidth() - 80, 26, juce::Justification::centredLeft);
    g.drawText (num3 (pr.number), d.getRight() - 80, d.getY(), 80, 26, juce::Justification::centredRight);

    // type line
    juce::String type;
    juce::String note;
    if (setupsTab) type = configName (pr.alg) + " setup";
    else
    {
        type = algName (pr.alg) + " effect";
        if (! loadable (i))
            note = i < 50 ? "Single-setup effect: load a Single setup to use it."
                          : "Split effect: load a Dual Mono or Cascade setup to use it.";
    }
    if (pr.name.startsWith ("*")) type << "   * Soft knob patch";
    if (i == running()) type << "   - RUNNING";
    g.setColour (text);
    g.setFont (helv (13.0f, false));
    g.drawText (type, d.getX(), d.getY() + 28, d.getWidth(), 18, juce::Justification::centredLeft);

    int y = d.getY() + 54;
    if (setupsTab) y += pr.effB >= 0 ? 52 : 28;    // link buttons
    if (note.isNotEmpty())
    {
        g.setColour (redHi);
        g.setFont (helv (12.5f));
        g.drawText (note, d.getX(), y, d.getWidth(), 18, juce::Justification::centredLeft);
        y += 22;
    }

    // description (manual text)
    const juce::String desc (setupsTab ? setupDescription (pr.number) : effectDescription (pr.number));
    const juce::Rectangle<float> area ((float) d.getX(), (float) y, (float) d.getWidth(), (float) (d.getBottom() - y));
    juce::TextLayout tl;
    for (float size = 14.5f; size >= 10.5f; size -= 0.5f)   // shrink long descriptions to fit
    {
        juce::AttributedString as;
        as.append (desc.isNotEmpty() ? desc : juce::String ("No description in the manual."), helv (size, false),
                   desc.isNotEmpty() ? text : muted);
        as.setWordWrap (juce::AttributedString::byWord);
        as.setLineSpacing (2.0f);
        tl.createLayout (as, area.getWidth());
        if (tl.getHeight() <= area.getHeight()) break;
    }
    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    tl.draw (g, area);
    g.restoreState();
}
