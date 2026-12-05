#pragma once

#include "chain/EffectBlock.h"

// Henuz DSP'si yazilmamis bloklar icin yer tutucu: sinyale dokunmaz.
// Gercek blok yazildiginda (or. GateBlock) ayni ID ile bunun yerine gecer.
class PassThroughBlock final : public EffectBlock
{
public:
    using EffectBlock::EffectBlock;

    void prepare (const juce::dsp::ProcessSpec&) override {}
    void reset() noexcept override {}
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override {}
};
