#include "PitchFormantShifter.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    constexpr double pi    = juce::MathConstants<double>::pi;
}

void PitchFormantShifter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    // ~21 ms frames at 44.1/48 kHz; double the frame at higher rates so the
    // frequency resolution (and the sound) stays the same.
    fftOrder     = sampleRate > 60000.0 ? 11 : 10;
    fftSize      = 1 << fftOrder;
    oversampling = 4;
    hopSize      = fftSize / oversampling;
    halfSize     = fftSize / 2;
    latency      = fftSize - hopSize;

    fft = std::make_unique<juce::dsp::FFT> (fftOrder);

    window.resize ((size_t) fftSize);
    for (int k = 0; k < fftSize; ++k)
        window[(size_t) k] = (float) (0.5 - 0.5 * std::cos (twoPi * k / fftSize)); // periodic Hann

    // Sum of squared Hann windows at 75% overlap is 1.5: normalise overlap-add.
    olaNorm = 1.0f / 1.5f;

    inFifo  .assign ((size_t) fftSize, 0.0f);
    outFifo .assign ((size_t) fftSize, 0.0f);
    outAccum.assign ((size_t) fftSize * 2, 0.0f);
    fftData .assign ((size_t) fftSize * 2, 0.0f);

    const auto bins = (size_t) halfSize + 1;
    anaMag  .assign (bins, 0.0f);
    anaFreq .assign (bins, 0.0f);
    synMag  .assign (bins, 0.0f);
    synFreq .assign (bins, 0.0f);
    logMag  .assign (bins, 0.0f);
    envelope.assign (bins, 1.0f);
    prefix  .assign (bins + 1, 0.0f);
    lastPhase.assign (bins, 0.0);
    sumPhase .assign (bins, 0.0);

    // Envelope width: ~150 Hz either side, enough to bridge the gaps between
    // the harmonics of most speaking voices while keeping formants sharp.
    const double binHz = sampleRate / fftSize;
    envelopeHalfWidth = juce::jmax (2, (int) std::lround (150.0 / binHz));

    // Measure this platform's FFT round-trip gain once, so the output level is
    // right whatever FFT backend JUCE picked.
    {
        std::mt19937 rng (1234);
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float> test ((size_t) fftSize * 2, 0.0f), ref ((size_t) fftSize);
        for (int k = 0; k < fftSize; ++k)
            test[(size_t) k] = ref[(size_t) k] = dist (rng);

        fft->performRealOnlyForwardTransform (test.data());
        fft->performRealOnlyInverseTransform (test.data());

        double num = 0.0, den = 0.0;
        for (int k = 0; k < fftSize; ++k)
        {
            num += (double) ref[(size_t) k] * ref[(size_t) k];
            den += (double) ref[(size_t) k] * test[(size_t) k];
        }
        fftScale = den != 0.0 ? (float) (num / den) : 1.0f;
    }

    reset();
}

void PitchFormantShifter::reset()
{
    std::fill (inFifo.begin(),   inFifo.end(),   0.0f);
    std::fill (outFifo.begin(),  outFifo.end(),  0.0f);
    std::fill (outAccum.begin(), outAccum.end(), 0.0f);
    std::fill (lastPhase.begin(), lastPhase.end(), 0.0);
    std::fill (sumPhase.begin(),  sumPhase.end(),  0.0);
    rover = latency;
    wasBypassed = true;
}

void PitchFormantShifter::setPitchSemitones (float semitones) noexcept
{
    pitchRatio = std::pow (2.0f, semitones / 12.0f);
}

void PitchFormantShifter::setFormantSemitones (float semitones) noexcept
{
    formantRatio = std::pow (2.0f, semitones / 12.0f);
}

void PitchFormantShifter::process (float* samples, int numSamples) noexcept
{
    const bool bypass = std::abs (pitchRatio - 1.0f) < 1.0e-4f
                     && std::abs (formantRatio - 1.0f) < 1.0e-4f;

    if (wasBypassed && ! bypass)
    {
        // Coming out of bypass: start the vocoder from a clean state.
        std::fill (outFifo.begin(),  outFifo.end(),  0.0f);
        std::fill (outAccum.begin(), outAccum.end(), 0.0f);
        std::fill (lastPhase.begin(), lastPhase.end(), 0.0);
        std::fill (sumPhase.begin(),  sumPhase.end(),  0.0);
    }
    wasBypassed = bypass;

    for (int i = 0; i < numSamples; ++i)
    {
        inFifo[(size_t) rover] = samples[i];
        samples[i] = bypass ? inFifo[(size_t) (rover - latency)]
                            : outFifo[(size_t) (rover - latency)];
        ++rover;

        if (rover >= fftSize)
        {
            rover = latency;

            if (! bypass)
                processFrame();

            // Slide the input window along by one hop.
            std::copy (inFifo.begin() + hopSize, inFifo.end(), inFifo.begin());
        }
    }
}

float PitchFormantShifter::envelopeAt (float bin) const noexcept
{
    if (bin <= 0.0f)
        return envelope[0];
    if (bin >= (float) halfSize)
        return envelope[(size_t) halfSize];

    const auto i0 = (int) bin;
    const auto frac = bin - (float) i0;
    return envelope[(size_t) i0] + frac * (envelope[(size_t) i0 + 1] - envelope[(size_t) i0]);
}

void PitchFormantShifter::processFrame() noexcept
{
    const double binHz    = sampleRate / fftSize;
    const double expected = twoPi * hopSize / fftSize;

    // ---- Analysis --------------------------------------------------------
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    for (int k = 0; k < fftSize; ++k)
        fftData[(size_t) k] = inFifo[(size_t) k] * window[(size_t) k];

    fft->performRealOnlyForwardTransform (fftData.data(), true);

    for (int k = 0; k <= halfSize; ++k)
    {
        const double re = fftData[(size_t) (2 * k)];
        const double im = fftData[(size_t) (2 * k + 1)];

        anaMag[(size_t) k] = (float) std::sqrt (re * re + im * im);

        const double phase = std::atan2 (im, re);
        double delta = phase - lastPhase[(size_t) k];
        lastPhase[(size_t) k] = phase;

        delta -= (double) k * expected;
        auto qpd = (long) (delta / pi);
        if (qpd >= 0) qpd += qpd & 1;
        else          qpd -= qpd & 1;
        delta -= pi * (double) qpd;

        const double deviation = oversampling * delta / twoPi;
        anaFreq[(size_t) k] = (float) (((double) k + deviation) * binHz);
    }

    // ---- Spectral envelope ---------------------------------------------------
    // Trace the tops of the harmonics (running max of the log magnitude), then
    // smooth that line. This follows narrow formants closely without being
    // fooled by the dips between harmonics.
    for (int k = 0; k <= halfSize; ++k)
        logMag[(size_t) k] = std::log (anaMag[(size_t) k] + 1.0e-9f);

    prefix[0] = 0.0f;
    for (int k = 0; k <= halfSize; ++k)
    {
        const int lo = juce::jmax (0, k - envelopeHalfWidth);
        const int hi = juce::jmin (halfSize, k + envelopeHalfWidth);
        float top = logMag[(size_t) lo];
        for (int j = lo + 1; j <= hi; ++j)
            top = juce::jmax (top, logMag[(size_t) j]);
        prefix[(size_t) k + 1] = prefix[(size_t) k] + top;
    }

    for (int k = 0; k <= halfSize; ++k)
    {
        const int lo = juce::jmax (0, k - envelopeHalfWidth);
        const int hi = juce::jmin (halfSize, k + envelopeHalfWidth);
        const float mean = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (float) (hi - lo + 1);
        envelope[(size_t) k] = std::exp (mean);
    }

    // ---- Move the harmonics (pitch) ----------------------------------------
    std::fill (synMag.begin(),  synMag.end(),  0.0f);
    std::fill (synFreq.begin(), synFreq.end(), 0.0f);

    for (int k = 0; k <= halfSize; ++k)
    {
        const auto target = (int) std::lround ((double) k * pitchRatio);
        if (target > halfSize)
            break;

        const float excitation = anaMag[(size_t) k] / (envelope[(size_t) k] + 1.0e-9f);
        synMag [(size_t) target] += excitation;
        synFreq[(size_t) target]  = anaFreq[(size_t) k] * pitchRatio;
    }

    // ---- Re-apply the (possibly stretched) envelope and resynthesise -------
    for (int k = 0; k <= halfSize; ++k)
    {
        const float mag = synMag[(size_t) k] * envelopeAt ((float) k / formantRatio);

        double delta = (double) synFreq[(size_t) k] - (double) k * binHz;
        delta /= binHz;
        delta = twoPi * delta / oversampling;
        delta += (double) k * expected;

        sumPhase[(size_t) k] = std::fmod (sumPhase[(size_t) k] + delta, twoPi);
        const double phase = sumPhase[(size_t) k];

        fftData[(size_t) (2 * k)]     = mag * (float) std::cos (phase);
        fftData[(size_t) (2 * k + 1)] = mag * (float) std::sin (phase);
    }

    fftData[1] = 0.0f;                               // DC is real
    fftData[(size_t) (2 * halfSize + 1)] = 0.0f;     // Nyquist is real

    // Mirror into the negative frequencies (harmless if the backend ignores them).
    for (int k = halfSize + 1; k < fftSize; ++k)
    {
        fftData[(size_t) (2 * k)]     =  fftData[(size_t) (2 * (fftSize - k))];
        fftData[(size_t) (2 * k + 1)] = -fftData[(size_t) (2 * (fftSize - k) + 1)];
    }

    fft->performRealOnlyInverseTransform (fftData.data());

    // ---- Overlap-add ------------------------------------------------------
    const float gain = fftScale * olaNorm;
    for (int k = 0; k < fftSize; ++k)
        outAccum[(size_t) k] += window[(size_t) k] * fftData[(size_t) k] * gain;

    std::copy (outAccum.begin(), outAccum.begin() + hopSize, outFifo.begin());
    std::copy (outAccum.begin() + hopSize, outAccum.begin() + fftSize + hopSize, outAccum.begin());
    std::fill (outAccum.begin() + fftSize, outAccum.end(), 0.0f);
}
