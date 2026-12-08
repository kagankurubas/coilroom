#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

// Secili blogun parametrelerini otomatik olarak kontrol'e cevirir:
//   AudioParameterChoice -> ComboBox,  AudioParameterBool -> ToggleButton,
//   digerleri -> rotary knob.
// Blogun parametreleri "<blockId>_" onekiyle bulunur ("_enabled" haric; o
// zincir kutucugunda). Yeni bloklar boylece ek UI kodu olmadan gorunur.
//
// Blok bir parametreyi secili tipte kullanmiyorsa (EffectBlock::isParameterRelevant,
// or. Mod=Rotary iken Rate/Mix) kontrol soluk ve devre disi gosterilir; 5 Hz
// timer tip degisimini izler.
class BlockParameterPanel final : public juce::Component,
                                  private juce::Timer
{
public:
    // extraComponent: parametreyle ifade edilemeyen bir kontrol (or. IR dosya
    // secici). Verilirse satirin basina, extraWidth genisliginde yerlesir.
    BlockParameterPanel (MultiFxProcessor&, int blockIndex,
                         std::unique_ptr<juce::Component> extraComponent = nullptr,
                         const juce::String& extraLabel = {}, int extraWidth = 0);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Control
    {
        std::unique_ptr<juce::Component> component;
        std::unique_ptr<juce::Label> label;
        int width = 0;
        juce::String parameterId; // ozel bilesende bos
    };

    void timerCallback() override;

    void addControlFor (juce::RangedAudioParameter&, const juce::String& blockName,
                        juce::AudioProcessorValueTreeState&);

    const EffectBlock& block;
    juce::String title;
    std::vector<Control> controls;

    // Attachment'lar kontrol'lerden SONRA: once onlar yok edilmeli.
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>>   sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>>   buttonAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlockParameterPanel)
};
