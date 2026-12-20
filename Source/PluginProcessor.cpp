#include "PluginProcessor.h"
#include "PluginEditor.h"

using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;

VoiceChangerProcessor::VoiceChangerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "VoiceChangerAI", createParameterLayout())
{
}

bool VoiceChangerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    // Disabled input is allowed: the standalone app feeds the mic through its InputBridge.
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void VoiceChangerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 1 };

    mono.setSize (1, juce::jmax (1, samplesPerBlock), false, true, false);

    gate.prepare (spec);
    gate.setRatio (10.0f);
    gate.setAttack (1.0f);
    gate.setRelease (120.0f);

    // Give every filter a 2nd-order shape now (off the audio thread), so later
    // coefficient updates never allocate.
    *lowCut.coefficients   = Coeffs::makeHighPass  (sampleRate, 20.0f, 0.707f);
    *warmth.coefficients   = Coeffs::makeLowShelf  (sampleRate, 220.0f, 0.707f, 1.0f);
    *presence.coefficients = Coeffs::makePeakFilter (sampleRate, 3500.0f, 0.9f, 1.0f);
    *air.coefficients      = Coeffs::makeHighShelf (sampleRate, 10000.0f, 0.707f, 1.0f);
    for (auto* f : { &lowCut, &warmth, &presence, &air })
    {
        f->prepare (spec);
        f->reset();
    }
    lastLowCut = -1.0f; lastWarmth = lastPresence = lastAir = -100.0f;

    compressor.prepare (spec);
    compressor.setAttack (5.0f);
    compressor.setRelease (80.0f);

    shifter.prepare (sampleRate);
    setLatencySamples (shifter.getLatencySamples());

    reverb.prepare (spec);
    reverb.reset();

    lastInputGain  = juce::Decibels::decibelsToGain (get (ParamIDs::inputGain));
    lastMakeup     = juce::Decibels::decibelsToGain (get (ParamIDs::makeup));
    lastOutputGain = juce::Decibels::decibelsToGain (get (ParamIDs::outputGain));

    updateFilters();
}

void VoiceChangerProcessor::updateFilters()
{
    const auto sr = currentSampleRate;

    if (const auto v = get (ParamIDs::lowCut); ! juce::exactlyEqual (v, lastLowCut))
    {
        *lowCut.coefficients = Coeffs::makeHighPass (sr, v, 0.707f);
        lastLowCut = v;
    }
    if (const auto v = get (ParamIDs::warmth); ! juce::exactlyEqual (v, lastWarmth))
    {
        *warmth.coefficients = Coeffs::makeLowShelf (sr, 220.0f, 0.707f, juce::Decibels::decibelsToGain (v));
        lastWarmth = v;
    }
    if (const auto v = get (ParamIDs::presence); ! juce::exactlyEqual (v, lastPresence))
    {
        *presence.coefficients = Coeffs::makePeakFilter (sr, 3500.0f, 0.9f, juce::Decibels::decibelsToGain (v));
        lastPresence = v;
    }
    if (const auto v = get (ParamIDs::air); ! juce::exactlyEqual (v, lastAir))
    {
        *air.coefficients = Coeffs::makeHighShelf (sr, 10000.0f, 0.707f, juce::Decibels::decibelsToGain (v));
        lastAir = v;
    }
}

void VoiceChangerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    if (mono.getNumSamples() < numSamples)
        mono.setSize (1, numSamples, false, false, true); // rare: host sent a bigger block than promised

    // ---- Take the voice: from the standalone mic bridge, or else from the
    //      first input channel the host gives us -----------------------------
    const int numIn = getTotalNumInputChannels();
    if (useInputBridge.load())
        inputBridge.read (mono.getWritePointer (0), numSamples, currentSampleRate);
    else if (numIn > 0)
        mono.copyFrom (0, 0, buffer, 0, 0, numSamples);
    else
        mono.clear (0, 0, numSamples);

    // Work on exactly numSamples of the mono buffer.
    juce::dsp::AudioBlock<float> block (mono.getArrayOfWritePointers(), 1, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // ---- Input gain (ramped to avoid clicks) ------------------------------
    const float inGain = juce::Decibels::decibelsToGain (get (ParamIDs::inputGain));
    mono.applyGainRamp (0, 0, numSamples, lastInputGain, inGain);
    lastInputGain = inGain;

    // ---- Noise gate --------------------------------------------------------
    const float gateDb = get (ParamIDs::gateThreshold);
    if (gateDb > -89.5f)
    {
        gate.setThreshold (gateDb);
        gate.process (ctx);
    }

    // ---- EQ -----------------------------------------------------------------
    updateFilters();
    lowCut.process (ctx);
    warmth.process (ctx);
    presence.process (ctx);
    air.process (ctx);

    // ---- Compressor + makeup -------------------------------------------------
    compressor.setThreshold (get (ParamIDs::compThreshold));
    compressor.setRatio (get (ParamIDs::compRatio));
    compressor.process (ctx);

    const float makeup = juce::Decibels::decibelsToGain (get (ParamIDs::makeup));
    mono.applyGainRamp (0, 0, numSamples, lastMakeup, makeup);
    lastMakeup = makeup;

    // ---- Pitch / formant -----------------------------------------------------
    // (Future AI voice-conversion stage goes here.)
    shifter.setPitchSemitones (get (ParamIDs::pitch));
    shifter.setFormantSemitones (get (ParamIDs::formant));
    shifter.process (mono.getWritePointer (0), numSamples);

    // ---- Reverb ----------------------------------------------------------------
    const float mix = get (ParamIDs::reverbMix) / 100.0f;
    if (mix > 0.0f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize   = get (ParamIDs::reverbSize) / 100.0f;
        rp.damping    = 0.5f;
        rp.wetLevel   = mix;
        rp.dryLevel   = 1.0f - 0.5f * mix;
        rp.width      = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.process (ctx);
    }

    // ---- Output gain, copied to every output channel ---------------------------
    const float outGain = juce::Decibels::decibelsToGain (get (ParamIDs::outputGain));
    mono.applyGainRamp (0, 0, numSamples, lastOutputGain, outGain);
    lastOutputGain = outGain;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, mono, 0, 0, numSamples);
}

juce::AudioProcessorEditor* VoiceChangerProcessor::createEditor()
{
    return new VoiceChangerEditor (*this);
}

void VoiceChangerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoiceChangerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoiceChangerProcessor();
}
