#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "PitchFormantShifter.h"
#include "InputBridge.h"

/**
    The voice chain, in order:

        Input gain -> Noise gate -> Low cut -> Warmth -> Presence -> Air
        -> Compressor (+ makeup) -> Pitch / Formant -> Reverb -> Output gain

    The voice is processed in mono (the first input channel, where a mic
    usually is) and copied to every output channel.

    Future: an optional AI voice-conversion stage slots in after the
    compressor, in place of / alongside the pitch-formant stage. See HANDOFF.md.
*/
class VoiceChangerProcessor final : public juce::AudioProcessor
{
public:
    VoiceChangerProcessor();
    ~VoiceChangerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;

    /** Standalone app only: the mic runs as its own device through this
        bridge, so it can use a different sample rate from the output. */
    InputBridge inputBridge;
    std::atomic<bool> useInputBridge { false };

private:
    void updateFilters();
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }

    double currentSampleRate = 48000.0;
    juce::AudioBuffer<float> mono;

    juce::dsp::NoiseGate<float>  gate;
    juce::dsp::IIR::Filter<float> lowCut, warmth, presence, air;
    juce::dsp::Compressor<float> compressor;
    PitchFormantShifter          shifter;
    juce::dsp::Reverb            reverb;

    float lastInputGain = 1.0f, lastMakeup = 1.0f, lastOutputGain = 1.0f;
    float lastLowCut = -1.0f, lastWarmth = -100.0f, lastPresence = -100.0f, lastAir = -100.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceChangerProcessor)
};
