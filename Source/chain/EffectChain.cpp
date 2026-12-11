#include "chain/EffectChain.h"

namespace
{
    constexpr double bypassFadeSeconds = 0.01;
    constexpr int numChainChannels = 2;
}

EffectChain::EffectChain (BlockList blocksToUse)
{
    jassert (! blocksToUse.empty() && (int) blocksToUse.size() <= ChainOrder::maxBlocks);

    slots.reserve (blocksToUse.size());
    for (auto& block : blocksToUse)
    {
        jassert (block != nullptr);
        slots.push_back ({});
        slots.back().block = std::move (block);
    }

    requestedOrder.store (ChainOrder::identity (getNumBlocks()).pack());
}

juce::StringArray EffectChain::getBlockIds() const
{
    juce::StringArray ids;
    for (const auto& slot : slots)
        ids.add (slot.block->getId());
    return ids;
}

juce::ParameterID EffectChain::enabledParameterId (const EffectBlock& block)
{
    return block.makeParameterId ("enabled");
}

//==============================================================================
void EffectChain::addParametersTo (juce::AudioProcessorValueTreeState::ParameterLayout& layout) const
{
    for (const auto& slot : slots)
    {
        auto& block = *slot.block;

        // Grup: host'ta parametreler blok blok listelenir ("Delay | Delay On").
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (block.getId(), block.getName(), " | ");
        group->addChild (std::make_unique<juce::AudioParameterBool> (enabledParameterId (block),
                                                                     block.getName() + " On", block.isOnByDefault()));
        block.addParameters (*group);
        layout.add (std::move (group));
    }
}

void EffectChain::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < getNumBlocks(); ++i)
    {
        auto& slot = slots[(size_t) i];
        bindEnabledFlag (i, state.getRawParameterValue (enabledParameterId (*slot.block).getParamID()));
        slot.block->attachParameters (state);
    }
}

void EffectChain::bindEnabledFlag (int blockIndex, const std::atomic<float>* flag) noexcept
{
    jassert (juce::isPositiveAndBelow (blockIndex, getNumBlocks()));
    slots[(size_t) blockIndex].enabledFlag = flag;
}

//==============================================================================
void EffectChain::prepare (double sampleRate, int maxBlockSize)
{
    maxChunkSize = juce::jmax (1, maxBlockSize);

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxChunkSize, (juce::uint32) numChainChannels };

    for (auto& slot : slots)
        slot.prepare (spec);

    // Henuz ses akmiyor: istenen sirayi fade'siz dogrudan uygula.
    activePacked = requestedOrder.load();
    activeOrder  = ChainOrder::unpack (activePacked, getNumBlocks());
    orderFader.prepare (sampleRate, maxChunkSize);
}

void EffectChain::process (juce::AudioBuffer<float>& buffer) noexcept
{
    const auto numChannels = juce::jmin (buffer.getNumChannels(), numChainChannels);
    const auto numSamples  = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    jassert (maxChunkSize > 0); // prepare() cagrilmadan process edilmemeli
    if (maxChunkSize == 0)
        return;

    const auto whole = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numChannels);

    for (int offset = 0; offset < numSamples; offset += maxChunkSize)
    {
        const auto length = juce::jmin (maxChunkSize, numSamples - offset);
        processChunk (whole.getSubBlock ((size_t) offset, (size_t) length));
    }
}

void EffectChain::processChunk (const juce::dsp::AudioBlock<float>& chunk) noexcept
{
    updateOrder();

    const auto availableChannels = chunk.getNumChannels();
    size_t activeChannels = 1;

    auto copyMonoToStereo = [&]
    {
        chunk.getSingleChannelBlock (1).copyFrom (chunk.getSingleChannelBlock (0));
        activeChannels = 2;
    };

    for (int position = 0; position < activeOrder.size(); ++position)
    {
        auto& slot = slots[(size_t) activeOrder[position]];

        if (activeChannels == 1 && availableChannels > 1 && slot.block->producesStereo())
            copyMonoToStereo();

        slot.process (chunk.getSubsetChannelBlock (0, activeChannels));
    }

    if (activeChannels == 1 && availableChannels > 1)
        copyMonoToStereo();

    orderFader.apply (chunk);
}

void EffectChain::updateOrder() noexcept
{
    const auto requested = requestedOrder.load (std::memory_order_relaxed);

    if (requested == activePacked)
    {
        // Istek geri alindiysa (A -> B -> A) fade-out'ta takili kalma.
        orderFader.beginFadeIn();
        return;
    }

    if (! orderFader.isSilent())
    {
        orderFader.beginFadeOut();
        return;
    }

    // Sessizken degistir. Bloklarin ic state'i eski siraya gore olustugu icin
    // (or. stereo/mono gecisi) temizliyoruz; delay/reverb kuyrugu burada kesilir.
    activePacked = requested;
    activeOrder  = ChainOrder::unpack (requested, getNumBlocks());

    for (auto& slot : slots)
        slot.block->reset();

    orderFader.beginFadeIn();
}

//==============================================================================
void EffectChain::requestOrder (const ChainOrder& newOrder) noexcept
{
    jassert (newOrder.size() == getNumBlocks() && newOrder.isValid());

    if (newOrder.size() == getNumBlocks() && newOrder.isValid())
        requestedOrder.store (newOrder.pack(), std::memory_order_relaxed);
}

ChainOrder EffectChain::getRequestedOrder() const noexcept
{
    return ChainOrder::unpack (requestedOrder.load (std::memory_order_relaxed), getNumBlocks());
}

//==============================================================================
bool EffectChain::Slot::isEnabled() const noexcept
{
    return enabledFlag == nullptr || enabledFlag->load (std::memory_order_relaxed) >= 0.5f;
}

void EffectChain::Slot::prepare (const juce::dsp::ProcessSpec& spec)
{
    block->setEnabled (isEnabled());
    block->prepare (spec);
    block->reset();

    dryBuffer.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
    mixRamp.assign (spec.maximumBlockSize, 0.0f);

    const auto enabled = isEnabled();
    mix.reset (spec.sampleRate, bypassFadeSeconds);
    mix.setCurrentAndTargetValue (enabled ? 1.0f : 0.0f);
    fullyBypassed = ! enabled;
}

void EffectChain::Slot::process (const juce::dsp::AudioBlock<float>& audio) noexcept
{
    if (block->handlesOwnBypass())
    {
        block->setEnabled (isEnabled());
        auto ioBlock = audio;
        block->process (juce::dsp::ProcessContextReplacing<float> (ioBlock));
        return;
    }

    mix.setTargetValue (isEnabled() ? 1.0f : 0.0f);

    if (! mix.isSmoothing() && mix.getCurrentValue() <= 0.0f)
    {
        fullyBypassed = true; // tamamen kapali: hic isleme
        return;
    }

    if (fullyBypassed)
    {
        // Kapaliyken state eskidi; acilirken eski kuyruk/filtre gecmisi duyulmasin.
        block->reset();
        fullyBypassed = false;
    }

    auto ioBlock = audio;
    const juce::dsp::ProcessContextReplacing<float> context (ioBlock);

    if (! mix.isSmoothing())
    {
        block->process (context); // tamamen acik: dry kopyaya gerek yok
        return;
    }

    // Crossfade: out = dry + mix * (wet - dry)
    const auto numSamples  = audio.getNumSamples();
    const auto numChannels = audio.getNumChannels();
    jassert (numSamples <= mixRamp.size() && (int) numChannels <= dryBuffer.getNumChannels());

    const auto dry = juce::dsp::AudioBlock<float> (dryBuffer)
                         .getSubsetChannelBlock (0, numChannels)
                         .getSubBlock (0, numSamples);
    dry.copyFrom (audio);

    block->process (context);

    for (size_t i = 0; i < numSamples; ++i)
        mixRamp[i] = mix.getNextValue();

    for (size_t channel = 0; channel < numChannels; ++channel)
    {
        auto* wet = audio.getChannelPointer (channel);
        const auto* dryData = dry.getChannelPointer (channel);

        for (size_t i = 0; i < numSamples; ++i)
            wet[i] = dryData[i] + mixRamp[i] * (wet[i] - dryData[i]);
    }
}
