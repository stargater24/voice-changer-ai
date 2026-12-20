// Renders the plugin window to a PNG without opening an audio device.
// Usage: EditorSnapshot <out.png> [preset index] [withDeviceBar]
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

    std::unique_ptr<VoiceChangerEditor> editor (static_cast<VoiceChangerEditor*> (processor.createEditor()));

    // Preview the standalone device bar with this Mac's devices (no device is opened).
    juce::AudioDeviceManager devices;
    juce::Value muted (false);
    if (argc > 3)
        editor->showDeviceBar (devices, muted, [] {}, false);
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "editor.png"));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    editor.reset();
    return 0;
}
