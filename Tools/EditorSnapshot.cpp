// Renders the plugin window to a PNG without opening an audio device.
// Usage: EditorSnapshot <out.png> [preset index]
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    VoiceChangerProcessor processor;
    if (argc > 2)
        applyPreset (processor.state, getPresets()[(size_t) juce::String (argv[2]).getIntValue()]);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "editor.png"));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    editor.reset();
    return 0;
}
