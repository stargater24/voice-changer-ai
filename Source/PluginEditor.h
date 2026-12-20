#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "DeviceBar.h"

#include <memory>
#include <vector>

/** Knobs grouped into sections, plus a preset menu. */
class VoiceChangerEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VoiceChangerEditor (VoiceChangerProcessor&);
    ~VoiceChangerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Adds the mic / output pickers above the knobs. The standalone app
        calls this automatically; plugins never show it. */
    void showDeviceBar (juce::AudioDeviceManager&, juce::Value& muteInput, std::function<void()> onSettingsChanged,
                        bool manageDevices = true);

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Section
    {
        juce::String title;
        std::vector<const char*> ids;
        juce::Rectangle<int> bounds;
    };

    VoiceChangerProcessor& voiceProcessor;
    juce::LookAndFeel_V4 lookAndFeel;

    juce::Label    titleLabel, presetLabel;
    juce::ComboBox presetBox;

    std::unique_ptr<DeviceBar> deviceBar;
    int baseWidth = 0, baseHeight = 0;

    std::vector<Section> sections;
    std::vector<std::unique_ptr<Knob>> knobs; // same order as the ids in sections

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceChangerEditor)
};
