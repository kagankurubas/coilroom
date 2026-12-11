#include "ui/ChainView.h"
#include "ui/PedalLayout.h"
#include "Utf8.h"

#include "ui/CoilroomLookAndFeel.h"
#include "ui/Theme.h"

BlockTile::BlockTile (int index, const EffectBlock& blockToShow,
                      juce::AudioProcessorValueTreeState& state, const juce::String& enabledParameterId)
    : blockIndex (index),
      block (blockToShow),
      name (blockToShow.getName()),
      powerAttachment (state, enabledParameterId, powerButton)
{
    powerButton.setTooltip (utf8 ("Aç / kapat"));
    powerButton.setWantsKeyboardFocus (false);
    addAndMakeVisible (powerButton);

    // Pedaldaki iki kucuk knob, blogun en cok kullanilan iki ayarina bagli.
    const auto suffixes = Theme::pedalKnobSuffixes (block.getId());
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        if ((int) i >= suffixes.size())
            break;

        auto& knob = knobs[i];
        const auto id = block.getId() + "_" + suffixes[(int) i];
        auto* parameter = state.getParameter (id);
        if (parameter == nullptr)
            continue;

        knob.parameterId = id;
        knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        knob.slider.getProperties().set ("mini", true);
        knob.slider.setPopupDisplayEnabled (true, false, nullptr);
        knob.slider.setTooltip (parameter->getName (64));
        knob.slider.setWantsKeyboardFocus (false);
        CoilroomLookAndFeel::setUpRotary (knob.slider);
        knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, knob.slider);
        addAndMakeVisible (knob.slider);
    }

    // Ac/kapa degisince (tiklama, basma anahtari veya host automation) pedal solar.
    powerButton.getToggleStateValue().addListener (this);
    valueChanged (powerButton.getToggleStateValue());

    setTooltip (utf8 ("Ayarları için tıklayın, sıralamak için sürükleyin"));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);

    timerCallback();
    startTimerHz (5);
}

BlockTile::~BlockTile()
{
    powerButton.getToggleStateValue().removeListener (this);
}

void BlockTile::valueChanged (juce::Value&)
{
    setAlpha (powerButton.getToggleState() ? 1.0f : 0.55f);
    repaint();
}

void BlockTile::timerCallback()
{
    for (auto& knob : knobs)
        if (knob.parameterId.isNotEmpty())
        {
            const auto relevant = block.isParameterRelevant (knob.parameterId);
            if (knob.slider.isEnabled() != relevant)
            {
                knob.slider.setEnabled (relevant);
                knob.slider.setAlpha (relevant ? 1.0f : 0.4f);
            }
        }
}

juce::Rectangle<float> BlockTile::pedalBounds() const
{
    return getLocalBounds().reduced (margin).toFloat();
}

juce::Rectangle<float> BlockTile::footswitchBounds() const
{
    const auto pedal = pedalBounds();
    return juce::Rectangle<float> (26.0f, 26.0f).withCentre ({ pedal.getCentreX(), pedal.getBottom() - 9.0f - 13.0f });
}

void BlockTile::paint (juce::Graphics& g)
{
    const auto style = Theme::blockStyle (block.getId());
    const auto pedal = pedalBounds();
    constexpr float corner = 9.0f;

    juce::Path body;
    body.addRoundedRectangle (pedal, corner);

    // Golge ve secim isigi.
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 6 }).drawForPath (g, body);
    if (selected)
        juce::DropShadow (Theme::Colours::selected.withAlpha (0.55f), 16, {}).drawForPath (g, body);

    // Boyali metal govde: renk, ustte parlama, asagi dogru koyulasma, firca izi.
    g.setColour (style.body);
    g.fillPath (body);

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (body);

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), 0.0f, pedal.getY(),
                                                 juce::Colours::black.withAlpha (0.35f), 0.0f, pedal.getBottom(), false));
        g.fillPath (body);

        juce::ColourGradient shine (juce::Colours::white.withAlpha (0.22f), pedal.getX() + pedal.getWidth() * 0.3f, pedal.getY(),
                                    juce::Colours::transparentWhite, pedal.getX() + pedal.getWidth() * 0.3f + pedal.getWidth() * 0.75f,
                                    pedal.getY(), true);
        g.setGradientFill (shine);
        g.fillRect (pedal.withHeight (pedal.getHeight() * 0.6f));

        Theme::fillTexture (g, pedal, Theme::Texture::brush, 0.3f);

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawHorizontalLine ((int) pedal.getY() + 1, pedal.getX() + corner, pedal.getRight() - corner);
    }

    g.setColour (selected ? Theme::Colours::selected : juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (pedal.reduced (selected ? 1.0f : 0.5f), corner, selected ? 2.0f : 1.0f);

    // Isim (onay kutusunun yaninda).
    const auto nameArea = juce::Rectangle<float> (pedal.getX() + 24.0f, pedal.getY() + 6.0f, pedal.getWidth() - 26.0f, 18.0f);
    auto nameFont = Theme::serif (13.5f);
    if (const auto w = juce::GlyphArrangement::getStringWidth (nameFont, name); w > nameArea.getWidth())
        nameFont = Theme::serif (juce::jmax (9.5f, 13.5f * nameArea.getWidth() / w)); // dar pedal (9+ blok)
    g.setFont (nameFont);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawText (name, nameArea.translated (0.0f, 1.0f), juce::Justification::centredLeft, false);
    g.setColour (style.ink);
    g.drawText (name, nameArea, juce::Justification::centredLeft, false);

    // Ikon.
    const auto iconArea = juce::Rectangle<float> (40.0f, 26.0f).withCentre ({ pedal.getCentreX(), pedal.getY() + 71.0f });
    Theme::drawBlockIcon (g, block.getId(), iconArea, style.ink.withAlpha (0.9f));

    // Basma anahtari (krom).
    const auto foot = footswitchBounds();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (foot.expanded (3.0f));
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 4, { 0, 3 }).drawForPath (g, [&] { juce::Path p; p.addEllipse (foot); return p; }());
    juce::ColourGradient chrome (juce::Colour (0xfffafafa), foot.getX() + foot.getWidth() * 0.4f, foot.getY() + foot.getHeight() * 0.32f,
                                 juce::Colour (0xff4a4a4a), foot.getRight(), foot.getBottom(), true);
    chrome.addColour (0.5, juce::Colour (0xff9a9a9a));
    g.setGradientFill (chrome);
    g.fillEllipse (footswitchDown ? foot.reduced (1.5f) : foot);
}

void BlockTile::resized()
{
    const auto pedal = pedalBounds().toNearestInt();
    powerButton.setBounds (pedal.getX() + 6, pedal.getY() + 8, 14, 14);

    const auto knobY = pedal.getY() + 27;
    const auto offset = juce::jmin (16, (pedal.getWidth() - 22) / 2 - 2); // dar pedalda yaklasir
    knobs[0].slider.setBounds (pedal.getCentreX() - offset - 11, knobY, 22, 22);
    knobs[1].slider.setBounds (pedal.getCentreX() + offset - 11, knobY, 22, 22);
}

void BlockTile::mouseDown (const juce::MouseEvent& e)
{
    footswitchDown = footswitchBounds().expanded (3.0f).contains (e.position);
    if (footswitchDown)
        repaint();
}

void BlockTile::mouseDrag (const juce::MouseEvent& e)
{
    if (footswitchDown || e.getDistanceFromDragStart() < 5)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging (blockIndex, this);
}

void BlockTile::mouseUp (const juce::MouseEvent& e)
{
    if (footswitchDown)
    {
        footswitchDown = false;
        repaint();
        if (footswitchBounds().expanded (3.0f).contains (e.position))
            powerButton.triggerClick(); // attachment parametreyi degistirir
        return;
    }

    if (! e.mouseWasDraggedSinceMouseDown() && onClick != nullptr)
        onClick();
}

void BlockTile::setSelected (bool shouldBeSelected)
{
    if (selected != shouldBeSelected)
    {
        selected = shouldBeSelected;
        repaint();
    }
}

void BlockTile::Checkbox::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto box = getLocalBounds().toFloat().reduced (0.5f);
    const auto on = getToggleState();

    g.setColour (juce::Colours::black.withAlpha (on ? 0.55f : 0.3f));
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.85f : 0.55f));
    g.drawRoundedRectangle (box, 3.0f, 1.0f);

    if (on)
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + 3.0f, box.getCentreY());
        tick.lineTo (box.getX() + 5.8f, box.getBottom() - 3.2f);
        tick.lineTo (box.getRight() - 3.0f, box.getY() + 3.0f);
        g.setColour (juce::Colours::white);
        g.strokePath (tick, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
ChainView::ChainView (MultiFxProcessor& p)
    : processor (p),
      displayedOrder (p.getChainOrder())
{
    const auto& chain = processor.getChain();

    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        const auto& block = chain.getBlock (i);
        tiles.push_back (std::make_unique<BlockTile> (i, block, processor.getValueTreeState(),
                                                      EffectChain::enabledParameterId (block).getParamID()));
        tiles.back()->onClick = [this, i] { setSelectedBlock (i); };
        addAndMakeVisible (*tiles.back());
    }

    processor.chainOrderChanged.addChangeListener (this);
}

void ChainView::setSelectedBlock (int blockIndex)
{
    selectedBlock = blockIndex;
    updateTileSelection();

    if (onBlockSelected != nullptr)
        onBlockSelected (blockIndex);
}

void ChainView::setSelectionVisible (bool shouldBeVisible)
{
    selectionVisible = shouldBeVisible;
    updateTileSelection();
}

void ChainView::updateTileSelection()
{
    for (auto& tile : tiles)
        tile->setSelected (selectionVisible && tile->getBlockIndex() == selectedBlock);
}

ChainView::~ChainView()
{
    processor.chainOrderChanged.removeChangeListener (this);
}

void ChainView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // Sira baska yerden degisti (or. host state yukledi).
    displayedOrder = processor.getChainOrder();
    resized();
}

//==============================================================================
juce::Rectangle<int> ChainView::pedalBounds (int position) const
{
    const auto area   = getLocalBounds().reduced (BlockTile::margin, 0);
    const auto layout = PedalLayout::compute (area.getWidth(), displayedOrder.size());

    return { area.getX() + layout.x (position),
             area.getCentreY() - BlockTile::pedalHeight / 2,
             layout.pedalWidth, BlockTile::pedalHeight };
}

juce::Rectangle<int> ChainView::tileBounds (int position) const
{
    return pedalBounds (position).expanded (BlockTile::margin);
}

int ChainView::insertionIndexAt (int x) const
{
    int index = 0;
    while (index < displayedOrder.size() && x > pedalBounds (index).getCentreX())
        ++index;
    return index;
}

int ChainView::gapCentreX (int insertionIndex) const
{
    if (insertionIndex <= 0)
        return pedalBounds (0).getX() - 4;
    if (insertionIndex >= displayedOrder.size())
        return pedalBounds (displayedOrder.size() - 1).getRight() + 4;
    return (pedalBounds (insertionIndex - 1).getRight() + pedalBounds (insertionIndex).getX()) / 2;
}

void ChainView::resized()
{
    for (int position = 0; position < displayedOrder.size(); ++position)
        tiles[(size_t) displayedOrder[position]]->setBounds (tileBounds (position));
}

void ChainView::paint (juce::Graphics& g)
{
    // Pedallar arasi sinyal yonu oklari.
    g.setColour (Theme::Colours::arrow);

    for (int position = 0; position + 1 < displayedOrder.size(); ++position)
    {
        const auto x1 = (float) pedalBounds (position).getRight() + 4.0f;
        const auto x2 = (float) pedalBounds (position + 1).getX() - 4.0f;
        const auto y  = (float) pedalBounds (position).getCentreY();

        if (x2 - x1 >= 6.0f)
            g.drawArrow ({ x1, y, x2, y }, 1.3f, 6.0f, 5.0f);
    }
}

void ChainView::paintOverChildren (juce::Graphics& g)
{
    if (dropInsertionIndex < 0)
        return;

    const auto x = (float) gapCentreX (dropInsertionIndex);
    const auto area = pedalBounds (0);

    g.setColour (Theme::Colours::selected);
    g.fillRoundedRectangle (x - 2.0f, (float) area.getY(), 4.0f, (float) area.getHeight(), 2.0f);
}

//==============================================================================
bool ChainView::isInterestedInDragSource (const SourceDetails& details)
{
    auto* tile = dynamic_cast<BlockTile*> (details.sourceComponent.get());
    return tile != nullptr && tile->getParentComponent() == this;
}

void ChainView::itemDragMove (const SourceDetails& details)
{
    const auto index = insertionIndexAt (details.localPosition.x);
    if (index != dropInsertionIndex)
    {
        dropInsertionIndex = index;
        repaint();
    }
}

void ChainView::itemDragExit (const SourceDetails&)
{
    dropInsertionIndex = -1;
    repaint();
}

void ChainView::itemDropped (const SourceDetails& details)
{
    dropInsertionIndex = -1;
    repaint();

    const auto blockIndex = (int) details.description;
    const auto from = displayedOrder.positionOf (blockIndex);
    auto to = insertionIndexAt (details.localPosition.x);

    // Ekleme noktasi, blok listeden cikarilmadan onceki listeye gore; blok
    // kendi konumunun sagina tasiniyorsa hedef bir sola kayar.
    if (to > from)
        --to;

    if (from < 0 || to == from)
        return;

    displayedOrder = displayedOrder.withMove (from, to);
    processor.setChainOrder (displayedOrder);
    resized();
}
