#include "preset/FactoryPresets.h"

#include "preset/ChainState.h"

namespace
{
    // Amp model index'leri (createAmpModels sirasi): 0 Clean, 1 Blues, 2 Crunch, 3 Metal.
    // Fuzz tipleri: 0 Face, 1 Muff.
    // Drive tipleri: 0 Overdrive, 1 Distortion, 2 Boost. Reverb: 0 Room, 1 Hall, 2 Vintage.
    // Cab modelleri (CabModels): 0 1x12 SM57, 1 1x12 Ribbon, 2 1x12 Mix, 3 4x12 Grit.
    // Kullanicinin dinleyip sectigi eslesme: Clean -> Mix, Blues/Crunch -> SM57, Metal -> Mix.
    std::vector<FactoryPresets::Definition> makeDefinitions()
    {
        return {
            { "Clean - Sparkle",
              { "gate", "amp", "cab", "delay", "reverb" },
              { { "gate_threshold", -70.0f },
                { "amp_model", 0.0f }, { "cab_model", 2.0f }, { "amp_gain", 3.0f }, { "amp_treble", 6.5f },
                { "delay_time", 380.0f }, { "delay_feedback", 25.0f }, { "delay_mix", 18.0f },
                { "reverb_type", 1.0f }, { "reverb_decay", 2.8f }, { "reverb_mix", 25.0f } } },

            { "Clean - Rotary",
              { "gate", "amp", "cab", "mod", "reverb" },
              { { "gate_threshold", -70.0f },
                { "amp_model", 0.0f }, { "cab_model", 2.0f }, { "amp_gain", 3.5f }, { "amp_bass", 4.5f },
                { "mod_speed", 0.0f }, { "mod_depth", 80.0f },
                { "reverb_type", 0.0f }, { "reverb_decay", 1.4f }, { "reverb_mix", 20.0f } } },

            { "Blues - Edge of Breakup",
              { "gate", "drive", "amp", "cab", "reverb" },
              { { "gate_threshold", -65.0f },
                { "drive_type", 0.0f }, { "drive_gain", 3.0f }, { "drive_tone", 5.0f }, { "drive_level", 6.0f },
                { "amp_model", 1.0f }, { "cab_model", 0.0f }, { "amp_gain", 5.5f }, { "amp_mid", 6.0f }, { "amp_treble", 5.5f },
                { "reverb_type", 0.0f }, { "reverb_decay", 1.2f }, { "reverb_mix", 20.0f } } },

            // Amp'in onunde hafif Overdrive: basi clipping'e sokmaz, ses sikilasir. Onsuz
            // (sadece amp) DI ile spektral merkez 440 Hz'di (camurlu), boyle ~710 Hz.
            { "Crunch - Classic Rock",
              { "gate", "drive", "amp", "cab", "delay", "reverb" },
              { { "gate_threshold", -60.0f },
                { "drive_type", 0.0f }, { "drive_gain", 2.0f }, { "drive_level", 6.0f },
                { "amp_model", 2.0f }, { "cab_model", 0.0f }, { "amp_gain", 5.5f }, { "amp_bass", 5.5f }, { "amp_mid", 6.5f }, { "amp_treble", 6.0f },
                { "delay_time", 320.0f }, { "delay_feedback", 20.0f }, { "delay_mix", 12.0f },
                { "reverb_type", 0.0f }, { "reverb_decay", 1.0f }, { "reverb_mix", 15.0f } } },

            // Master 3.3: delay + reverb kuru sesin ustune biner; master 5'te gercek bir DI
            // (tepe -0.3 dBFS) ile cikis +0.8 dBFS'e cikip limiter'i surekli calistiriyordu
            // (bend'lerde citirti).
            { "Crunch - Vintage Lead",
              { "gate", "drive", "amp", "cab", "delay", "reverb" },
              { { "gate_threshold", -60.0f },
                { "drive_type", 0.0f }, { "drive_gain", 4.0f }, { "drive_level", 6.0f },
                { "amp_model", 2.0f }, { "cab_model", 0.0f }, { "amp_gain", 7.5f }, { "amp_mid", 6.5f }, { "amp_master", 3.3f },
                { "delay_time", 480.0f }, { "delay_feedback", 35.0f }, { "delay_mix", 25.0f },
                { "reverb_type", 2.0f }, { "reverb_decay", 3.5f }, { "reverb_mix", 30.0f } } },

            { "Metal - Tight Rhythm",
              { "gate", "drive", "amp", "cab", "eq", "reverb" },
              { { "gate_threshold", -55.0f },
                // TS ile "sikilastirma": dusuk gain, yuksek level.
                { "drive_type", 0.0f }, { "drive_gain", 1.0f }, { "drive_tone", 6.0f }, { "drive_level", 7.0f },
                { "amp_model", 3.0f }, { "cab_model", 2.0f }, { "amp_gain", 7.0f }, { "amp_bass", 6.0f }, { "amp_mid", 4.0f }, { "amp_treble", 6.0f },
                { "eq_lowcut", 80.0f }, { "eq_mid_freq", 500.0f }, { "eq_mid_gain", -3.0f }, { "eq_highcut", 8000.0f },
                { "reverb_type", 0.0f }, { "reverb_decay", 0.8f }, { "reverb_mix", 10.0f } } },

            // Yeni factory preset'ler SONA: MIDI Program Change numaralari kaymasin.
            { "Clean - Chorus",
              { "gate", "amp", "cab", "mod", "delay", "reverb" },
              { { "gate_threshold", -70.0f },
                { "amp_model", 0.0f }, { "cab_model", 2.0f }, { "amp_gain", 3.0f }, { "amp_treble", 6.0f },
                { "mod_type", 1.0f }, { "mod_rate", 0.8f }, { "mod_depth", 60.0f }, { "mod_mix", 50.0f },
                { "delay_time", 420.0f }, { "delay_feedback", 20.0f }, { "delay_mix", 12.0f },
                { "reverb_type", 1.0f }, { "reverb_decay", 2.2f }, { "reverb_mix", 20.0f } } },

            // Fuzz klasik olarak temiz ya da hafif kirli bir amp'e girer: distortion'u pedal yapar.
            // Level: DI ile olculen seviye diger preset'lerle ayni bantta olsun diye (Muff'in
            // orta cukuru algilanan sesi dusurur; Level 5'te ~6 dB kisik kaliyordu).
            { "Fuzz - Thick Lead",
              { "gate", "fuzz", "amp", "cab", "delay", "reverb" },
              { { "gate_threshold", -60.0f },
                { "fuzz_type", 1.0f }, { "fuzz_gain", 7.0f }, { "fuzz_tone", 6.0f }, { "fuzz_level", 7.0f },
                { "amp_model", 0.0f }, { "cab_model", 2.0f }, { "amp_gain", 4.0f }, { "amp_mid", 6.0f },
                { "delay_time", 450.0f }, { "delay_feedback", 30.0f }, { "delay_mix", 15.0f },
                { "reverb_type", 1.0f }, { "reverb_decay", 2.5f }, { "reverb_mix", 18.0f } } },

            { "Fuzz - Vintage",
              { "gate", "fuzz", "amp", "cab", "reverb" },
              { { "gate_threshold", -65.0f },
                { "fuzz_type", 0.0f }, { "fuzz_gain", 6.5f }, { "fuzz_tone", 5.5f }, { "fuzz_level", 6.0f },
                { "amp_model", 1.0f }, { "cab_model", 0.0f }, { "amp_gain", 4.0f }, { "amp_treble", 5.5f },
                { "reverb_type", 2.0f }, { "reverb_decay", 1.6f }, { "reverb_mix", 15.0f } } },
        };
    }
}

const std::vector<FactoryPresets::Definition>& FactoryPresets::getAll()
{
    static const auto definitions = makeDefinitions();
    return definitions;
}

juce::ValueTree FactoryPresets::build (const Definition& definition,
                                       const juce::AudioProcessorValueTreeState& parameters,
                                       const EffectChain& chain)
{
    juce::ValueTree state (parameters.state.getType());

    for (auto* parameter : parameters.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr || ChainState::isGlobalParameter (ranged->getParameterID(), chain))
            continue;

        const auto id = ranged->getParameterID();
        auto value = ranged->convertFrom0to1 (ranged->getDefaultValue());

        if (id.endsWith ("_enabled"))
            value = definition.enabledBlocks.contains (id.upToLastOccurrenceOf ("_enabled", false, false)) ? 1.0f : 0.0f;

        for (const auto& [overrideId, overrideValue] : definition.values)
            if (overrideId == id)
                value = ranged->convertFrom0to1 (ranged->convertTo0to1 (overrideValue)); // aralik/adim'a oturt

        juce::ValueTree param ("PARAM");
        param.setProperty ("id", id, nullptr);
        param.setProperty ("value", value, nullptr);
        state.appendChild (param, nullptr);
    }

    state.setProperty ("chainOrder", ChainOrder::identity (chain.getNumBlocks()).toString (chain.getBlockIds()), nullptr);
    return state;
}
