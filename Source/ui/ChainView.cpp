#include "ui/ChainView.h"

BlockTile::BlockTile (int index, const juce::String& blockName,
                      juce::AudioProcessorValueTreeState& state, const juce::String& enabledParameterId)
    : blockIndex (index),
      name (blockName),
      powerAttachment (state, enabledParameterId, powerButton)
{
    addAndMakeVisible (powerButton);

    // On/off degisince (tiklama veya host automation) kutucuk rengini guncelle.
    powerButton.getToggleStateValue().addListener (this);

    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

BlockTile::~BlockTile()
{
    powerButton.getToggleStateValue().removeListener (this);
}

void BlockTile::paint (juce::Graphics& g)
{
    const auto enabled = powerButton.getToggleState();
    const auto bounds  = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (enabled ? juce::Colour (0xff3b6ea5) : juce::Colour (0xff3a3d42));
    g.fillRoundedRectangle (bounds, 6.0f);

    if (selected)
        g.setColour (juce::Colour (0xfff1c40f));
    else
        g.setColour (enabled ? juce::Colour (0xff8fc1f0) : juce::Colour (0xff55595f));

    g.drawRoundedRectangle (bounds, 6.0f, selected ? 2.5f : 1.5f);

    g.setColour (enabled ? juce::Colours::white : juce::Colours::grey);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (name, getLocalBounds().removeFromTop (getHeight() / 2), juce::Justification::centred);
}

void BlockTile::resized()
{
    powerButton.setBounds (getLocalBounds().removeFromBottom (getHeight() / 2)
                               .withSizeKeepingCentre (52, 24));
}

void BlockTile::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 5)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging (blockIndex, this);
}

void BlockTile::mouseUp (const juce::MouseEvent& e)
{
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

//==============================================================================
ChainView::ChainView (MultiFxProcessor& p)
    : processor (p),
      displayedOrder (p.getChainOrder())
{
    const auto& chain = processor.getChain();

    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        const auto& block = chain.getBlock (i);
        tiles.push_back (std::make_unique<BlockTile> (i, block.getName(), processor.getValueTreeState(),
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
juce::Rectangle<int> ChainView::tileBounds (int position) const
{
    const auto count = juce::jmax (1, displayedOrder.size());
    const auto area  = getLocalBounds();
    const auto tileWidth  = (area.getWidth() - gap * (count - 1)) / count;
    const auto tileHeight = juce::jmin (area.getHeight(), 110);

    return { area.getX() + position * (tileWidth + gap),
             area.getCentreY() - tileHeight / 2,
             tileWidth, tileHeight };
}

int ChainView::insertionIndexAt (int x) const
{
    int index = 0;
    while (index < displayedOrder.size() && x > tileBounds (index).getCentreX())
        ++index;
    return index;
}

int ChainView::gapCentreX (int insertionIndex) const
{
    if (insertionIndex <= 0)
        return tileBounds (0).getX() - 4;
    if (insertionIndex >= displayedOrder.size())
        return tileBounds (displayedOrder.size() - 1).getRight() + 4;
    return tileBounds (insertionIndex).getX() - gap / 2;
}

void ChainView::resized()
{
    for (int position = 0; position < displayedOrder.size(); ++position)
        tiles[(size_t) displayedOrder[position]]->setBounds (tileBounds (position));
}

void ChainView::paint (juce::Graphics& g)
{
    // Bloklar arasi sinyal yonu oklari.
    g.setColour (juce::Colours::white.withAlpha (0.5f));

    for (int position = 0; position + 1 < displayedOrder.size(); ++position)
    {
        const auto from = tileBounds (position);
        const auto y    = (float) from.getCentreY();
        const auto x1   = (float) from.getRight() + 3.0f;
        const auto x2   = (float) tileBounds (position + 1).getX() - 3.0f;

        g.drawArrow ({ x1, y, x2, y }, 2.0f, 8.0f, 8.0f);
    }
}

void ChainView::paintOverChildren (juce::Graphics& g)
{
    if (dropInsertionIndex < 0)
        return;

    const auto x = (float) gapCentreX (dropInsertionIndex);
    const auto area = tileBounds (0);

    g.setColour (juce::Colour (0xfff1c40f));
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
