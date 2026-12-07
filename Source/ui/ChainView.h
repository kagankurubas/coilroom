#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

// Zincirdeki tek bir blogun kutucugu: isim + on/off dugmesi. Govdesinden
// suruklenerek zincirde yeri degistirilir.
class BlockTile final : public juce::Component,
                        private juce::Value::Listener
{
public:
    BlockTile (int blockIndex, const juce::String& name,
               juce::AudioProcessorValueTreeState& state, const juce::String& enabledParameterId);
    ~BlockTile() override;

    int getBlockIndex() const noexcept { return blockIndex; }

    void setSelected (bool shouldBeSelected);
    std::function<void()> onClick; // surukleme olmadan tiklaninca

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void valueChanged (juce::Value&) override { repaint(); }

    const int blockIndex;
    const juce::String name;
    bool selected = false;

    juce::ToggleButton powerButton { "On" };
    juce::AudioProcessorValueTreeState::ButtonAttachment powerAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlockTile)
};

//==============================================================================
// Bloklari zincir sirasinda soldan saga dizer; surukle-birak ile sirayi
// degistirir. Ust bilesende bir juce::DragAndDropContainer olmali (editor).
class ChainView final : public juce::Component,
                        public juce::DragAndDropTarget,
                        private juce::ChangeListener
{
public:
    explicit ChainView (MultiFxProcessor&);
    ~ChainView() override;

    void setSelectedBlock (int blockIndex);
    std::function<void (int blockIndex)> onBlockSelected;

    // Secili blogun cercevesini gizler/gosterir; secim korunur
    // (Tuner acikken blok paneli gorunmedigi icin cerceve gizlenir).
    void setSelectionVisible (bool shouldBeVisible);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    juce::Rectangle<int> tileBounds (int position) const;
    int insertionIndexAt (int x) const; // 0..size: hangi iki blogun arasina
    int gapCentreX (int insertionIndex) const;

    MultiFxProcessor& processor;
    std::vector<std::unique_ptr<BlockTile>> tiles; // blok index'ine gore
    ChainOrder displayedOrder;
    int dropInsertionIndex = -1;
    int selectedBlock = -1;
    bool selectionVisible = true;

    void updateTileSelection();

    static constexpr int gap = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainView)
};
