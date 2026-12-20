#include "PluginEditor.h"
#include "Presets.h"

// The standalone app's audio-device holder (header-only; used only when running standalone).
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
    const juce::Colour background   { 0xff15171c };
    const juce::Colour panel        { 0xff1f232b };
    const juce::Colour accent       { 0xff4fc3f7 };
    const juce::Colour textColour   { 0xffe6e8ee };
    const juce::Colour dimText      { 0xff9aa3b2 };

    constexpr int knobWidth  = 92;
    constexpr int knobHeight = 118;
    constexpr int sectionPad = 12;
    constexpr int titleH     = 24;
    constexpr int headerH    = 56;
}

VoiceChangerEditor::VoiceChangerEditor (VoiceChangerProcessor& p)
    : AudioProcessorEditor (&p), voiceProcessor (p)
{
    using namespace ParamIDs;

    lookAndFeel.setColour (juce::Slider::rotarySliderFillColourId,    accent);
    lookAndFeel.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a404c));
    lookAndFeel.setColour (juce::Slider::thumbColourId,               textColour);
    lookAndFeel.setColour (juce::Slider::textBoxTextColourId,         textColour);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId,      juce::Colours::transparentBlack);
    lookAndFeel.setColour (juce::Label::textColourId,                 textColour);
    lookAndFeel.setColour (juce::ComboBox::backgroundColourId,        panel);
    lookAndFeel.setColour (juce::ComboBox::outlineColourId,           juce::Colour (0xff3a404c));
    lookAndFeel.setColour (juce::ComboBox::textColourId,              textColour);
    lookAndFeel.setColour (juce::PopupMenu::backgroundColourId,       panel);
    lookAndFeel.setColour (juce::PopupMenu::textColourId,             textColour);
    setLookAndFeel (&lookAndFeel);

    sections = {
        { "Clean-up", { inputGain, gateThreshold, lowCut },          {} },
        { "Tone",     { warmth, presence, air },                     {} },
        { "Dynamics", { compThreshold, compRatio, makeup },          {} },
        { "Voice",    { pitch, formant },                            {} },
        { "Space",    { reverbMix, reverbSize },                     {} },
        { "Output",   { outputGain },                                {} },
    };

    for (auto& section : sections)
    {
        for (auto* id : section.ids)
        {
            auto knob = std::make_unique<Knob>();
            auto* param = voiceProcessor.state.getParameter (id);

            knob->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, knobWidth - 8, 20);
            knob->slider.setPopupDisplayEnabled (false, false, nullptr);
            knob->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                voiceProcessor.state, id, knob->slider);
            knob->slider.setTextValueSuffix (" " + param->getLabel());
            knob->slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));

            knob->label.setText (param->getName (32), juce::dontSendNotification);
            knob->label.setJustificationType (juce::Justification::centred);
            knob->label.setColour (juce::Label::textColourId, dimText);

            addAndMakeVisible (knob->slider);
            addAndMakeVisible (knob->label);
            knobs.push_back (std::move (knob));
        }
    }

    titleLabel.setText ("Voice Mode", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);

    const auto& presets = getPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    presetBox.setTextWhenNothingSelected ("Choose a preset...");
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedItemIndex();
        if (index >= 0)
            applyPreset (voiceProcessor.state, getPresets()[(size_t) index]);
    };
    addAndMakeVisible (presetBox);

    // Two rows: Clean-up / Tone / Dynamics on top, Voice / Space / Output below.
    const int topKnobs = 9;
    const int width = topKnobs * knobWidth + 10 * sectionPad;
    const int height = headerH + 2 * (titleH + knobHeight + 2 * sectionPad) + 3 * sectionPad;
    baseWidth = width;
    baseHeight = height;
    setSize (width, height);

    if (voiceProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            showDeviceBar (holder->deviceManager, holder->getMuteInputValue(),
                           [holder] { holder->saveAudioDeviceState(); });
}

void VoiceChangerEditor::showDeviceBar (juce::AudioDeviceManager& manager, juce::Value& muteInput,
                                        std::function<void()> onSettingsChanged, bool manageDevices)
{
    deviceBar = std::make_unique<DeviceBar> (manager, voiceProcessor.inputBridge, voiceProcessor.useInputBridge,
                                             muteInput, voiceProcessor.getLatencySamples(),
                                             std::move (onSettingsChanged), manageDevices);
    addAndMakeVisible (*deviceBar);
    setSize (baseWidth, baseHeight + DeviceBar::preferredHeight + sectionPad);
}

VoiceChangerEditor::~VoiceChangerEditor()
{
    setLookAndFeel (nullptr);
}

void VoiceChangerEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    for (const auto& section : sections)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (section.bounds.toFloat(), 10.0f);

        g.setColour (accent);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (section.title.toUpperCase(),
                    section.bounds.withHeight (titleH + sectionPad).reduced (sectionPad, 0).withTrimmedTop (sectionPad / 2),
                    juce::Justification::centredLeft);
    }
}

void VoiceChangerEditor::resized()
{
    auto area = getLocalBounds().reduced (sectionPad);

    auto header = area.removeFromTop (headerH - sectionPad);
    titleLabel.setBounds (header.removeFromLeft (300));
    presetBox.setBounds (header.removeFromRight (260).withSizeKeepingCentre (260, 30));
    presetLabel.setBounds (header.removeFromRight (70));

    if (deviceBar != nullptr)
    {
        deviceBar->setBounds (area.removeFromTop (DeviceBar::preferredHeight));
        area.removeFromTop (sectionPad);
    }

    const int rowH = titleH + knobHeight + 2 * sectionPad;
    auto topRow = area.removeFromTop (rowH);
    area.removeFromTop (sectionPad);
    auto bottomRow = area.removeFromTop (rowH);

    auto layoutRow = [] (juce::Rectangle<int> row, std::vector<Section*> rowSections)
    {
        for (auto* s : rowSections)
        {
            const int w = (int) s->ids.size() * knobWidth + 2 * sectionPad;
            s->bounds = row.removeFromLeft (w);
            row.removeFromLeft (sectionPad);
        }
    };

    layoutRow (topRow,    { &sections[0], &sections[1], &sections[2] });
    layoutRow (bottomRow, { &sections[3], &sections[4], &sections[5] });

    size_t knobIndex = 0;
    for (const auto& section : sections)
    {
        auto inner = section.bounds.reduced (sectionPad);
        inner.removeFromTop (titleH);

        for (size_t i = 0; i < section.ids.size(); ++i)
        {
            auto cell = inner.removeFromLeft (knobWidth);
            auto& knob = *knobs[knobIndex++];
            knob.label.setBounds (cell.removeFromTop (18));
            knob.slider.setBounds (cell);
        }
    }
}
