#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

// Zincirdeki tek bir blok: metal bir pedal. Ustte acik/kapali kutucugu ve
// isim, iki kucuk knob (blogun en cok kullanilan iki ayari, bkz.
// Theme::pedalKnobSuffixes), blok ikonu ve basma anahtari (blogu acar/kapatir).
// Govdesine tiklamak blogun panelini acar; govdesinden suruklemek zincirdeki
// yerini degistirir.
class BlockTile final : public juce::Component,
                        public juce::SettableTooltipClient,
                        private juce::Value::Listener,
                        private juce::Timer
{
public:
    BlockTile (int blockIndex, const EffectBlock&, juce::AudioProcessorValueTreeState&,
               const juce::String& enabledParameterId);
    ~BlockTile() override;

    // Pedal govdesinin cevresinde golge ve secim isigi icin birakilan pay.
    static constexpr int margin = 8;
    static constexpr int pedalHeight = 134; // genislik: PedalLayout (pedal sayisina gore)

    int getBlockIndex() const noexcept { return blockIndex; }

    void setSelected (bool shouldBeSelected);
    std::function<void()> onClick; // surukleme olmadan govdeye tiklaninca

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    // Pedalin kucuk kare onay kutusu.
    struct Checkbox final : public juce::ToggleButton
    {
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    void valueChanged (juce::Value&) override;
    void timerCallback() override; // kucuk knob'larin gecerliligi (bkz. isParameterRelevant)

    juce::Rectangle<float> pedalBounds() const;
    juce::Rectangle<float> footswitchBounds() const;

    const int blockIndex;
    const EffectBlock& block;
    const juce::String name;
    bool selected = false;
    bool footswitchDown = false;

    Checkbox powerButton;
    juce::AudioProcessorValueTreeState::ButtonAttachment powerAttachment;

    struct MiniKnob
    {
        juce::Slider slider;
        juce::String parameterId;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::array<MiniKnob, 2> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlockTile)
};

//==============================================================================
// Pedallari zincir sirasinda soldan saga dizer; surukle-birak ile sirayi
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

    // Pedal bilesenleri (golge paylariyla) esit araliklarla dizilir.
    juce::Rectangle<int> tileBounds (int position) const;
    juce::Rectangle<int> pedalBounds (int position) const; // paysiz govde
    int insertionIndexAt (int x) const; // 0..size: hangi iki blogun arasina
    int gapCentreX (int insertionIndex) const;

    MultiFxProcessor& processor;
    std::vector<std::unique_ptr<BlockTile>> tiles; // blok index'ine gore
    ChainOrder displayedOrder;
    int dropInsertionIndex = -1;
    int selectedBlock = -1;
    bool selectionVisible = true;

    void updateTileSelection();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainView)
};
