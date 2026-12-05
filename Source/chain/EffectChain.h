#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <memory>
#include <vector>

#include "chain/ChainOrder.h"
#include "chain/EffectBlock.h"
#include "chain/TransitionFader.h"

// Sabit bir blok setini, degistirilebilir bir sirada calistirir.
//
//  - Blok seti constructor'da belirlenir ve bir daha degismez (host parametreleri
//    plugin yuklenirken sabit olmak zorunda).
//  - Her blok icin "<id>_enabled" parametresi eklenir; acma/kapama ~10 ms
//    crossfade ile yapilir. Tamamen kapali blok hic islenmez (CPU tasarrufu).
//  - Sira GUI'den requestOrder() ile istenir (lock-free). Audio thread sirayi
//    TransitionFader ile kisip-degistirip-acarak uygular.
//  - Host prepareToPlay'de bildirdiginden buyuk block gonderirse, zincir onu
//    maxBlockSize'lik parcalara bolerek isler (scratch buffer'lar tasmaz).
class EffectChain
{
public:
    using BlockList = std::vector<std::unique_ptr<EffectBlock>>;

    explicit EffectChain (BlockList blocksToUse);

    int getNumBlocks() const noexcept { return (int) slots.size(); }
    const EffectBlock& getBlock (int index) const noexcept { return *slots[(size_t) index].block; }
    EffectBlock& getBlock (int index) noexcept             { return *slots[(size_t) index].block; }
    juce::StringArray getBlockIds() const;

    static juce::ParameterID enabledParameterId (const EffectBlock&);

    //==============================================================================
    // Kurulum (message thread, constructor sirasinda)
    void addParametersTo (juce::AudioProcessorValueTreeState::ParameterLayout&) const;
    void attachParameters (juce::AudioProcessorValueTreeState&);

    // APVTS olmadan (or. testlerde) on/off bayragini baglamak icin. nullptr = hep acik.
    void bindEnabledFlag (int blockIndex, const std::atomic<float>* flag) noexcept;

    //==============================================================================
    // Audio thread durmusken.
    void prepare (double sampleRate, int maxBlockSize);

    // Audio thread. Giris kanal 0'da (mono); cikis buffer'in ilk 2 kanalina yazilir.
    void process (juce::AudioBuffer<float>& buffer) noexcept;

    //==============================================================================
    // Herhangi bir thread. Sadece bir atomic store/load.
    void requestOrder (const ChainOrder& newOrder) noexcept;
    ChainOrder getRequestedOrder() const noexcept;

private:
    struct Slot
    {
        std::unique_ptr<EffectBlock> block;
        const std::atomic<float>* enabledFlag = nullptr;

        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mix { 1.0f };
        bool fullyBypassed = false;

        juce::AudioBuffer<float> dryBuffer; // crossfade icin islenmemis sinyal
        std::vector<float> mixRamp;

        bool isEnabled() const noexcept;
        void prepare (const juce::dsp::ProcessSpec&);
        void process (const juce::dsp::AudioBlock<float>& audio) noexcept;
    };

    void processChunk (const juce::dsp::AudioBlock<float>& chunk) noexcept;
    void updateOrder() noexcept;

    std::vector<Slot> slots;
    int maxChunkSize = 0;

    static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> requestedOrder { 0 };

    // Sadece audio thread'e ait:
    std::uint64_t activePacked = 0;
    ChainOrder activeOrder;
    TransitionFader orderFader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectChain)
};
