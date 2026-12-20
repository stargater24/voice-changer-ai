#pragma once

#include "Parameters.h"

#include <utility>
#include <vector>

/**
    Built-in presets. Each one starts from the defaults (everything neutral)
    and changes only the listed values. "Polish" presets clean up a natural
    voice; "Character" presets are for fun.
*/
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& getPresets()
{
    using namespace ParamIDs;

    static const std::vector<Preset> presets
    {
        { "Natural (all off)", {} },

        { "Polish: Stream Ready",
          { { gateThreshold, -50.0f }, { lowCut, 90.0f },
            { warmth, 2.0f }, { presence, 3.0f }, { air, 2.0f },
            { compThreshold, -22.0f }, { compRatio, 3.0f }, { makeup, 5.0f } } },

        { "Polish: Deep Broadcast",
          { { gateThreshold, -50.0f }, { lowCut, 70.0f },
            { warmth, 4.0f }, { presence, 2.0f }, { air, 1.0f },
            { compThreshold, -24.0f }, { compRatio, 4.0f }, { makeup, 6.0f },
            { pitch, -1.0f }, { formant, -1.5f } } },

        { "Polish: Bright & Clear",
          { { gateThreshold, -50.0f }, { lowCut, 120.0f },
            { warmth, -1.0f }, { presence, 4.0f }, { air, 4.0f },
            { compThreshold, -20.0f }, { compRatio, 3.0f }, { makeup, 4.0f } } },

        { "Character: Giant",
          { { gateThreshold, -50.0f }, { lowCut, 40.0f }, { warmth, 3.0f },
            { compThreshold, -20.0f }, { compRatio, 3.0f }, { makeup, 4.0f },
            { pitch, -7.0f }, { formant, -5.0f },
            { reverbMix, 25.0f }, { reverbSize, 70.0f } } },

        { "Character: Tiny Critter",
          { { gateThreshold, -50.0f }, { lowCut, 150.0f }, { presence, 2.0f },
            { compThreshold, -20.0f }, { compRatio, 3.0f }, { makeup, 4.0f },
            { pitch, 7.0f }, { formant, 5.0f } } },

        { "Character: Arena Announcer",
          { { gateThreshold, -50.0f }, { lowCut, 80.0f },
            { warmth, 3.0f }, { presence, 4.0f },
            { compThreshold, -26.0f }, { compRatio, 5.0f }, { makeup, 7.0f },
            { pitch, -2.0f }, { formant, -2.0f },
            { reverbMix, 35.0f }, { reverbSize, 85.0f } } },
    };

    return presets;
}

/** Sets every parameter to its default, then applies the preset's values. */
inline void applyPreset (juce::AudioProcessorValueTreeState& state, const Preset& preset)
{
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [id, value] : preset.values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}
