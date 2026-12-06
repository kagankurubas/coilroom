// Amp modellerinin distortion kalitesi: aliasing (bkz. TestHelpers::Aliasing).

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "amp/AmpModel.h"

#include <iostream>

class AmpQualityTests final : public juce::UnitTest
{
public:
    AmpQualityTests() : juce::UnitTest ("Amp kalite raporu", "Amp") {}

    void runTest() override
    {
        constexpr double rate = 48000.0;

        beginTest ("Aliasing: tek nota (E6, 1318 Hz), armonik olmayan enerji 60 dB altinda");
        {
            auto models = createAmpModels();
            const juce::dsp::ProcessSpec spec { rate, 256, 2 };

            std::cout << "       model    gain   armonik / aliasing (5 kHz alti, dB, yuksek = temiz)\n";

            for (auto& entry : models)
            {
                auto& model = *entry.model;
                model.prepare (spec);

                for (auto gain : { 5.0f, 10.0f })
                {
                    AmpControls controls;
                    controls.gain = gain;
                    model.setControls (controls);
                    model.reset();

                    const auto db = TestHelpers::Aliasing::harmonicToAliasDb ([&] (juce::dsp::AudioBlock<float>& block)
                    {
                        model.process (juce::dsp::ProcessContextReplacing<float> (block));
                    }, rate, 1800, 0.3f);

                    std::cout << "       " << entry.name.paddedRight (' ', 8) << juce::String (gain, 0).paddedLeft (' ', 4)
                              << juce::String (db, 1).paddedLeft (' ', 15) << "\n";

                    // ADAA + stage arasi LPF ile tum modeller ~67 dB ustunde (onceden Metal ~35 dB).
                    expectGreaterThan (db, 60.0, entry.name + " gain " + juce::String (gain, 0));
                }
            }
        }
    }
};

static AmpQualityTests ampQualityTests;
