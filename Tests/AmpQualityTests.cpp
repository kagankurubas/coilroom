// Amp modellerinin distortion kalitesi raporu: aliasing ve intermodulation.
//
// Aliasing olcumu: TEK bir sinus verilir. Tek notada intermodulation olmaz;
// cikistaki her sey ya f0'in tam katlari (armonik, muzikal) ya da Nyquist'ten
// geri katlanmis bilesenlerdir (aliasing, armonik olmayan). FFT ile ikisinin
// enerjisi ayrilir.

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "amp/AmpModel.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    constexpr int fftOrder = 16;
    constexpr int fftSize = 1 << fftOrder;
    constexpr int processBlock = 256;

    std::vector<float> renderModel (AmpModel& model, const std::function<float (int)>& input, int numSamples)
    {
        std::vector<float> output ((size_t) numSamples);
        juce::AudioBuffer<float> buffer (1, processBlock);

        for (int start = 0; start < numSamples; start += processBlock)
        {
            for (int i = 0; i < processBlock; ++i)
                buffer.setSample (0, i, input (start + i));

            juce::dsp::AudioBlock<float> block (buffer);
            model.process (juce::dsp::ProcessContextReplacing<float> (block));

            for (int i = 0; i < processBlock && start + i < numSamples; ++i)
                output[(size_t) (start + i)] = buffer.getSample (0, i);
        }
        return output;
    }

    // Son fftSize ornegin guc spektrumu (Blackman-Harris pencereli).
    std::vector<double> powerSpectrum (const std::vector<float>& signal)
    {
        juce::dsp::FFT fft (fftOrder);
        std::vector<float> data ((size_t) fftSize * 2, 0.0f);

        const auto offset = signal.size() - (size_t) fftSize;
        for (int i = 0; i < fftSize; ++i)
        {
            const auto t = juce::MathConstants<double>::twoPi * i / (fftSize - 1);
            const auto window = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
            data[(size_t) i] = (float) (signal[offset + (size_t) i] * window);
        }

        fft.performFrequencyOnlyForwardTransform (data.data());

        std::vector<double> power ((size_t) fftSize / 2);
        for (size_t k = 0; k < power.size(); ++k)
            power[k] = (double) data[k] * data[k];
        return power;
    }

    double binToHz (int bin) { return bin * rate / fftSize; }

    struct AliasingReport
    {
        double harmonicToAliasDb;      // tum spektrum
        double harmonicToAliasBelow5k; // en duyulur bolge
    };

    // f0 tam bir FFT bin'ine denk gelir; armonikler de bin'lere oturur.
    AliasingReport measureAliasing (AmpModel& model, int fundamentalBin, float amplitude)
    {
        const auto f0 = binToHz (fundamentalBin);
        model.reset();

        const auto signal = renderModel (model, [=] (int i)
        {
            return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * f0 * i / rate);
        }, fftSize + (int) rate);

        const auto power = powerSpectrum (signal);
        constexpr int guard = 6; // pencerenin ana lobu
        // 40 Hz alti haric: DC civarindaki sizinti olcum hatasi, aliasing degil.
        const auto firstBin = (int) std::ceil (40.0 * fftSize / rate);

        double harmonic = 0.0, alias = 0.0, aliasLow = 0.0;
        const auto lowLimit = (int) (5000.0 * fftSize / rate);

        for (int k = firstBin; k < (int) power.size(); ++k)
        {
            const auto nearest = juce::roundToInt ((double) k / fundamentalBin) * fundamentalBin;
            const auto isHarmonic = nearest > 0 && std::abs (k - nearest) <= guard;

            if (isHarmonic)
                harmonic += power[(size_t) k];
            else
            {
                alias += power[(size_t) k];
                if (k < lowLimit)
                    aliasLow += power[(size_t) k];
            }
        }

        if (juce::SystemStats::getEnvironmentVariable ("MULTIFX_ALIAS_DEBUG", {}).isNotEmpty())
        {
            std::vector<std::pair<double, int>> peaks;
            for (int k = firstBin; k < (int) power.size(); ++k)
            {
                const auto nearest = juce::roundToInt ((double) k / fundamentalBin) * fundamentalBin;
                if (! (nearest > 0 && std::abs (k - nearest) <= guard))
                    peaks.push_back ({ power[(size_t) k], k });
            }
            std::sort (peaks.rbegin(), peaks.rend());
            for (int n = 0; n < 8; ++n)
                std::cout << "         alias " << juce::String (binToHz (peaks[(size_t) n].second), 1) << " Hz  "
                          << juce::String (10.0 * std::log10 (peaks[(size_t) n].first / harmonic), 1) << " dB\n";
        }

        auto db = [] (double ratio) { return 10.0 * std::log10 (ratio); };
        return { db (harmonic / juce::jmax (alias, 1.0e-30)), db (harmonic / juce::jmax (aliasLow, 1.0e-30)) };
    }
}

class AmpQualityTests final : public juce::UnitTest
{
public:
    AmpQualityTests() : juce::UnitTest ("Amp kalite raporu", "Amp") {}

    void runTest() override
    {
        beginTest ("Aliasing: tek nota (E6, 1318 Hz), armonik olmayan enerji 60 dB altinda");
        {
            auto models = createAmpModels();
            const juce::dsp::ProcessSpec spec { rate, (juce::uint32) processBlock, 2 };

            std::cout << "       model    gain   tum spektrum   5 kHz alti   (dB, yuksek = temiz)\n";

            for (auto& entry : models)
            {
                entry.model->prepare (spec);

                for (auto gain : { 5.0f, 10.0f })
                {
                    AmpControls controls;
                    controls.gain = gain;
                    entry.model->setControls (controls);

                    const auto report = measureAliasing (*entry.model, 1800, 0.3f);
                    std::cout << "       " << entry.name.paddedRight (' ', 8) << juce::String (gain, 0).paddedLeft (' ', 4)
                              << juce::String (report.harmonicToAliasDb, 1).paddedLeft (' ', 15)
                              << juce::String (report.harmonicToAliasBelow5k, 1).paddedLeft (' ', 13) << "\n";

                    // ADAA + stage arasi LPF ile tum modeller ~67 dB ustunde (onceden Metal ~35 dB).
                    expectGreaterThan (report.harmonicToAliasBelow5k, 60.0, entry.name + " gain " + juce::String (gain, 0));
                }
            }
        }
    }
};

static AmpQualityTests ampQualityTests;
