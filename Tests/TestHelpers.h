#pragma once

// Birden fazla test dosyasinin kullandigi yardimcilar.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <functional>
#include <vector>

#include "chain/EffectChain.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/DriveBlock.h"
#include "blocks/FuzzBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/GateBlock.h"
#include "blocks/ModulationBlock.h"
#include "blocks/ReverbBlock.h"

namespace TestHelpers
{
    // Plugin'deki varsayilan zincir (PluginProcessor.cpp createDefaultBlocks ile ayni).
    inline EffectChain::BlockList makeDefaultBlocks()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<GateBlock>());
        blocks.push_back (std::make_unique<FuzzBlock>());
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<AmpBlock>());
        blocks.push_back (std::make_unique<CabBlock>());
        blocks.push_back (std::make_unique<EqBlock>());
        blocks.push_back (std::make_unique<ModulationBlock>());
        blocks.push_back (std::make_unique<DelayBlock>());
        blocks.push_back (std::make_unique<ReverbBlock>());
        return blocks;
    }

    // APVTS icin en kucuk AudioProcessor: parametreler plugin'deki ile ayni
    // yoldan (EffectChain::addParametersTo + attachParameters) olusur.
    struct ParameterHost final : juce::AudioProcessor
    {
        explicit ParameterHost (EffectChain& chain)
            : state (*this, nullptr, "PARAMETERS", makeLayout (chain)) // plugin ile ayni agac tipi
        {
            chain.attachParameters (state);
        }

        static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (EffectChain& chain)
        {
            juce::AudioProcessorValueTreeState::ParameterLayout layout;

            // Plugin'deki gibi bir global (hicbir bloga ait olmayan) parametre.
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { "inputGain", 1 }, "Input Gain", juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

            chain.addParametersTo (layout);
            return layout;
        }

        void set (const juce::String& id, float value)
        {
            auto* parameter = state.getParameter (id);
            jassert (parameter != nullptr);
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        }

        float get (const juce::String& id) const
        {
            return state.getRawParameterValue (id)->load();
        }

        const juce::String getName() const override { return "host"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}

        juce::AudioProcessorValueTreeState state;
    };

    //==============================================================================
    // Aliasing olcumu: TEK bir sinus verilir. Tek notada intermodulation olmaz;
    // cikistaki her sey ya f0'in tam katlari (armonik) ya da Nyquist'ten geri
    // katlanmis bilesenlerdir (aliasing). FFT ile ikisinin enerjisi ayrilir.
    namespace Aliasing
    {
        constexpr int fftOrder = 16;
        constexpr int fftSize = 1 << fftOrder;

        // 'process' mono bir block'u yerinde isler.
        using Processor = std::function<void (juce::dsp::AudioBlock<float>&)>;

        inline std::vector<float> render (const Processor& process, const std::function<float (int)>& input,
                                          int numSamples, int blockSize = 256)
        {
            std::vector<float> output ((size_t) numSamples);
            juce::AudioBuffer<float> buffer (1, blockSize);

            for (int start = 0; start < numSamples; start += blockSize)
            {
                for (int i = 0; i < blockSize; ++i)
                    buffer.setSample (0, i, input (start + i));

                juce::dsp::AudioBlock<float> block (buffer);
                process (block);

                for (int i = 0; i < blockSize && start + i < numSamples; ++i)
                    output[(size_t) (start + i)] = buffer.getSample (0, i);
            }
            return output;
        }

        // Son fftSize ornegin guc spektrumu (Blackman-Harris pencereli).
        inline std::vector<double> powerSpectrum (const std::vector<float>& signal)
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

        // Armonik enerji / armonik olmayan enerji (dB), 40 Hz - 5 kHz arasi
        // (en duyulur bolge; 40 Hz alti DC sizintisi, olcum hatasi).
        // f0 tam bir FFT bin'ine oturur: fundamentalBin * rate / fftSize.
        inline double harmonicToAliasDb (const Processor& process, double sampleRate, int fundamentalBin, float amplitude)
        {
            const auto f0 = fundamentalBin * sampleRate / fftSize;
            const auto signal = render (process, [=] (int i)
            {
                return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * f0 * i / sampleRate);
            }, fftSize + (int) sampleRate);

            const auto power = powerSpectrum (signal);
            constexpr int guard = 6; // pencerenin ana lobu
            const auto firstBin = (int) std::ceil (40.0 * fftSize / sampleRate);
            const auto lastBin  = (int) (5000.0 * fftSize / sampleRate);

            double harmonic = 0.0, alias = 0.0;
            for (int k = firstBin; k < (int) power.size(); ++k)
            {
                const auto nearest = juce::roundToInt ((double) k / fundamentalBin) * fundamentalBin;
                if (nearest > 0 && std::abs (k - nearest) <= guard)
                    harmonic += power[(size_t) k];
                else if (k < lastBin)
                    alias += power[(size_t) k];
            }

            return 10.0 * std::log10 (harmonic / juce::jmax (alias, 1.0e-30));
        }
    }
}
