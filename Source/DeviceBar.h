#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "InputBridge.h"

#include <atomic>
#include <functional>

/**
    Mic (input) and output pickers, a "Mic live" switch and a delay readout.
    Shown on the main window of the standalone app only; inside OBS or a DAW
    the host owns the audio devices.

    The output runs on the app's main audio device. The mic runs separately
    through an InputBridge, so any mic works with any output even when their
    sample rates differ (e.g. AirPods mic at 24 kHz into 48 kHz speakers).

    Choices are remembered between launches.
*/
class DeviceBar final : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Value::Listener
{
public:
    /** manageDevices = false only shows the controls (used for screenshots). */
    DeviceBar (juce::AudioDeviceManager& outputManager,
               InputBridge& bridge,
               std::atomic<bool>& useBridge,
               juce::Value& muteInputValue,
               int pluginLatencySamples,
               std::function<void()> onSettingsChanged,
               bool manageDevices = true);
    ~DeviceBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 44;

private:
    void startDevices();
    void refresh();
    void chooseMic();
    void chooseOutput();
    void showProblem (const juce::String& title, const juce::String& message, const juce::String& details);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void valueChanged (juce::Value&) override;

    juce::AudioDeviceManager& deviceManager;
    InputBridge& inputBridge;
    std::atomic<bool>& useInputBridge;
    juce::Value muteInput;
    int pluginLatency = 0;
    std::function<void()> saveSettings;
    bool manage = true;

    std::unique_ptr<juce::PropertiesFile> prefs;
    std::unique_ptr<juce::FileLogger> logger;

    juce::Label inLabel, outLabel, infoLabel;
    juce::ComboBox inBox, outBox;
    juce::ToggleButton micLive { "Mic live" };
    juce::String lastError;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeviceBar)
};
