#include "blocks/CabBlock.h"
#include "Utf8.h"

#include "cab/CabModels.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
    const juce::Identifier irFileProperty { "irFile" };

    constexpr double smoothingSeconds = 0.05;

    constexpr float defaultLowCutHz  = 20.0f;
    constexpr float defaultHighCutHz = 20000.0f;

    juce::AudioParameterFloatAttributes hzAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("Hz")
            .withStringFromValueFunction ([] (float hz, int)
            {
                return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz"
                                     : juce::String (juce::roundToInt (hz)) + " Hz";
            });
    }

    juce::AudioParameterFloatAttributes dbAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float db, int)
            {
                return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
            });
    }
}

CabBlock::CabBlock()
    : EffectBlock ("cab", "Cab")
{
    useBuiltInImpulseResponse();
}

//==============================================================================
void CabBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::NormalisableRange<float> lowCutRange (20.0f, 400.0f, 1.0f);
    lowCutRange.setSkewForCentre (100.0f);

    juce::NormalisableRange<float> highCutRange (2000.0f, 20000.0f, 10.0f);
    highCutRange.setSkewForCentre (6000.0f);

    juce::StringArray modelNames;
    for (const auto& model : CabModels::all())
        modelNames.add (model.name);

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("model"), "Cab Model", modelNames, 0));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (makeParameterId ("lowcut"), "Cab Low Cut",
                                                                 lowCutRange, defaultLowCutHz, hzAttributes()));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (makeParameterId ("highcut"), "Cab High Cut",
                                                                 highCutRange, defaultHighCutHz, hzAttributes()));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (makeParameterId ("level"), "Cab Level",
                                                                 juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
                                                                 0.0f, dbAttributes()));
}

void CabBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("model"), get ("lowcut"), get ("highcut"), get ("level") });
}

bool CabBlock::isParameterRelevant (const juce::String& parameterId) const
{
    // Dosya IR'i yukluyken kabin modeli kullanilmaz.
    return parameterId != makeParameterId ("model").getParamID() || ! fileActive.load();
}

int CabBlock::currentModelIndex() const noexcept
{
    const auto count = (int) CabModels::all().size();
    return juce::jlimit (0, count - 1, juce::roundToInt (read (parameterSources.model, 0.0f)));
}

float CabBlock::read (const std::atomic<float>* source, float fallback) const noexcept
{
    return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
}

//==============================================================================
juce::String CabBlock::loadImpulseResponseFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return utf8 ("Dosya bulunamadı: ") + file.getFullPathName();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
        return utf8 ("Dosya okunamadı (desteklenen: WAV, AIFF, FLAC)");

    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return utf8 ("Dosya boş");

    if ((double) reader->lengthInSamples > maxIrSeconds * reader->sampleRate)
        return utf8 ("IR çok uzun (en fazla ") + juce::String (maxIrSeconds, 0) + " sn). "
               "Bu bir cab IR'i degil, muhtemelen reverb IR'i.";

    // Cab IR'lari mono'dur; stereo dosyada sol kanali kullan.
    PendingIr ir;
    ir.sampleRate = reader->sampleRate;
    ir.buffer.setSize (1, (int) reader->lengthInSamples);
    reader->read (&ir.buffer, 0, (int) reader->lengthInSamples, 0, true, false);

    setPending (std::move (ir), file, file.getFileNameWithoutExtension());
    return {};
}

void CabBlock::useBuiltInImpulseResponse()
{
    // Audio thread'in henuz almadigi bir dosya IR'i varsa birak (bellek iadesi lock disinda).
    std::optional<PendingIr> dropped;
    {
        const juce::SpinLock::ScopedLockType lock (pendingLock);
        dropped = std::move (pending);
        pending.reset();
        hasPending.store (false, std::memory_order_release);
    }

    {
        const std::lock_guard<std::mutex> lock (infoMutex);
        irFile = juce::File();
        irName = {};
        missingNote = {};
    }

    modelReloadRequested.store (true, std::memory_order_release);
    fileActive.store (false, std::memory_order_release);
    ++irVersion;
}

void CabBlock::setPending (PendingIr&& ir, const juce::File& file, const juce::String& displayName)
{
    // Normalizasyonu burada, IR'in KENDI sample rate'inde yapiyoruz (JUCE'unki ile
    // ayni olcek: enerji -> 0.125). JUCE'a birakilirsa IR once plugin'in rate'ine
    // resample edilip SONRA normalize ediliyor: 96 kHz'de ayni enerji iki kat
    // bant genisligine yayildigi icin gitar bandi ~3 dB yuksek cikiyordu.
    // Normalise::no ile JUCE resample ederken kendi kazanc duzeltmesini
    // (kaynak rate / hedef rate) uygular: ton ve seviye her rate'te ayni.
    {
        double sumSquares = 0.0;
        for (int ch = 0; ch < ir.buffer.getNumChannels(); ++ch)
        {
            const auto* data = ir.buffer.getReadPointer (ch);
            double channelSum = 0.0;
            for (int i = 0; i < ir.buffer.getNumSamples(); ++i)
                channelSum += (double) data[i] * data[i];
            sumSquares = juce::jmax (sumSquares, channelSum);
        }

        if (sumSquares >= 1.0e-8)
            ir.buffer.applyGain ((float) (0.125 / std::sqrt (sumSquares)));
    }

    {
        const std::lock_guard<std::mutex> lock (infoMutex);
        irFile = file;
        irName = displayName;
        missingNote = {};
    }

    // Henuz audio thread'in almadigi eski bir IR varsa, onu lock DISINDA yok et
    // (bellek iadesi lock'u gereksiz yere uzatmasin).
    std::optional<PendingIr> replaced;
    {
        const juce::SpinLock::ScopedLockType lock (pendingLock);
        replaced = std::move (pending);
        pending = std::move (ir);
        hasPending.store (true, std::memory_order_release);
    }

    fileActive.store (true, std::memory_order_release);
    ++irVersion;
}

// Audio thread (ya da prepare). Hicbir yerde beklemez, allocation yapmaz.
void CabBlock::applyImpulseResponseChanges() noexcept
{
    if (fileActive.load (std::memory_order_acquire))
    {
        applyPendingImpulseResponse();
        return;
    }

    if (modelReloadRequested.exchange (false, std::memory_order_acq_rel))
        appliedModel = -1;

    const auto index = currentModelIndex();
    if (index == appliedModel)
        return;

    // Gomulu WAV bellekten: cozme ve hazirlik Convolution'in arka plan
    // thread'inde. Seviye dosyalarda esitlenmis (Normalise::no, bkz. setPending).
    const auto& model = CabModels::all()[(size_t) index];
    convolution.loadImpulseResponse (model.data, model.size,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes, 0,
                                     juce::dsp::Convolution::Normalise::no);
    appliedModel = index;
}

// Beklemez: lock alinamazsa sonraki block'ta dener.
void CabBlock::applyPendingImpulseResponse() noexcept
{
    if (! hasPending.load (std::memory_order_acquire))
        return;

    const juce::SpinLock::ScopedTryLockType lock (pendingLock);

    if (! lock.isLocked() || ! pending.has_value())
        return;

    // Buffer'in sahipligi Convolution'a gecer (move): kopya/allocation yok.
    // IR setPending'de (message thread) normalize edildi; bkz. orasi.
    convolution.loadImpulseResponse (std::move (pending->buffer), pending->sampleRate,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes,
                                     juce::dsp::Convolution::Normalise::no);
    pending.reset(); // tasinmis (bos) buffer: bellek iadesi yok
    hasPending.store (false, std::memory_order_release);
}

juce::String CabBlock::getImpulseResponseName() const
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    if (fileActive.load())
        return irName;

    return juce::String (CabModels::all()[(size_t) currentModelIndex()].name) + missingNote;
}

juce::File CabBlock::getImpulseResponseFile() const
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    return irFile;
}

//==============================================================================
void CabBlock::saveState (juce::ValueTree& blockState) const
{
    // Bos yol = kabin modeli (parametre). Not: sadece yol kaydediliyor; dosya
    // tasinirsa proje secili kabin modeline duser.
    blockState.setProperty (irFileProperty, getImpulseResponseFile().getFullPathName(), nullptr);
}

void CabBlock::loadState (const juce::ValueTree& blockState)
{
    const auto path = blockState.getProperty (irFileProperty).toString();

    if (path.isEmpty())
    {
        useBuiltInImpulseResponse();
        return;
    }

    const juce::File file (path);
    if (loadImpulseResponseFile (file).isNotEmpty())
    {
        useBuiltInImpulseResponse();

        {
            const std::lock_guard<std::mutex> lock (infoMutex);
            missingNote = utf8 (" (bulunamadı: ") + file.getFileName() + ")";
        }

        ++irVersion; // UI yeni ismi gostersin
    }
}

//==============================================================================
void CabBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    // Bekleyen IR'i (model ya da dosya) prepare'den ONCE ver: Convolution::prepare
    // bekleyen yuklemeleri senkron isler, boylece IR ses akmadan hazir olur.
    applyImpulseResponseChanges();
    convolution.prepare (spec);

    for (auto* smoother : { &lowCutHz, &highCutHz, &level })
        smoother->reset (sampleRate, smoothingSeconds);

    reset();
}

void CabBlock::snapSmoothers() noexcept
{
    lowCutHz.setCurrentAndTargetValue  (read (parameterSources.lowCutHz,  defaultLowCutHz));
    highCutHz.setCurrentAndTargetValue (read (parameterSources.highCutHz, defaultHighCutHz));
    level.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (read (parameterSources.levelDb, 0.0f), -100.0f));
}

void CabBlock::reset() noexcept
{
    convolution.reset();
    snapSmoothers();
    updateFilters();
    lowCut.reset();
    highCut.reset();
}

void CabBlock::updateFilters() noexcept
{
    lowCut.setCoefficients  (BiquadCoefficients::highPass (sampleRate, lowCutHz.getCurrentValue(),  0.707));
    highCut.setCoefficients (BiquadCoefficients::lowPass  (sampleRate, highCutHz.getCurrentValue(), 0.707));
}

void CabBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    applyImpulseResponseChanges();

    lowCutHz.setTargetValue  (read (parameterSources.lowCutHz,  defaultLowCutHz));
    highCutHz.setTargetValue (read (parameterSources.highCutHz, defaultHighCutHz));
    level.setTargetValue (juce::Decibels::decibelsToGain (read (parameterSources.levelDb, 0.0f), -100.0f));

    convolution.process (context);

    const auto& block = context.getOutputBlock();

    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        const auto sub = block.getSubBlock (offset, length);

        if (lowCutHz.isSmoothing() || highCutHz.isSmoothing())
        {
            lowCutHz.skip ((int) length);
            highCutHz.skip ((int) length);
            updateFilters();
        }

        lowCut.process (sub);
        highCut.process (sub);

        if (level.isSmoothing())
        {
            for (size_t i = 0; i < length; ++i)
                ramp[i] = level.getNextValue();

            for (size_t channel = 0; channel < sub.getNumChannels(); ++channel)
                juce::FloatVectorOperations::multiply (sub.getChannelPointer (channel), ramp.data(), (int) length);
        }
        else
        {
            sub.multiplyBy (level.getCurrentValue());
        }
    }
}
