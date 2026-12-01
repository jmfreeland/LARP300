// Browser for the 300's factory setups and effects, with the manual's descriptions.
// Shown as an overlay on the console (BROWSE button / B key).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PresetBrowser : public juce::Component,
                      private juce::ListBoxModel
{
public:
    explicit PresetBrowser (Larp300Processor&);

    std::function<void()> onClose;
    std::function<void (const juce::String&, const juce::String&)> onLoaded; // flash text for the display

    void showSetups (bool setups);
    void select (bool setups, int index);  // switch tab and select a preset index
    void refresh();                        // config / running preset changed

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;

private:
    struct Row { bool header = false; juce::String text; int index = -1; };

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int row) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;

    void rebuild();
    void load();
    bool loadable (int effectIndex) const;
    int  running() const;
    int  selectedIndex() const;
    juce::Rectangle<int> detailArea() const;

    Larp300Processor& proc;
    bool setupsTab = true;
    std::vector<Row> rows;
    int lastConfig = -2;

    juce::TextButton setupsBtn { "SETUPS" }, effectsBtn { "EFFECTS" }, closeBtn { "CLOSE" }, loadBtn { "LOAD" };
    juce::TextButton linkA, linkB;           // a setup's effects; click to jump
    juce::TextEditor search;
    juce::ListBox list { "presets", this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBrowser)
};
