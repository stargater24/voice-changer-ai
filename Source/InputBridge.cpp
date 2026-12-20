#include "InputBridge.h"

#include <algorithm>
#include <cmath>

InputBridge::InputBridge()
{
    ring.assign ((size_t) fifoSize, 0.0f);
    scratch.assign ((size_t) fifoSize, 0.0f);
}

InputBridge::~InputBridge()
{
    close();
}

juce::String InputBridge::open (const juce::String& inputDeviceName)
{
    close();
    if (inputDeviceName.isEmpty())
        return {};

    // Input only, at the device's own preferred rate.
    auto error = manager.initialise (1, 0, nullptr, false);
    if (error.isNotEmpty())
        return error;

    auto setup = manager.getAudioDeviceSetup();
    setup.inputDeviceName = inputDeviceName;
    setup.outputDeviceName = {};
    setup.useDefaultInputChannels = true;
    setup.sampleRate = 0.0;
    setup.bufferSize = 0;

    error = manager.setAudioDeviceSetup (setup, true);
    if (error.isNotEmpty() || manager.getCurrentAudioDevice() == nullptr)
    {
        manager.closeAudioDevice();
        return error.isNotEmpty() ? error : juce::String ("Could not open " + inputDeviceName);
    }

    deviceName = inputDeviceName;
    manager.addAudioCallback (this);
    return {};
}

void InputBridge::close()
{
    manager.removeAudioCallback (this);
    manager.closeAudioDevice();
    inputRate.store (0.0);
    deviceName = {};
}

double InputBridge::getBufferMs() const noexcept
{
    const double rate = inputRate.load();
    if (rate <= 0.0)
        return 0.0;
    const double target = juce::jmax (2.0 * inputBlock.load(), 0.008 * rate);
    return 1000.0 * target / rate;
}

void InputBridge::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    simulateStart (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void InputBridge::simulateStart (double rate, int blockSize) noexcept
{
    inputBlock.store (juce::jmax (16, blockSize));
    inputRate.store (rate);
    resetRequested.store (true);
}

void InputBridge::audioDeviceStopped()
{
    inputRate.store (0.0);
}

void InputBridge::audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                                    float* const* outputChannelData, int numOutputChannels,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int ch = 0; ch < numOutputChannels; ++ch)
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputChannelData[ch], numSamples);

    if (numInputChannels > 0 && inputChannelData[0] != nullptr)
        pushInput (inputChannelData[0], numSamples);
}

void InputBridge::pushInput (const float* src, int numSamples) noexcept
{
    if (fifo.getFreeSpace() < numSamples)
        return; // reader is stalled; drop this block

    const auto scope = fifo.write (numSamples);
    if (scope.blockSize1 > 0) std::copy (src, src + scope.blockSize1, ring.begin() + scope.startIndex1);
    if (scope.blockSize2 > 0) std::copy (src + scope.blockSize1, src + numSamples, ring.begin() + scope.startIndex2);
}

bool InputBridge::read (float* dest, int numSamples, double outputRate) noexcept
{
    const double inRate = inputRate.load();
    if (inRate <= 0.0 || outputRate <= 0.0)
    {
        juce::FloatVectorOperations::clear (dest, numSamples);
        return false;
    }

    if (resetRequested.exchange (false))
    {
        fifo.read (fifo.getNumReady()); // discard
        interpolator.reset();
        refilling = true;
        drift = 0.0;
    }

    const double target = juce::jmax (2.0 * inputBlock.load(), 0.008 * inRate);
    const int ready = fifo.getNumReady();

    // Keep the buffer near its target: a tiny speed change (at most 0.5%)
    // soaks up clock drift between the two devices without audible pitch change.
    const double error = ((double) ready - target) / target;
    drift = 0.995 * drift + 0.005 * juce::jlimit (-0.005, 0.005, error * 0.002);
    const double speed = (inRate / outputRate) * (1.0 + drift);

    const int needed = (int) std::ceil (numSamples * speed) + 4;

    if (refilling && ready >= (int) target + needed)
        refilling = false;

    if (refilling || ready < needed || needed > fifoSize)
    {
        refilling = true;
        juce::FloatVectorOperations::clear (dest, numSamples);
        return true;
    }

    // Copy what we might need into one contiguous block, convert, then
    // consume only what the interpolator actually used.
    int start1, size1, start2, size2;
    fifo.prepareToRead (needed, start1, size1, start2, size2);
    std::copy (ring.begin() + start1, ring.begin() + start1 + size1, scratch.begin());
    if (size2 > 0)
        std::copy (ring.begin() + start2, ring.begin() + start2 + size2, scratch.begin() + size1);

    const int used = interpolator.process (speed, scratch.data(), dest, numSamples);
    fifo.finishedRead (juce::jmin (used, size1 + size2));

    if (! live.load())
        juce::FloatVectorOperations::clear (dest, numSamples);

    return true;
}
