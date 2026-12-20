#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <vector>

/**
    Runs the microphone as its own audio device, at whatever sample rate it
    wants, and hands its audio to the output device's thread converted to the
    output's rate.

    This is what lets any mic work with any output: for example AirPods in
    call mode (16-24 kHz) into MacBook speakers or BlackHole (48 kHz). It also
    absorbs the small clock drift between two separate devices by nudging the
    conversion ratio to keep a short buffer steady.

    Used by the standalone app only. Plugins get their audio from the host.
*/
class InputBridge final : private juce::AudioIODeviceCallback
{
public:
    InputBridge();
    ~InputBridge() override;

    /** Opens the named input device (empty = close). Returns an error or "". */
    juce::String open (const juce::String& inputDeviceName);
    void close();

    bool isOpen() const noexcept { return inputRate.load() > 0.0; }
    juce::String getDeviceName() const { return deviceName; }
    double getInputSampleRate() const noexcept { return inputRate.load(); }

    /** Silences the mic without closing it. */
    void setLive (bool shouldBeLive) noexcept { live.store (shouldBeLive); }

    /** Extra delay the bridge adds, in milliseconds. */
    double getBufferMs() const noexcept;

    /** Called on the OUTPUT device's audio thread: fills dest with mono mic
        audio at outputRate. Returns false (and fills silence) if no mic. */
    bool read (float* dest, int numSamples, double outputRate) noexcept;

    /** For tests: act as if an input device started / delivered audio. */
    void simulateStart (double rate, int blockSize) noexcept;
    void pushInput (const float* samples, int numSamples) noexcept;

private:
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

    juce::AudioDeviceManager manager;
    juce::String deviceName;

    static constexpr int fifoSize = 1 << 16; // ~1.3 s at 48 kHz
    juce::AbstractFifo fifo { fifoSize };
    std::vector<float> ring, scratch;

    juce::LagrangeInterpolator interpolator;
    std::atomic<double> inputRate { 0.0 };
    std::atomic<int> inputBlock { 512 };
    std::atomic<bool> live { false };
    std::atomic<bool> resetRequested { true };
    bool refilling = true;
    double drift = 0.0;
};
