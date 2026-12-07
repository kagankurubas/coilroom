#include "preset/PresetManager.h"

#include "preset/ChainState.h"
#include "preset/FactoryPresets.h"

namespace
{
    // Dosya bicimi: <MultiFXPreset formatVersion="1"><PARAMETERS ...>...</PARAMETERS></MultiFXPreset>
    const juce::Identifier presetTag { "MultiFXPreset" };
    const juce::Identifier formatVersionProperty { "formatVersion" };
    constexpr int formatVersion = 1;
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& parametersToUse, EffectChain& chainToUse,
                              OrderSetter orderSetter, juce::File userDirectoryToUse)
    : parameters (parametersToUse),
      chain (chainToUse),
      setOrder (std::move (orderSetter)),
      userDirectory (std::move (userDirectoryToUse))
{
}

juce::File PresetManager::getDefaultUserDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("MultiFX").getChildFile ("Presets");
}

juce::String PresetManager::sanitiseName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).trim();
}

juce::File PresetManager::fileFor (const juce::String& sanitisedName) const
{
    return userDirectory.getChildFile (sanitisedName + fileExtension);
}

std::vector<PresetManager::Preset> PresetManager::getPresets() const
{
    std::vector<Preset> presets;

    const auto& factory = FactoryPresets::getAll();
    for (int i = 0; i < (int) factory.size(); ++i)
        presets.push_back ({ factory[(size_t) i].name, true, i, {} });

    auto files = userDirectory.findChildFiles (juce::File::findFiles, false, "*" + fileExtension);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });

    for (const auto& file : files)
        presets.push_back ({ file.getFileNameWithoutExtension(), false, -1, file });

    return presets;
}

juce::Result PresetManager::apply (const juce::ValueTree& state, const juce::String& name)
{
    const auto order = ChainState::restore (state, parameters, chain, ChainState::Scope::blocksOnly);
    if (! order.has_value())
        return juce::Result::fail ("Preset bu plugin'e ait degil.");

    setOrder (*order);
    setCurrent (name, false);
    return juce::Result::ok();
}

juce::Result PresetManager::loadByIndex (int index)
{
    const auto presets = getPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return juce::Result::fail ("Preset yok: " + juce::String (index + 1) + ". sirada preset bulunmuyor.");

    return load (presets[(size_t) index]);
}

juce::Result PresetManager::loadAdjacent (int step)
{
    const auto presets = getPresets();
    const auto count = (int) presets.size();
    if (count == 0)
        return juce::Result::fail ("Hic preset yok.");

    const auto current = indexOfCurrent (presets);
    const auto next = current < 0 ? (step > 0 ? 0 : count - 1)
                                  : ((current + step) % count + count) % count;
    return load (presets[(size_t) next]);
}

int PresetManager::indexOfCurrent (const std::vector<Preset>& presets) const
{
    if (currentName.isEmpty())
        return -1;

    int found = -1;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == currentName)
            found = i; // kullanici preset'leri sonda: ayni adda olan onu tercih eder

    return found;
}

juce::Result PresetManager::load (const Preset& preset)
{
    if (preset.isFactory)
    {
        const auto& factory = FactoryPresets::getAll();
        if (! juce::isPositiveAndBelow (preset.factoryIndex, (int) factory.size()))
            return juce::Result::fail ("Factory preset bulunamadi.");

        const auto& definition = factory[(size_t) preset.factoryIndex];
        return apply (FactoryPresets::build (definition, parameters, chain), definition.name);
    }

    const auto xml = juce::XmlDocument::parse (preset.file);
    if (xml == nullptr || ! xml->hasTagName (presetTag.toString()))
        return juce::Result::fail ("Preset dosyasi okunamadi: " + preset.file.getFileName());

    const auto root = juce::ValueTree::fromXml (*xml);
    return apply (root.getChildWithName (parameters.state.getType()), preset.file.getFileNameWithoutExtension());
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    const auto sanitised = sanitiseName (name);
    return sanitised.isNotEmpty() && fileFor (sanitised).existsAsFile();
}

juce::Result PresetManager::saveUserPreset (const juce::String& name)
{
    const auto sanitised = sanitiseName (name);
    if (sanitised.isEmpty())
        return juce::Result::fail ("Preset adi bos olamaz.");

    if (const auto created = userDirectory.createDirectory(); created.failed())
        return created;

    juce::ValueTree root (presetTag);
    root.setProperty (formatVersionProperty, formatVersion, nullptr);
    root.appendChild (ChainState::capture (parameters, chain, ChainState::Scope::blocksOnly), nullptr);

    const auto xml = root.createXml();
    const auto file = fileFor (sanitised);

    // writeTo once gecici dosyaya yazar, sonra yerine koyar: yarim dosya kalmaz.
    if (xml == nullptr || ! xml->writeTo (file))
        return juce::Result::fail ("Preset kaydedilemedi: " + file.getFullPathName());

    setCurrent (sanitised, false); // liste de degisti: bildirim burada
    return juce::Result::ok();
}

juce::Result PresetManager::deleteUserPreset (const Preset& preset)
{
    if (preset.isFactory || ! preset.file.existsAsFile())
        return juce::Result::fail ("Sadece kullanici preset'leri silinebilir.");

    const auto deleted = useRecycleBin ? preset.file.moveToTrash() : preset.file.deleteFile();
    if (! deleted)
        return juce::Result::fail ("Preset silinemedi: " + preset.file.getFullPathName());

    if (currentName == preset.name)
    {
        currentName.clear();
        reference = {};
        forcedModified = false;
    }

    sendChangeMessage();
    return juce::Result::ok();
}

juce::ValueTree PresetManager::captureBlocks()
{
    return ChainState::capture (parameters, chain, ChainState::Scope::blocksOnly);
}

void PresetManager::setCurrent (const juce::String& name, bool forceModified)
{
    currentName = name;
    reference = name.isNotEmpty() ? captureBlocks() : juce::ValueTree();
    forcedModified = name.isNotEmpty() && forceModified;
    sendChangeMessage();
}

void PresetManager::restoreSession (const juce::String& presetName, bool wasModified)
{
    setCurrent (presetName, wasModified);
}

bool PresetManager::isModified()
{
    if (currentName.isEmpty() || ! reference.isValid())
        return false;

    return forcedModified || ! captureBlocks().isEquivalentTo (reference);
}
