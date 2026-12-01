// Renders the LARP 300 editor offscreen to a PNG (for visual checks without a host).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? juce::String (argv[1]) : juce::String ("larp300.png"));
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;
    auto proc = std::make_unique<Larp300Processor>();
    // Fake a little device state so the displays show something meaningful.
    proc->link.setLocalValue (m300::Run, 0, 0, true);
    proc->link.setLocalValue (m300::Setup, 12, 0, true);
    proc->link.setLocalValue (m300::Setup, 13, 0, true);
    proc->link.setAlgorithm (0, 0);
    const int vals[] = { 37, 0, 40, 9, 4, 50, 6, 65, 0, 1, 157, 120 };
    for (int i = 0; i < 12; ++i) proc->link.setLocalValue (m300::EffectA, i, vals[i], true);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    ed->setSize (Larp300Editor::kW, Larp300Editor::kH);
    // optional 3rd arg: "setups" / "effects" / "library" renders with the preset browser open
    if (argc > 3)
        if (auto* le = dynamic_cast<Larp300Editor*> (ed.get()))
        {
            const juce::String which (argv[3]);
            if (which == "library") le->browseLibrary (argc > 4 ? juce::String (argv[4]).getIntValue() : 0);
            else
            {
                le->showBrowser (true, which != "effects");
                if (argc > 4) le->browseTo (which != "effects", juce::String (argv[4]).getIntValue());
            }
        }
    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    ed.reset();
    return 0;
}
