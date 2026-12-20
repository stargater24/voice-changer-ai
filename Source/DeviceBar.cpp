#include "DeviceBar.h"

namespace
{
    const juce::Colour textColour { 0xffe6e8ee };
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
}

DeviceBar::DeviceBar (juce::AudioDeviceManager& manager,
                      juce::Value& muteInputValue,
                      int pluginLatencySamples,
                      std::function<void()> onSettingsChanged)
    : deviceManager (manager),
      pluginLatency (pluginLatencySamples),
      saveSettings (std::move (onSettingsChanged))
{
    muteInput.referTo (muteInputValue);
    muteInput.addListener (this);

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
    addAndMakeVisible (infoLabel);

    inBox.onChange  = [this] { chooseDevice (true); };
    outBox.onChange = [this] { chooseDevice (false); };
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
    refresh();
}

DeviceBar::~DeviceBar()
{
    deviceManager.removeChangeListener (this);
    muteInput.removeListener (this);
}

void DeviceBar::refresh()
{
    const auto setup = deviceManager.getAudioDeviceSetup();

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
        fill (inBox,  type->getDeviceNames (true),  setup.inputDeviceName);
        fill (outBox, type->getDeviceNames (false), setup.outputDeviceName);
    }

    const bool live = ! (bool) muteInput.getValue();
    micLive.setToggleState (live, juce::dontSendNotification);
    micLive.setColour (juce::ToggleButton::textColourId, live ? liveColour : offColour);
    micLive.setColour (juce::ToggleButton::tickColourId, liveColour);

    juce::String info;
    if (lastError.isNotEmpty())
    {
        info = lastError;
        infoLabel.setColour (juce::Label::textColourId, offColour);
    }
    else if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        const double sr = device->getCurrentSampleRate();
        const int buffer = device->getCurrentBufferSizeSamples();
        const int total = device->getInputLatencyInSamples() + device->getOutputLatencyInSamples()
                        + buffer + pluginLatency;
        info << juce::String (sr / 1000.0, 1) << " kHz  |  "
             << buffer << " buffer  |  ~" << juce::roundToInt (1000.0 * total / sr) << " ms delay";
        infoLabel.setColour (juce::Label::textColourId, dimText);
    }
    else
    {
        info = "No audio device open";
        infoLabel.setColour (juce::Label::textColourId, offColour);
    }
    infoLabel.setText (info, juce::dontSendNotification);
    repaint();
}

void DeviceBar::chooseDevice (bool isInput)
{
    auto& box = isInput ? inBox : outBox;
    if (box.getSelectedItemIndex() < 0)
        return;

    auto setup = deviceManager.getAudioDeviceSetup();
    if (isInput)
    {
        setup.inputDeviceName = box.getText();
        setup.useDefaultInputChannels = true;
    }
    else
    {
        setup.outputDeviceName = box.getText();
        setup.useDefaultOutputChannels = true;
    }

    lastError = deviceManager.setAudioDeviceSetup (setup, true);
    if (lastError.isEmpty() && saveSettings)
        saveSettings();

    refresh();
}

void DeviceBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void DeviceBar::valueChanged (juce::Value&)
{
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
