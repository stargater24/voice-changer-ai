#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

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

    std::vector<Section> sections;
    std::vector<std::unique_ptr<Knob>> knobs; // same order as the ids in sections

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceChangerEditor)
};
