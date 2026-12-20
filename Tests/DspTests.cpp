// Headless checks for the pitch/formant shifter. No audio device needed.
// Run: ctest --test-dir build --output-on-failure

#include <juce_dsp/juce_dsp.h>
#include "../Source/PitchFormantShifter.h"
#include "../Source/PluginProcessor.h"
#include "../Source/Presets.h"
#include "../Source/InputBridge.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0;

    void check (bool ok, const char* name, double value)
    {
        std::printf ("%s  %-48s (%.3f)\n", ok ? "PASS" : "FAIL", name, value);
        if (! ok)
            ++failures;
    }

    std::vector<float> sine (double sr, double hz, int n, float amp = 0.5f)
    {
        std::vector<float> v ((size_t) n);
        for (int i = 0; i < n; ++i)
            v[(size_t) i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr);
        return v;
    }

    // A crude "vowel": a sawtooth (the vocal cords) through one resonance
    // (a formant) at formantHz.
    std::vector<float> vowel (double sr, double hz, double formantHz, int n)
    {
        std::vector<float> v ((size_t) n);
        const double r = 0.985, w = juce::MathConstants<double>::twoPi * formantHz / sr;
        const double a1 = 2.0 * r * std::cos (w), a2 = -r * r;
        double ph = 0.0, x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0, peak = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double x = 2.0 * ph - 1.0;
            ph += hz / sr;
            if (ph >= 1.0) ph -= 1.0;
            const double y = (x - x2) + a1 * y1 + a2 * y2;   // band-pass resonator
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            v[(size_t) i] = (float) y;
            peak = juce::jmax (peak, std::abs (y));
        }
        for (auto& s : v)
            s = (float) (s * 0.5 / peak);
        return v;
    }

    void run (PitchFormantShifter& s, std::vector<float>& buf, int block = 256)
    {
        for (int pos = 0; pos < (int) buf.size(); pos += block)
            s.process (buf.data() + pos, juce::jmin (block, (int) buf.size() - pos));
    }

    double rms (const std::vector<float>& v, int from, int to)
    {
        double acc = 0.0;
        for (int i = from; i < to; ++i)
            acc += (double) v[(size_t) i] * v[(size_t) i];
        return std::sqrt (acc / (to - from));
    }

    // Fundamental frequency by autocorrelation (50-500 Hz search).
    double estimateF0 (const std::vector<float>& v, int from, double sr)
    {
        const int len = (int) (sr * 0.1);
        const int minLag = (int) (sr / 500.0), maxLag = (int) (sr / 50.0);
        std::vector<double> ac ((size_t) maxLag + 2, 0.0);
        double best = 0.0;
        for (int lag = minLag; lag <= maxLag + 1; ++lag)
        {
            double acc = 0.0;
            for (int i = 0; i < len; ++i)
                acc += (double) v[(size_t) (from + i)] * v[(size_t) (from + i + lag)];
            ac[(size_t) lag] = acc;
            best = juce::jmax (best, acc);
        }
        // First strong peak = the period (later peaks are its multiples).
        int bestLag = minLag;
        for (int lag = minLag + 1; lag <= maxLag; ++lag)
            if (ac[(size_t) lag] >= 0.85 * best
                && ac[(size_t) lag] >= ac[(size_t) lag - 1] && ac[(size_t) lag] >= ac[(size_t) lag + 1])
            {
                bestLag = lag;
                break;
            }
        return sr / bestLag;
    }

    // Brightness: magnitude-weighted mean frequency between 300 Hz and 4 kHz.
    double bandCentroid (const std::vector<float>& v, int from, double sr)
    {
        constexpr int order = 14, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> data ((size_t) size * 2, 0.0f);
        for (int i = 0; i < size; ++i)
            data[(size_t) i] = v[(size_t) (from + i)];
        fft.performFrequencyOnlyForwardTransform (data.data(), true);
        double num = 0.0, den = 0.0;
        for (int k = (int) (300.0 * size / sr); k < (int) (4000.0 * size / sr); ++k)
        {
            num += k * (double) data[(size_t) k];
            den += (double) data[(size_t) k];
        }
        return den > 0.0 ? num / den * sr / size : 0.0;
    }

    bool allFinite (const std::vector<float>& v)
    {
        for (auto x : v)
            if (! std::isfinite (x))
                return false;
        return true;
    }
}

int main()
{
    const double sr = 48000.0;
    const int n = (int) sr * 2;
    const int settle = (int) sr / 2;

    // 1. With no shift, audio passes through with exactly the reported delay.
    {
        PitchFormantShifter s;
        s.prepare (sr);
        std::vector<float> buf ((size_t) 4096, 0.0f);
        buf[100] = 1.0f;
        run (s, buf);
        const int expected = 100 + s.getLatencySamples();
        check (buf[(size_t) expected] == 1.0f, "bypass delays by reported latency", s.getLatencySamples());
    }

    // 2. A tiny shift (vocoder active) keeps the level the same (within 1.5 dB).
    {
        PitchFormantShifter s;
        s.prepare (sr);
        s.setPitchSemitones (0.01f);
        auto in = sine (sr, 220.0, n);
        auto buf = in;
        run (s, buf);
        const double db = juce::Decibels::gainToDecibels (rms (buf, settle, n) / rms (in, settle, n));
        check (std::abs (db) < 1.5, "vocoder unity level (dB)", db);
        check (allFinite (buf), "vocoder output is finite", 0.0);
    }

    // The remaining tests use a voice-like source (harmonics + a formant),
    // because a formant-preserving shifter is built for voices, not pure tones.
    const auto ratio = [] (double st) { return std::pow (2.0, st / 12.0); };
    const auto near  = [] (double a, double b, double tol) { return std::abs (a / b - 1.0) < tol; };

    // 3. Pitch up and down hits the right note.
    for (float st : { 7.0f, -5.0f, 12.0f })
    {
        PitchFormantShifter s;
        s.prepare (sr);
        s.setPitchSemitones (st);
        auto buf = vowel (sr, 150.0, 800.0, n);
        run (s, buf);
        const double f0 = estimateF0 (buf, settle, sr);
        char name[64];
        std::snprintf (name, sizeof (name), "pitch %+.0f st: 150 Hz -> %.1f Hz", st, 150.0 * ratio (st));
        check (near (f0, 150.0 * ratio (st), 0.03), name, f0);
    }

    // 4. Pitch shift keeps the voice's tone (formants), so no chipmunk effect.
    //    A plain resampling shift of +7 st would raise brightness by ~50%.
    {
        auto in = vowel (sr, 150.0, 800.0, n);
        const double c0 = bandCentroid (in, settle, sr);

        PitchFormantShifter s;
        s.prepare (sr);
        s.setPitchSemitones (7.0f);
        auto buf = in;
        run (s, buf);
        const double c1 = bandCentroid (buf, settle, sr);
        check (near (c1, c0, 0.15), "pitch +7 st keeps brightness within 15%", c1 / c0);
    }

    // 5. Formant shift changes the tone but keeps the note.
    {
        auto in = vowel (sr, 150.0, 800.0, n);
        const double c0 = bandCentroid (in, settle, sr);

        for (float st : { 6.0f, -6.0f })
        {
            PitchFormantShifter s;
            s.prepare (sr);
            s.setFormantSemitones (st);
            auto buf = in;
            run (s, buf);

            const double f0 = estimateF0 (buf, settle, sr);
            const double c1 = bandCentroid (buf, settle, sr);
            char name[64];
            std::snprintf (name, sizeof (name), "formant %+.0f st keeps 150 Hz note", st);
            check (near (f0, 150.0, 0.03), name, f0);
            std::snprintf (name, sizeof (name), "formant %+.0f st moves brightness that way", st);
            check (st > 0 ? c1 > c0 * 1.1 : c1 < c0 / 1.1, name, c1 / c0);
            check (allFinite (buf), "formant output is finite", 0.0);
        }
    }

    // 6. 96 kHz works too.
    {
        const double sr96 = 96000.0;
        PitchFormantShifter s;
        s.prepare (sr96);
        s.setPitchSemitones (7.0f);
        auto buf = vowel (sr96, 150.0, 800.0, (int) sr96 * 2);
        run (s, buf);
        const double f0 = estimateF0 (buf, (int) sr96 / 2, sr96);
        check (near (f0, 150.0 * ratio (7.0), 0.03), "96 kHz pitch +7 st", f0);
    }

    // 7. Whole chain: every preset produces a sensible, finite signal, and the
    //    processor reports the shifter's latency to the host.
    {
        juce::ScopedJuceInitialiser_GUI gui;
        auto in = vowel (sr, 150.0, 800.0, n);
        const double inRms = rms (in, settle, n);

        for (const auto& preset : getPresets())
        {
            VoiceChangerProcessor proc;
            applyPreset (proc.state, preset);
            proc.setPlayConfigDetails (2, 2, sr, 512);
            proc.prepareToPlay (sr, 512);

            std::vector<float> outL ((size_t) n), outR ((size_t) n);
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;
            for (int pos = 0; pos + 512 <= n; pos += 512)
            {
                buffer.copyFrom (0, 0, in.data() + pos, 512);
                buffer.clear (1, 0, 512); // mic only on the first channel
                proc.processBlock (buffer, midi);
                std::copy (buffer.getReadPointer (0), buffer.getReadPointer (0) + 512, outL.begin() + pos);
                std::copy (buffer.getReadPointer (1), buffer.getReadPointer (1) + 512, outR.begin() + pos);
            }

            const double db = juce::Decibels::gainToDecibels (rms (outL, settle, n - 512) / inRms);
            char name[96];
            std::snprintf (name, sizeof (name), "preset '%s' level change (dB)", preset.name);
            check (allFinite (outL) && db > -20.0 && db < 20.0, name, db);
            std::snprintf (name, sizeof (name), "preset '%s' voice on both channels", preset.name);
            check (outL == outR, name, 0.0);
            check (proc.getLatencySamples() == 768, "processor reports latency", proc.getLatencySamples());
        }
    }

    // 8. Mic bridge: a 24 kHz mic (AirPods call mode) feeding a 48 kHz output,
    //    with the two clocks 0.1% apart, keeps the right pitch with no gaps.
    {
        InputBridge bridge;
        bridge.setLive (true);
        const double inRate = 24000.0 * 1.001, outRate = 48000.0;
        bridge.simulateStart (inRate, 240);

        const auto in = sine (inRate, 440.0, (int) inRate * 6);
        std::vector<float> out ((size_t) outRate * 6, 0.0f);
        int inPos = 0, outPos = 0, gaps = 0;
        const int outBlock = 512;

        // Interleave input and output callbacks in real-time proportion.
        double inDue = 0.0;
        while (outPos + outBlock <= (int) out.size())
        {
            inDue += outBlock * inRate / outRate;
            while (inPos + 240 <= (int) in.size() && inPos + 240 <= (int) inDue)
            {
                bridge.pushInput (in.data() + inPos, 240);
                inPos += 240;
            }
            bridge.read (out.data() + outPos, outBlock, outRate);
            outPos += outBlock;
        }

        // After the first half second, no silent blocks should appear.
        for (int pos = (int) outRate / 2; pos + outBlock <= outPos; pos += outBlock)
            if (rms (out, pos, pos + outBlock) < 0.05)
                ++gaps;

        const double f0 = estimateF0 (out, (int) outRate * 3, outRate);
        check (gaps == 0, "bridge 24k->48k: no dropouts over 5 s (gap blocks)", gaps);
        check (near (f0, 440.0, 0.01), "bridge 24k->48k: pitch stays 440 Hz", f0);
        check (allFinite (out), "bridge output is finite", 0.0);
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
