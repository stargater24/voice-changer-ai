#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <memory>

/**
    Real-time pitch and formant shifter for a single (mono) voice channel.

    How it works (phase vocoder, short-time FFT):
      1. Each frame, the spectrum is split into a smooth "envelope" (the shape
         of the vocal tract, which sets the formants) and the fine "excitation"
         (the harmonics, which set the pitch).
      2. Pitch: the excitation's harmonics are moved up or down.
      3. Formant: the envelope is stretched up or down independently.
      4. The two are multiplied back together and resynthesised.

    Because the envelope is kept separate, a pitch shift on its own keeps the
    natural formants (no "chipmunk" effect), and a formant shift on its own
    changes the character of the voice without changing the note.

    When both shifts are zero the audio is passed through with the same delay,
    so the reported latency never changes while you move the sliders.

    No memory is allocated in process(); everything is sized in prepare().
*/
class PitchFormantShifter
{
public:
    void prepare (double sampleRate);
    void reset();

    void setPitchSemitones (float semitones) noexcept;
    void setFormantSemitones (float semitones) noexcept;

    /** Delay, in samples, that this processor adds. Valid after prepare(). */
    int getLatencySamples() const noexcept { return latency; }

    /** Processes one mono buffer in place. */
    void process (float* samples, int numSamples) noexcept;

private:
    void processFrame() noexcept;
    float envelopeAt (float bin) const noexcept;

    double sampleRate = 48000.0;
    int fftOrder = 10, fftSize = 1024, hopSize = 256, oversampling = 4, halfSize = 512;
    int latency = 768, rover = 768;

    std::unique_ptr<juce::dsp::FFT> fft;

    std::vector<float> window, inFifo, outFifo, outAccum, fftData;
    std::vector<float> anaMag, anaFreq, synMag, synFreq, logMag, prefix, envelope;
    std::vector<double> lastPhase, sumPhase;

    float pitchRatio = 1.0f, formantRatio = 1.0f;
    float fftScale = 1.0f, olaNorm = 1.0f;
    int envelopeHalfWidth = 5;
    bool wasBypassed = true;
};
