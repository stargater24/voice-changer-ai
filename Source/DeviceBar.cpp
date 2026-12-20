#include "DeviceBar.h"

namespace
{
    const juce::Colour dimText    { 0xff9aa3b2 };
    const juce::Colour liveColour { 0xff66bb6a };
    const juce::Colour offColour  { 0xffef5350 };
    const juce::Colour panel      { 0xff1f232b };

    juce::AudioIODeviceType* currentType (juce::AudioDeviceManager& dm)
    {
        if (auto* t = dm.getCurrentDeviceTypeObject())
            return t;
        const auto& types = dm.getAvailableDeviceTypes();
        return types.isEmpty() ? nullptr : types.getFirst();
    }

    juce::String defaultDeviceName (juce::AudioDeviceManager& dm, bool isInput)
    {
        if (auto* type = currentType (dm))
        {
            const auto names = type->getDeviceNames (isInput);
            const int index = type->getDefaultDeviceIndex (isInput);
            if (juce::isPositiveAndBelow (index, names.size()))
                return names[index];
            if (! names.isEmpty())
                return names[0];
        }
        return {};
    }

    constexpr const char* micKey = "micDevice";
}

DeviceBar::DeviceBar (juce::AudioDeviceManager& outputManager,
                      InputBridge& bridge,
                      std::atomic<bool>& useBridge,
                      juce::Value& muteInputValue,
                      int pluginLatencySamples,
                      std::function<void()> onSettingsChanged,
                      bool manageDevices)
    : deviceManager (outputManager),
      inputBridge (bridge),
      useInputBridge (useBridge),
      pluginLatency (pluginLatencySamples),
      saveSettings (std::move (onSettingsChanged)),
      manage (manageDevices)
{
    muteInput.referTo (muteInputValue);
    muteInput.addListener (this);

    juce::PropertiesFile::Options options;
    options.applicationName     = "Voice Mode";
    options.filenameSuffix      = "devices";
    options.osxLibrarySubFolder = "Application Support";
    prefs = std::make_unique<juce::PropertiesFile> (options);

    inLabel.setText ("Mic", juce::dontSendNotification);
    outLabel.setText ("Send to", juce::dontSendNotification);
    for (auto* l : { &inLabel, &outLabel })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (*l);
    }

    infoLabel.setColour (juce::Label::textColourId, dimText);
    infoLabel.setJustificationType (juce::Justification::centredLeft);
    infoLabel.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (infoLabel);

    inBox.onChange  = [this] { chooseMic(); };
    outBox.onChange = [this] { chooseOutput(); };
    addAndMakeVisible (inBox);
    addAndMakeVisible (outBox);

    micLive.setTooltip ("Turn the mic on. Use headphones if 'Send to' is your speakers, to avoid feedback.");
    micLive.onClick = [this]
    {
        muteInput.setValue (! micLive.getToggleState());
        if (saveSettings) saveSettings();
    };
    addAndMakeVisible (micLive);

    deviceManager.addChangeListener (this);

    if (manage)
        startDevices();

    refresh();
}

DeviceBar::~DeviceBar()
{
    deviceManager.removeChangeListener (this);
    muteInput.removeListener (this);
}

void DeviceBar::startDevices()
{
    // The main device does output only; the mic goes through the bridge.
    auto setup = deviceManager.getAudioDeviceSetup();

    juce::String mic = prefs->getValue (micKey);
    if (mic.isEmpty())
        mic = setup.inputDeviceName;
    if (mic.isEmpty())
        mic = defaultDeviceName (deviceManager, true);

    setup.inputDeviceName = {};
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    if (setup.outputDeviceName.isEmpty())
        setup.outputDeviceName = defaultDeviceName (deviceManager, false);
    setup.useDefaultOutputChannels = true;
    setup.sampleRate = 0.0;

    if (const auto error = deviceManager.setAudioDeviceSetup (setup, true); error.isNotEmpty())
        lastError = "Output: " + error;
    else if (saveSettings)
        saveSettings();

    inputBridge.setLive (! (bool) muteInput.getValue());
    if (const auto error = inputBridge.open (mic); error.isNotEmpty())
        lastError = "Mic: " + error;
    else
    {
        prefs->setValue (micKey, mic);
        prefs->saveIfNeeded();
    }

    useInputBridge.store (true);

    // Leave a short note for troubleshooting: ~/Library/Logs/Voice Mode/Voice Mode.log
    if (logger == nullptr)
        logger.reset (juce::FileLogger::createDefaultAppLogger ("Voice Mode", "Voice Mode.log", "Voice Mode device log"));
    const auto now = deviceManager.getAudioDeviceSetup();
    logger->logMessage ("Start: mic='" + mic + "' (" + juce::String (inputBridge.getInputSampleRate()) + " Hz, "
                        + (inputBridge.isOpen() ? "open" : "NOT open") + "), output='" + now.outputDeviceName
                        + "' (" + juce::String (now.sampleRate) + " Hz), error='" + lastError + "'");
}

void DeviceBar::refresh()
{
    const auto setup = deviceManager.getAudioDeviceSetup();
    const auto micName = manage ? inputBridge.getDeviceName() : setup.inputDeviceName;

    auto fill = [] (juce::ComboBox& box, const juce::StringArray& names, const juce::String& current)
    {
        box.clear (juce::dontSendNotification);
        box.addItemList (names, 1);
        box.setTextWhenNothingSelected ("Choose...");
        const int index = names.indexOf (current);
        if (index >= 0)
            box.setSelectedItemIndex (index, juce::dontSendNotification);
    };

    if (auto* type = currentType (deviceManager))
    {
        fill (inBox,  type->getDeviceNames (true),  micName);
        fill (outBox, type->getDeviceNames (false), setup.outputDeviceName);
    }

    const bool live = ! (bool) muteInput.getValue();
    micLive.setToggleState (live, juce::dontSendNotification);
    micLive.setColour (juce::ToggleButton::textColourId, live ? liveColour : offColour);
    micLive.setColour (juce::ToggleButton::tickColourId, liveColour);

    juce::String info;
    auto colour = dimText;
    if (lastError.isNotEmpty())
    {
        info = lastError;
        colour = offColour;
    }
    else if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        const double sr = device->getCurrentSampleRate();
        const int buffer = device->getCurrentBufferSizeSamples();
        const double outMs = 1000.0 * (device->getOutputLatencyInSamples() + buffer + pluginLatency) / sr;
        const double totalMs = outMs + inputBridge.getBufferMs();
        const double micRate = inputBridge.getInputSampleRate();

        info << "~" << juce::roundToInt (totalMs) << " ms delay  |  ";
        if (micRate > 0.0 && std::abs (micRate - sr) > 1.0)
            info << "mic " << juce::String (micRate / 1000.0, 0) << " kHz -> " << juce::String (sr / 1000.0, 0) << " kHz";
        else
            info << juce::String (sr / 1000.0, 1) << " kHz";
    }
    else
    {
        info = "No output device open";
        colour = offColour;
    }
    infoLabel.setColour (juce::Label::textColourId, colour);
    infoLabel.setText (info, juce::dontSendNotification);
    repaint();
}

void DeviceBar::chooseMic()
{
    if (inBox.getSelectedItemIndex() < 0 || ! manage)
        return;

    const auto previous = inputBridge.getDeviceName();
    const auto wanted = inBox.getText();

    if (const auto error = inputBridge.open (wanted); error.isNotEmpty())
    {
        if (logger != nullptr) logger->logMessage ("Mic change to '" + wanted + "' failed: " + error);
        inputBridge.open (previous);
        showProblem ("Can't open this mic",
                     "\"" + wanted + "\" could not be opened, so the previous mic was kept.\n\n"
                     "Check System Settings > Privacy & Security > Microphone, and that the device is connected.",
                     error);
    }
    else
    {
        lastError = {};
        prefs->setValue (micKey, wanted);
        prefs->saveIfNeeded();
    }

    refresh();
}

void DeviceBar::chooseOutput()
{
    if (outBox.getSelectedItemIndex() < 0 || ! manage)
        return;

    const auto previous = deviceManager.getAudioDeviceSetup();
    auto setup = previous;
    setup.outputDeviceName = outBox.getText();
    setup.useDefaultOutputChannels = true;
    setup.inputDeviceName = {};
    setup.sampleRate = 0.0; // use the output device's own rate; the mic is converted to match

    if (const auto error = deviceManager.setAudioDeviceSetup (setup, true); error.isNotEmpty())
    {
        if (logger != nullptr) logger->logMessage ("Output change to '" + setup.outputDeviceName + "' failed: " + error);
        deviceManager.setAudioDeviceSetup (previous, true);
        showProblem ("Can't use this output",
                     "\"" + setup.outputDeviceName + "\" could not be opened, so the previous output was kept.",
                     error);
    }
    else
    {
        lastError = {};
        if (saveSettings)
            saveSettings();
    }

    refresh();
}

void DeviceBar::showProblem (const juce::String& title, const juce::String& message, const juce::String& details)
{
    lastError = title;
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title,
                                            message + "\n\n(Details: " + details + ")");
}

void DeviceBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void DeviceBar::valueChanged (juce::Value&)
{
    inputBridge.setLive (! (bool) muteInput.getValue());
    refresh();
}

void DeviceBar::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
}

void DeviceBar::resized()
{
    auto r = getLocalBounds().reduced (10, 7);

    micLive.setBounds (r.removeFromLeft (100));
    r.removeFromLeft (8);
    inLabel.setBounds (r.removeFromLeft (40));
    inBox.setBounds (r.removeFromLeft (210));
    r.removeFromLeft (12);
    outLabel.setBounds (r.removeFromLeft (64));
    outBox.setBounds (r.removeFromLeft (210));
    r.removeFromLeft (12);
    infoLabel.setBounds (r);
}
