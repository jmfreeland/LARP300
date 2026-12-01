// Browser for the 300's factory setups and effects (with the manual's descriptions) and the local
// library of saved presets, with favorites. Shown as an overlay on the console (BROWSE button / B key).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PresetBrowser : public juce::Component,
                      private juce::ListBoxModel
{
public:
    enum class Tab { Setups, Effects, Library };

    explicit PresetBrowser (Larp300Processor&);
    ~PresetBrowser() override;

    std::function<void()> onClose;
    std::function<void (const juce::String&, const juce::String&)> onLoaded; // flash text for the display

    void open (bool setups);               // setups / effects tab, unless the library was open last
    void showTab (Tab);
    void showSetups (bool setups) { showTab (setups ? Tab::Setups : Tab::Effects); }
    void select (bool setups, int index) { select (setups ? Tab::Setups : Tab::Effects, index); }
    void select (Tab, int index);          // switch tab and select an item index
    void refresh();                        // config / running preset / library changed

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;

    // A star that toggles (favorites); also drawn in list rows.
    struct StarButton : juce::Button
    {
        StarButton() : juce::Button ("star") {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

private:
    struct Row { bool header = false; juce::String text; int index = -1; };

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int row) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;

    void rebuild();
    void load();
    void updateButtons();
    bool loadable (int effectIndex) const;
    int  running() const;
    int  selectedIndex() const;
    juce::String favKey (int index) const;  // favorite key for an item on the current tab
    const m300::UserPreset* saved (int index) const;
    juce::Rectangle<int> detailArea() const;
    void paintSavedDetail (juce::Graphics&, juce::Rectangle<int>, const m300::UserPreset&);

    // library actions
    void saveCurrent();
    void renameSelected();
    void deleteSelected();
    void askText (const juce::String& title, const juce::String& message, const juce::String& name,
                  const juce::String& notes, bool withNotes, std::function<void (juce::String, juce::String)> ok);

    Larp300Processor& proc;
    Tab tab = Tab::Setups;
    bool libraryLast = false;
    bool favOnly = false;
    std::vector<Row> rows;
    int lastConfig = -2;
    juce::uint32 lastLibraryVersion = 0;

    juce::TextButton setupsBtn { "SETUPS" }, effectsBtn { "EFFECTS" }, libraryBtn { "SAVED" },
                     closeBtn { "CLOSE" }, loadBtn { "LOAD" },
                     saveBtn { "SAVE CURRENT" }, renameBtn { "RENAME" }, deleteBtn { "DELETE" }, revealBtn { "SHOW FILE" };
    StarButton favFilter, favToggle;
    juce::TextButton linkA, linkB;           // a setup's effects; click to jump
    juce::TextEditor search;
    juce::ListBox list { "presets", this };
    std::unique_ptr<juce::AlertWindow> dialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBrowser)
};
