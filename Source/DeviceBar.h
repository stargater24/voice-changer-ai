#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

/**
    Mic (input) and speaker (output) pickers, a "Mic live" switch and a
    latency readout. Shown on the main window of the standalone app only;
    inside OBS or a DAW the host owns the audio devices.

    Choices are remembered between launches (onSettingsChanged saves them).
*/
class DeviceBar final : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Value::Listener
{
public:
    DeviceBar (juce::AudioDeviceManager& manager,
               juce::Value& muteInputValue,
               int pluginLatencySamples,
               std::function<void()> onSettingsChanged);
    ~DeviceBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 44;

private:
    void refresh();
    void chooseDevice (bool isInput);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void valueChanged (juce::Value&) override;

    juce::AudioDeviceManager& deviceManager;
    juce::Value muteInput;
    int pluginLatency = 0;
    std::function<void()> saveSettings;

    juce::Label inLabel, outLabel, infoLabel;
    juce::ComboBox inBox, outBox;
    juce::ToggleButton micLive { "Mic live" };
    juce::String lastError;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeviceBar)
};
