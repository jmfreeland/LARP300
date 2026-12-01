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
const juce::Colour gold    { 0xffffb347 };

constexpr int kStarW = 28;   // star column at the right of each row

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
    static const char* n[] { "Single", "Dual Mono", "Cascade", "Cascade B>A" };
    return juce::isPositiveAndBelow (cfg, 4) ? n[cfg] : "?";
}

juce::String effectLine (int idx)
{
    if (! juce::isPositiveAndBelow (idx, (int) effectPresets().size())) return {};
    return num3 (effectAt (idx).number) + "  " + effectAt (idx).name;
}

// Setup / effect select indices beyond the presets are the 300's registers.
juce::String setupText (int idx)
{
    if (juce::isPositiveAndBelow (idx, (int) setupPresets().size())) return num3 (setupAt (idx).number) + "  " + setupAt (idx).name;
    return idx >= 0 ? setupLabel (idx) : juce::String ("?");
}
juce::String effectText (int idx)
{
    if (juce::isPositiveAndBelow (idx, (int) effectPresets().size())) return effectLine (idx);
    return idx >= 0 ? effectLabel (idx) : juce::String ("?");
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

juce::String savedGroup (const UserPreset& p) { return "SAVED " + configName (p.config).toUpperCase() + " PRESETS"; }

juce::Path star (juce::Rectangle<float> r)
{
    juce::Path p;
    const auto c = r.getCentre();
    const float ro = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f, ri = ro * 0.45f;
    for (int i = 0; i < 10; ++i)
    {
        const float a = juce::MathConstants<float>::pi * (float) i / 5.0f;
        const float rad = (i % 2) == 0 ? ro : ri;
        const juce::Point<float> pt (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    p.closeSubPath();
    return p;
}

void drawStar (juce::Graphics& g, juce::Rectangle<float> r, bool on, float alpha = 1.0f)
{
    auto s = star (r);
    if (on) { g.setColour (gold.withAlpha (alpha)); g.fillPath (s); }
    else    { g.setColour (muted.withAlpha (alpha)); g.strokePath (s, juce::PathStrokeType (1.2f)); }
}
} // namespace

void PresetBrowser::StarButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto b = getLocalBounds().toFloat();
    if (over) { g.setColour (hilite); g.fillRoundedRectangle (b, 4.0f); }
    drawStar (g, b.reduced (b.getHeight() * 0.18f), getToggleState(), isEnabled() ? 1.0f : 0.35f);
}

PresetBrowser::PresetBrowser (Larp300Processor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    for (auto* b : { &setupsBtn, &effectsBtn, &libraryBtn, &closeBtn, &loadBtn, &saveBtn, &renameBtn, &deleteBtn,
                     &revealBtn, &linkA, &linkB })
        addAndMakeVisible (*b);
    addAndMakeVisible (favFilter);
    addAndMakeVisible (favToggle);
    setupsBtn.onClick  = [this] { showTab (Tab::Setups); };
    effectsBtn.onClick = [this] { showTab (Tab::Effects); };
    libraryBtn.onClick = [this] { showTab (Tab::Library); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    loadBtn.onClick = [this] { load(); };
    saveBtn.onClick = [this] { saveCurrent(); };
    renameBtn.onClick = [this] { renameSelected(); };
    deleteBtn.onClick = [this] { deleteSelected(); };
    revealBtn.onClick = [this]
    {
        if (auto* s = saved (selectedIndex())) s->file.revealToUser();
        else proc.library.directory().revealToUser();
    };
    favFilter.setTooltip ("Show favorites only");
    favFilter.onClick = [this] { favOnly = ! favOnly; favFilter.setToggleState (favOnly, juce::dontSendNotification); rebuild(); };
    favToggle.setTooltip ("Favorite");
    favToggle.onClick = [this]
    {
        const auto k = favKey (selectedIndex());
        if (k.isNotEmpty()) proc.library.toggleFavorite (k);
        lastLibraryVersion = proc.library.version();
        favOnly ? rebuild() : updateButtons();
        list.repaint();
    };
    auto jump = [this] (bool a)
    {
        const int i = selectedIndex();
        if (i < 0 || tab != Tab::Setups) return;
        select (Tab::Effects, a ? setupAt (i).effA : setupAt (i).effB);
    };
    linkA.onClick = [jump] { jump (true); };
    linkB.onClick = [jump] { jump (false); };

    search.setTextToShowWhenEmpty ("search", muted);
    search.setFont (helv (14.0f, false));
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) { if (onClose) onClose(); } else search.clear(); };
    search.onReturnKey = [this] { list.grabKeyboardFocus(); };
    addAndMakeVisible (search);

    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setRowHeight (24);
    list.setMultipleSelectionEnabled (false);
    addAndMakeVisible (list);

    lastLibraryVersion = proc.library.version();
    showTab (Tab::Setups);
}

PresetBrowser::~PresetBrowser() = default;

void PresetBrowser::open (bool setups)
{
    if (libraryLast) { proc.library.scan(); showTab (Tab::Library); }
    else showSetups (setups);
}

void PresetBrowser::showTab (Tab t)
{
    tab = t;
    libraryLast = t == Tab::Library;
    setupsBtn.setToggleState (t == Tab::Setups, juce::dontSendNotification);
    effectsBtn.setToggleState (t == Tab::Effects, juce::dontSendNotification);
    libraryBtn.setToggleState (t == Tab::Library, juce::dontSendNotification);
    search.setTextToShowWhenEmpty (t == Tab::Library ? "search saved" : "search", muted);
    rebuild();
    // start on whatever is running
    if (t != Tab::Library) select (t, running());
    else if (list.getSelectedRow() < 0) for (int r = 0; r < (int) rows.size(); ++r)
        if (! rows[(size_t) r].header) { list.selectRow (r); break; }
}

void PresetBrowser::select (Tab t, int index)
{
    if (t != tab)
    {
        tab = t;
        libraryLast = t == Tab::Library;
        setupsBtn.setToggleState (t == Tab::Setups, juce::dontSendNotification);
        effectsBtn.setToggleState (t == Tab::Effects, juce::dontSendNotification);
        libraryBtn.setToggleState (t == Tab::Library, juce::dontSendNotification);
        search.clear();
        rebuild();
    }
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int r = 0; r < (int) rows.size(); ++r)
            if (! rows[(size_t) r].header && rows[(size_t) r].index == index)
            {
                list.selectRow (r);
                list.scrollToEnsureRowIsOnscreen (juce::jmax (0, r - 1));
                return;
            }
        // filtered out (search / favorites): clear the filters and look again
        if (pass == 0 && index >= 0 && (favOnly || search.getText().isNotEmpty()))
        {
            favOnly = false;
            favFilter.setToggleState (false, juce::dontSendNotification);
            search.clear();
            rebuild();
        }
        else break;
    }
    selectedRowsChanged (list.getSelectedRow());
}

const UserPreset* PresetBrowser::saved (int index) const
{
    const auto& v = proc.library.presets();
    return tab == Tab::Library && juce::isPositiveAndBelow (index, (int) v.size()) ? &v[(size_t) index] : nullptr;
}

juce::String PresetBrowser::favKey (int i) const
{
    if (i < 0) return {};
    switch (tab)
    {
        case Tab::Setups:  return i < (int) setupPresets().size() ? PresetLibrary::setupKey (setupAt (i).number) : juce::String();
        case Tab::Effects: return i < (int) effectPresets().size() ? PresetLibrary::effectKey (effectAt (i).number) : juce::String();
        case Tab::Library: if (auto* s = saved (i)) return PresetLibrary::userKey (*s); return {};
    }
    return {};
}

void PresetBrowser::rebuild()
{
    const auto q = search.getText().trim().toLowerCase();
    const int keep = selectedIndex();
    rows.clear();
    juce::String lastGroup;
    auto add = [&] (int i, const juce::String& group, const juce::String& label, const juce::String& hay)
    {
        if (favOnly && ! proc.library.isFavorite (favKey (i))) return;
        if (q.isNotEmpty() && ! hay.toLowerCase().contains (q)) return;
        if (group != lastGroup) { rows.push_back ({ true, group, -1 }); lastGroup = group; }
        rows.push_back ({ false, label, i });
    };

    if (tab == Tab::Library)
    {
        // group by config, names alphabetical within each
        const auto& v = proc.library.presets();
        for (int cfg = 0; cfg < 4; ++cfg)
            for (int i = 0; i < (int) v.size(); ++i)
            {
                const auto& p = v[(size_t) i];
                if (p.config != cfg) continue;
                add (i, savedGroup (p), p.name,
                     p.name + " " + p.notes + " " + setupText (p.baseSetup) + " " + effectText (p.effA) + " " + effectText (p.effB)
                         + " " + algName (p.algA) + " " + (p.algB >= 0 ? algName (p.algB) : juce::String()));
            }
    }
    else
    {
        const bool setups = tab == Tab::Setups;
        const int n = setups ? (int) setupPresets().size() : (int) effectPresets().size();
        for (int i = 0; i < n; ++i)
        {
            const auto& pr = setups ? setupAt (i) : effectAt (i);
            const char* desc = setups ? setupDescription (pr.number) : effectDescription (pr.number);
            add (i, setups ? setupGroup (i) : effectGroup (i), num3 (pr.number) + "   " + pr.name,
                 num3 (pr.number) + " " + pr.name + " " + desc + " " + (setups ? configName (pr.alg) : algName (pr.alg)));
        }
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
    if (proc.library.version() != lastLibraryVersion)
    {
        lastLibraryVersion = proc.library.version();
        rebuild();
    }
    else if (cfg != lastConfig) { lastConfig = cfg; selectedRowsChanged (list.getSelectedRow()); }
    updateButtons();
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
    if (tab == Tab::Library) return -1;
    if (tab == Tab::Setups) return proc.link.getValue (Run, 0, -1);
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
    const bool ok = tab != Tab::Effects || loadable (r.index);
    if (isRunning)
    {
        g.setColour (redHi);
        g.fillEllipse (8.0f, h * 0.5f - 3.5f, 7.0f, 7.0f);
    }
    int right = w - kStarW;
    if (auto* s = saved (r.index))
    {
        // saved preset: what it was built on, at the right
        g.setColour (muted);
        g.setFont (helv (12.0f, false));
        const auto base = setupText (s->baseSetup);
        g.drawText ("on " + base, right - 230, 0, 226, h, juce::Justification::centredRight);
        right -= 236;
    }
    g.setColour (ok ? (selected ? juce::Colours::white : text) : muted.withAlpha (0.6f));
    g.setFont (helv (14.5f, isRunning));
    g.drawText (r.text, 24, 0, right - 24, h, juce::Justification::centredLeft);

    const bool fav = proc.library.isFavorite (favKey (r.index));
    if (fav || selected)
        drawStar (g, { (float) (w - kStarW + 7), h * 0.5f - 7.0f, 14.0f, 14.0f }, fav, fav ? 1.0f : 0.6f);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    // click on the star column toggles the favorite
    if (! juce::isPositiveAndBelow (row, (int) rows.size()) || rows[(size_t) row].header) return;
    if (e.x < list.getVisibleRowWidth() - kStarW) return;
    proc.library.toggleFavorite (favKey (rows[(size_t) row].index));
    lastLibraryVersion = proc.library.version();
    if (favOnly) rebuild(); else { updateButtons(); list.repaint(); }
}

void PresetBrowser::selectedRowsChanged (int)
{
    const int i = selectedIndex();
    const bool showLinks = tab == Tab::Setups && i >= 0;
    linkA.setVisible (showLinks);
    linkB.setVisible (showLinks && setupAt (i).effB >= 0);
    if (showLinks)
    {
        const auto& s = setupAt (i);
        linkA.setButtonText ((s.effB >= 0 ? "A:  " : "") + effectLine (s.effA) + "  >");
        if (s.effB >= 0) linkB.setButtonText ("B:  " + effectLine (s.effB) + "  >");
    }
    updateButtons();
    resized();
    repaint();
}

void PresetBrowser::updateButtons()
{
    const int i = selectedIndex();
    const bool lib = tab == Tab::Library;
    if (i < 0) loadBtn.setButtonText ("LOAD");
    else if (tab == Tab::Setups) loadBtn.setButtonText ("LOAD SETUP");
    else if (lib) loadBtn.setButtonText ("RECALL");
    else loadBtn.setButtonText (proc.config() == 0 ? "LOAD INTO A" : (proc.uiMachine == 0 ? "LOAD INTO A" : "LOAD INTO B"));
    loadBtn.setEnabled (i >= 0 && (tab != Tab::Effects || loadable (i)));

    const bool busy = proc.capturing();
    saveBtn.setButtonText (busy ? "READING 300..." : "SAVE CURRENT");
    saveBtn.setEnabled (! busy && proc.link.hasOutput());
    renameBtn.setVisible (lib);
    deleteBtn.setVisible (lib);
    revealBtn.setVisible (lib);
    renameBtn.setEnabled (lib && i >= 0);
    deleteBtn.setEnabled (lib && i >= 0);
    revealBtn.setButtonText (i >= 0 ? "SHOW FILE" : "FOLDER");
    favToggle.setVisible (i >= 0);
    favToggle.setToggleState (proc.library.isFavorite (favKey (i)), juce::dontSendNotification);
    for (auto* b : { &loadBtn, &saveBtn, &renameBtn, &deleteBtn })
        b->setAlpha (b->isEnabled() ? 1.0f : 0.35f);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    if (e.x >= list.getVisibleRowWidth() - kStarW) return;   // a fast double click on the star
    juce::ignoreUnused (row);
    load();
}
void PresetBrowser::returnKeyPressed (int) { load(); }

void PresetBrowser::load()
{
    const int i = selectedIndex();
    if (i < 0) return;
    switch (tab)
    {
        case Tab::Setups:
            proc.userSet (Run, 0, i);
            if (onLoaded) onLoaded ("LOADING", setupLabel (i));
            break;
        case Tab::Effects:
        {
            if (! loadable (i)) return;
            const int mach = proc.config() == 0 ? 0 : proc.uiMachine;
            proc.userSet (Setup, 13 + mach, i);
            if (onLoaded) onLoaded ("LOADING", effectLabel (i));
            break;
        }
        case Tab::Library:
            if (auto* s = saved (i))
            {
                proc.recall (*s);
                if (onLoaded) onLoaded ("RECALL", s->name.toUpperCase());
            }
            break;
    }
    list.repaint();
}

// ---------------------------------------------------------------- Library actions
void PresetBrowser::askText (const juce::String& title, const juce::String& message, const juce::String& name,
                             const juce::String& notes, bool withNotes, std::function<void (juce::String, juce::String)> ok)
{
    dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", name, "Name");
    if (withNotes) dialog->addTextEditor ("notes", notes, "Notes (optional)");
    dialog->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> sp (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([sp, ok, withNotes] (int r)
    {
        if (sp == nullptr || sp->dialog == nullptr) return;
        const auto n = sp->dialog->getTextEditorContents ("name").trim();
        const auto t = withNotes ? sp->dialog->getTextEditorContents ("notes").trim() : juce::String();
        juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->dialog.reset(); });
        if (r == 1 && n.isNotEmpty()) ok (n, t);
    }), false);
}

void PresetBrowser::saveCurrent()
{
    if (proc.capturing()) return;
    if (! proc.link.snapshot().online)
    {
        if (onLoaded) onLoaded ("NOT CONNECTED", "SAVE NEEDS THE 300 ONLINE");
        return;
    }
    // suggest the running setup's name
    const int run = proc.link.getValue (Run, 0, -1);
    juce::String def = juce::isPositiveAndBelow (run, (int) setupPresets().size()) ? setupAt (run).name.trimCharactersAtStart ("*") : juce::String ("My Preset");
    def << " edit";

    juce::Component::SafePointer<PresetBrowser> sp (this);
    askText ("Save current", "Reads every setup, patch and effect parameter from the 300\n"
                             "and saves them on this computer.",
             def, {}, true, [sp] (juce::String name, juce::String notes)
    {
        if (sp == nullptr) return;
        sp->proc.capture ([sp, name, notes] (bool ok, UserPreset p)
        {
            if (sp == nullptr) return;
            if (! ok)
            {
                if (sp->onLoaded) sp->onLoaded ("SAVE FAILED", "300 DID NOT ANSWER");
                sp->updateButtons();
                return;
            }
            p.name = name;
            p.notes = notes;
            const auto f = sp->proc.library.save (p);
            if (f == juce::File())
            {
                if (sp->onLoaded) sp->onLoaded ("SAVE FAILED", "COULD NOT WRITE FILE");
                return;
            }
            sp->lastLibraryVersion = sp->proc.library.version();
            sp->search.clear();
            sp->select (Tab::Library, sp->proc.library.indexOf (f));
            if (sp->onLoaded) sp->onLoaded ("SAVED", name.toUpperCase());
        });
        sp->updateButtons();
    });
}

void PresetBrowser::renameSelected()
{
    auto* s = saved (selectedIndex());
    if (s == nullptr) return;
    const auto file = s->file;
    juce::Component::SafePointer<PresetBrowser> sp (this);
    askText ("Rename", {}, s->name, {}, false, [sp, file] (juce::String name, juce::String)
    {
        if (sp == nullptr) return;
        const int i = sp->proc.library.indexOf (file);
        if (i < 0) return;
        sp->proc.library.rename (sp->proc.library.presets()[(size_t) i], name);
        sp->lastLibraryVersion = sp->proc.library.version();
        sp->rebuild();
        sp->select (Tab::Library, sp->proc.library.indexOf (file));
    });
}

void PresetBrowser::deleteSelected()
{
    auto* s = saved (selectedIndex());
    if (s == nullptr) return;
    const auto file = s->file;
    dialog = std::make_unique<juce::AlertWindow> ("Delete '" + s->name + "'?", "The file moves to the Trash.",
                                                  juce::MessageBoxIconType::NoIcon, this);
    dialog->addButton ("Delete", 1);
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> sp (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([sp, file] (int r)
    {
        if (sp == nullptr) return;
        juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->dialog.reset(); });
        if (r != 1) return;
        const int i = sp->proc.library.indexOf (file);
        if (i >= 0) sp->proc.library.remove (sp->proc.library.presets()[(size_t) i]);
        sp->lastLibraryVersion = sp->proc.library.version();
        sp->rebuild();
    }), false);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k == juce::KeyPress::tabKey)
    {
        const Tab next = tab == Tab::Setups ? Tab::Effects : tab == Tab::Effects ? Tab::Library : Tab::Setups;
        if (next == Tab::Library) proc.library.scan();
        showTab (next);
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'D' || k.getKeyCode() == 'd'))
    {
        favToggle.triggerClick();          // Cmd+D: favorite, like a browser bookmark
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'S' || k.getKeyCode() == 's'))
    {
        saveCurrent();
        return true;
    }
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
    if (isVisible())
    {
        if (tab != Tab::Library) select (tab, running());
        list.grabKeyboardFocus();
    }
}

juce::Rectangle<int> PresetBrowser::detailArea() const
{
    return getLocalBounds().reduced (12).withTop (list.getBottom() + 10).withTrimmedBottom (46);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (30);
    for (auto* b : { &setupsBtn, &effectsBtn, &libraryBtn })
    {
        b->setBounds (top.removeFromLeft (80));
        top.removeFromLeft (5);
    }
    favFilter.setBounds (top.removeFromLeft (30));
    top.removeFromLeft (8);
    closeBtn.setBounds (top.removeFromRight (70));
    top.removeFromRight (8);
    search.setBounds (top);
    r.removeFromTop (8);
    auto bottom = r.removeFromBottom (36);
    loadBtn.setBounds (bottom.removeFromRight (140));
    saveBtn.setBounds (bottom.removeFromLeft (126));
    bottom.removeFromLeft (8);
    for (auto* b : { &renameBtn, &deleteBtn, &revealBtn })
    {
        b->setBounds (bottom.removeFromLeft (b == &revealBtn ? 100 : 82));
        bottom.removeFromLeft (6);
    }
    r.removeFromBottom (10);
    list.setBounds (r.removeFromTop (juce::roundToInt (r.getHeight() * 0.56f)));

    // setup -> effect links sit under the title in the detail pane
    auto d = detailArea().reduced (10, 0);
    favToggle.setBounds (d.getRight() - 80 - 34, d.getY() + 8, 28, 26);
    const int linkY = d.getY() + 56;
    linkA.setBounds (d.getX(), linkY, d.getWidth(), 22);
    linkB.setBounds (d.getX(), linkY + 24, d.getWidth(), 22);
}

void PresetBrowser::paintSavedDetail (juce::Graphics& g, juce::Rectangle<int> d, const UserPreset& p)
{
    g.setColour (red);
    g.setFont (helv (22.0f));
    g.drawText (p.name.toUpperCase(), d.getX(), d.getY(), d.getWidth() - 120, 26, juce::Justification::centredLeft);
    g.setFont (helv (13.0f));
    g.drawText ("SAVED", d.getRight() - 80, d.getY(), 80, 26, juce::Justification::centredRight);

    g.setColour (text);
    g.setFont (helv (13.0f, false));
    juce::String type = configName (p.config) + " setup";
    if (p.created != juce::Time()) type << "   saved " << p.created.formatted ("%d %b %Y, %H:%M");
    g.drawText (type, d.getX(), d.getY() + 28, d.getWidth(), 18, juce::Justification::centredLeft);

    int y = d.getY() + 54;
    auto line = [&] (const juce::String& label, const juce::String& value)
    {
        g.setColour (muted);
        g.setFont (helv (12.5f));
        g.drawText (label, d.getX(), y, 74, 18, juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (helv (13.5f, false));
        g.drawText (value, d.getX() + 76, y, d.getWidth() - 76, 18, juce::Justification::centredLeft);
        y += 20;
    };
    line ("BASED ON", setupText (p.baseSetup));
    line (p.config == 0 ? "EFFECT" : "EFFECT A", effectText (p.effA) + "   (" + algName (p.algA) + ")");
    if (p.config > 0) line ("EFFECT B", effectText (p.effB) + "   (" + algName (p.algB) + ")");
    line ("VALUES", juce::String (p.count (Setup)) + " setup, " + juce::String (p.count (EffectA) + p.count (EffectB))
                        + " effect, " + juce::String (p.count (ModA) + p.count (ModB)) + " mod");
    y += 6;

    const juce::Rectangle<int> area (d.getX(), y, d.getWidth(), d.getBottom() - y);
    g.setColour (p.notes.isNotEmpty() ? text : muted);
    g.setFont (helv (14.0f, false));
    g.drawFittedText (p.notes.isNotEmpty() ? p.notes : juce::String ("No notes. RECALL loads the base setup, then sends every saved value."),
                      area, juce::Justification::topLeft, juce::jmax (1, area.getHeight() / 18), 1.0f);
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
        juce::String msg = "Select a preset.";
        if (rows.empty())
        {
            if (favOnly) msg = "No favorites here yet. Click the star next to a preset to add it.";
            else if (search.getText().isNotEmpty()) msg = "No presets match.";
            else if (tab == Tab::Library) msg = "Nothing saved yet. SAVE CURRENT stores the 300's running state on this computer.";
        }
        g.drawFittedText (msg, d, juce::Justification::centred, 3);
        return;
    }
    if (auto* s = saved (i)) { paintSavedDetail (g, d, *s); return; }

    const bool setups = tab == Tab::Setups;
    const auto& pr = setups ? setupAt (i) : effectAt (i);

    // title + number
    g.setColour (red);
    g.setFont (helv (22.0f));
    g.drawText (pr.name.toUpperCase(), d.getX(), d.getY(), d.getWidth() - 120, 26, juce::Justification::centredLeft);
    g.drawText (num3 (pr.number), d.getRight() - 80, d.getY(), 80, 26, juce::Justification::centredRight);

    // type line
    juce::String type;
    juce::String note;
    if (setups) type = configName (pr.alg) + " setup";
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
    if (setups) y += pr.effB >= 0 ? 52 : 28;    // link buttons
    if (note.isNotEmpty())
    {
        g.setColour (redHi);
        g.setFont (helv (12.5f));
        g.drawText (note, d.getX(), y, d.getWidth(), 18, juce::Justification::centredLeft);
        y += 22;
    }

    // description (manual text)
    const juce::String desc (setups ? setupDescription (pr.number) : effectDescription (pr.number));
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
