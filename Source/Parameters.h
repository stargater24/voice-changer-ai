#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** Parameter IDs, in one place so the processor, editor and presets agree. */
namespace ParamIDs
{
    inline constexpr const char* inputGain     = "inputGain";
    inline constexpr const char* gateThreshold = "gateThreshold";
    inline constexpr const char* lowCut        = "lowCut";
    inline constexpr const char* warmth        = "warmth";
    inline constexpr const char* presence      = "presence";
    inline constexpr const char* air           = "air";
    inline constexpr const char* compThreshold = "compThreshold";
    inline constexpr const char* compRatio     = "compRatio";
    inline constexpr const char* makeup        = "makeup";
    inline constexpr const char* pitch         = "pitch";
    inline constexpr const char* formant       = "formant";
    inline constexpr const char* reverbMix     = "reverbMix";
    inline constexpr const char* reverbSize    = "reverbSize";
    inline constexpr const char* outputGain    = "outputGain";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using P = AudioParameterFloat;

    auto db   = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                    AudioParameterFloatAttributes().withLabel ("dB"));
    };
    auto semi = [] (const char* id, const char* name)
    {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                    AudioParameterFloatAttributes().withLabel ("st"));
    };
    auto pct  = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 1.0f), def,
                                    AudioParameterFloatAttributes().withLabel ("%"));
    };

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (db (ParamIDs::inputGain,     "Input",          -24.0f, 24.0f,   0.0f));
    layout.add (db (ParamIDs::gateThreshold, "Gate",           -90.0f,  0.0f, -90.0f));

    NormalisableRange<float> lowCutRange (20.0f, 400.0f, 1.0f);
    lowCutRange.setSkewForCentre (100.0f);
    layout.add (std::make_unique<P> (ParameterID { ParamIDs::lowCut, 1 }, "Low Cut", lowCutRange, 20.0f,
                                     AudioParameterFloatAttributes().withLabel ("Hz")));

    layout.add (db (ParamIDs::warmth,        "Warmth",         -12.0f, 12.0f,   0.0f));
    layout.add (db (ParamIDs::presence,      "Presence",       -12.0f, 12.0f,   0.0f));
    layout.add (db (ParamIDs::air,           "Air",            -12.0f, 12.0f,   0.0f));

    layout.add (db (ParamIDs::compThreshold, "Comp Threshold", -60.0f,  0.0f,   0.0f));

    NormalisableRange<float> ratioRange (1.0f, 20.0f, 0.1f);
    ratioRange.setSkewForCentre (4.0f);
    layout.add (std::make_unique<P> (ParameterID { ParamIDs::compRatio, 1 }, "Comp Ratio", ratioRange, 1.0f,
                                     AudioParameterFloatAttributes().withLabel (":1")));

    layout.add (db (ParamIDs::makeup,        "Makeup",           0.0f, 24.0f,   0.0f));

    layout.add (semi (ParamIDs::pitch,   "Pitch"));
    layout.add (semi (ParamIDs::formant, "Formant"));

    layout.add (pct (ParamIDs::reverbMix,  "Reverb",     0.0f));
    layout.add (pct (ParamIDs::reverbSize, "Room Size", 40.0f));

    layout.add (db (ParamIDs::outputGain,    "Output",         -24.0f, 12.0f,   0.0f));

    return layout;
}
