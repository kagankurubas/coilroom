#include "preset/PresetManager.h"
#include "Utf8.h"

#include "preset/ChainState.h"
#include "preset/FactoryPresets.h"
#include "preset/PresetFormat.h"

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
    const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    const auto directory = appData.getChildFile ("Coilroom").getChildFile ("Presets");

    // Isim degisikligi (MultiFX -> Coilroom): kullanicinin preset'leri ilk
    // acilista yeni klasore kopyalanir; eski klasor yedek olarak kalir.
    migrateLegacyUserDirectory (appData.getChildFile ("MultiFX").getChildFile ("Presets"), directory);
    return directory;
}

int PresetManager::migrateLegacyUserDirectory (const juce::File& legacyDirectory, const juce::File& directory)
{
    // Yeni klasor zaten varsa tasima yapilmis (ya da gerekmiyor): bir daha dokunma.
    if (directory.exists() || ! legacyDirectory.isDirectory())
        return 0;

    if (directory.createDirectory().failed())
        return 0;

    int copied = 0;
    for (const auto& file : legacyDirectory.findChildFiles (juce::File::findFiles, false, "*" + PresetFormat::legacyFileExtension))
        if (file.copyFileTo (directory.getChildFile (file.getFileNameWithoutExtension() + fileExtension)))
            ++copied;

    return copied;
}

juce::String PresetManager::sanitiseName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).trim();
}

juce::File PresetManager::fileFor (const juce::String& sanitisedName) const
{
    return userDirectory.getChildFile (sanitisedName + fileExtension);
}

juce::File PresetManager::legacyFileFor (const juce::String& sanitisedName) const
{
    return userDirectory.getChildFile (sanitisedName + PresetFormat::legacyFileExtension);
}

// Ayni adla yeni dosya yazildi: eski uzantili kopya listede cift gorunmesin.
void PresetManager::removeLegacyCopy (const juce::String& sanitisedName) const
{
    const auto legacy = legacyFileFor (sanitisedName);
    if (legacy.existsAsFile())
    {
        if (! useRecycleBin || ! legacy.moveToTrash())
            legacy.deleteFile();
    }
}

std::vector<PresetManager::Preset> PresetManager::getPresets() const
{
    std::vector<Preset> presets;

    const auto& factory = FactoryPresets::getAll();
    for (int i = 0; i < (int) factory.size(); ++i)
        presets.push_back ({ factory[(size_t) i].name, true, i, {} });

    // Yeni (.coilpreset) ve eski (.mfxpreset) dosyalar; ayni ad ikisinde de
    // varsa yenisi gosterilir.
    auto files = userDirectory.findChildFiles (juce::File::findFiles, false, "*" + fileExtension);
    for (const auto& legacy : userDirectory.findChildFiles (juce::File::findFiles, false, "*" + PresetFormat::legacyFileExtension))
        if (! legacy.withFileExtension (fileExtension).existsAsFile())
            files.add (legacy);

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
        return juce::Result::fail ("Preset yok: " + juce::String (index + 1) + utf8 (". sırada preset bulunmuyor."));

    return load (presets[(size_t) index]);
}

juce::Result PresetManager::loadAdjacent (int step)
{
    const auto presets = getPresets();
    const auto count = (int) presets.size();
    if (count == 0)
        return juce::Result::fail (utf8 ("Hiç preset yok."));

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
            return juce::Result::fail (utf8 ("Factory preset bulunamadı."));

        const auto& definition = factory[(size_t) preset.factoryIndex];
        return apply (FactoryPresets::build (definition, parameters, chain), definition.name);
    }

    const auto xml = juce::XmlDocument::parse (preset.file);
    if (xml == nullptr || ! PresetFormat::isRootTag (xml->getTagName()))
        return juce::Result::fail (utf8 ("Preset dosyası okunamadı: ") + preset.file.getFileName());

    const auto root = juce::ValueTree::fromXml (*xml);
    return apply (root.getChildWithName (parameters.state.getType()), preset.file.getFileNameWithoutExtension());
}

bool PresetManager::userPresetExists (const juce::String& name) const
{
    const auto sanitised = sanitiseName (name);
    return sanitised.isNotEmpty()
        && (fileFor (sanitised).existsAsFile() || legacyFileFor (sanitised).existsAsFile());
}

juce::Result PresetManager::saveUserPreset (const juce::String& name)
{
    const auto sanitised = sanitiseName (name);
    if (sanitised.isEmpty())
        return juce::Result::fail (utf8 ("Preset adı boş olamaz."));

    if (const auto created = userDirectory.createDirectory(); created.failed())
        return created;

    if (const auto written = writePresetFile (fileFor (sanitised)); written.failed())
        return written;

    removeLegacyCopy (sanitised);
    setCurrent (sanitised, false); // liste de degisti: bildirim burada
    return juce::Result::ok();
}

juce::Result PresetManager::writePresetFile (const juce::File& file)
{
    juce::ValueTree root (PresetFormat::rootTag);
    root.setProperty (PresetFormat::versionAttribute, PresetFormat::currentVersion, nullptr);
    root.appendChild (ChainState::capture (parameters, chain, ChainState::Scope::blocksOnly), nullptr);

    const auto xml = root.createXml();

    // writeTo once gecici dosyaya yazar, sonra yerine koyar: yarim dosya kalmaz.
    if (xml == nullptr || ! xml->writeTo (file))
        return juce::Result::fail ("Preset kaydedilemedi: " + file.getFullPathName());

    return juce::Result::ok();
}

juce::Result PresetManager::exportCurrent (const juce::File& destination)
{
    return writePresetFile (destination.withFileExtension (fileExtension));
}

juce::File PresetManager::importDestinationFor (const juce::File& source) const
{
    return fileFor (sanitiseName (source.getFileNameWithoutExtension()));
}

PresetValidator::Report PresetManager::check (const juce::File& file) const
{
    return PresetValidator::checkFile (file, parameters, chain);
}

PresetValidator::Report PresetManager::check (const juce::String& xmlText) const
{
    return PresetValidator::checkText (xmlText, parameters, chain);
}

juce::Result PresetManager::importPresetText (const juce::String& name, const juce::String& xmlText)
{
    const auto sanitised = sanitiseName (name);
    if (sanitised.isEmpty())
        return juce::Result::fail (utf8 ("Preset adı boş olamaz."));

    if (const auto created = userDirectory.createDirectory(); created.failed())
        return created;

    const auto file = fileFor (sanitised);
    if (! file.replaceWithText (xmlText))
        return juce::Result::fail ("Preset kaydedilemedi: " + file.getFullPathName());

    return importPreset (file);
}

juce::Result PresetManager::importPreset (const juce::File& source)
{
    // Dogrulama (PresetValidator) GUI'nin isi: hatalari kullaniciya gosterir.
    const auto name = sanitiseName (source.getFileNameWithoutExtension());
    if (name.isEmpty())
        return juce::Result::fail (utf8 ("Dosya adı preset adı olarak kullanılamıyor."));

    if (const auto created = userDirectory.createDirectory(); created.failed())
        return created;

    const auto destination = fileFor (name);
    if (source != destination && ! source.copyFileTo (destination))
        return juce::Result::fail (utf8 ("Preset kopyalanamadı: ") + destination.getFullPathName());

    removeLegacyCopy (name);

    for (const auto& preset : getPresets())
        if (! preset.isFactory && preset.file == destination)
            return load (preset);

    return juce::Result::fail (utf8 ("Kopyalanan preset listede bulunamadı."));
}

juce::Result PresetManager::deleteUserPreset (const Preset& preset)
{
    if (preset.isFactory || ! preset.file.existsAsFile())
        return juce::Result::fail (utf8 ("Sadece kullanıcı preset'leri silinebilir."));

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
