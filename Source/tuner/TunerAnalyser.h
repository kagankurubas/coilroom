#pragma once

#include <optional>
#include <vector>

#include "tuner/PitchDetector.h"
#include "tuner/TunerInput.h"
#include "tuner/Tuning.h"

// TunerInput'taki en son ornekleri PitchDetector'a verir (message thread,
// tuner ekraninin timer'i). Yeni ornek gelmediyse (tuner kapali, ses akmiyor)
// okuma yapmaz: ekranda eski nota takili kalmaz.
class TunerAnalyser
{
public:
    struct Reading
    {
        double frequencyHz = 0.0;
        double clarity = 0.0;
        Tuning::Note note;
    };

    std::optional<Reading> update (const TunerInput& input, double sampleRate, double a4Hz = 440.0)
    {
        if (sampleRate <= 0.0)
            return std::nullopt;

        if (sampleRate != preparedRate)
        {
            detector.prepare (sampleRate);
            scratch.assign ((size_t) detector.getRequiredSamples(), 0.0f);
            preparedRate = sampleRate;
        }

        const auto written = input.getTotalWritten();
        if (written == lastWritten)
            return std::nullopt;
        lastWritten = written;

        if (! input.readLatest (scratch.data(), (int) scratch.size()))
            return std::nullopt;

        const auto result = detector.detect (scratch.data(), (int) scratch.size());
        if (! result.has_value())
            return std::nullopt;

        return Reading { result->frequencyHz, result->clarity, Tuning::fromFrequency (result->frequencyHz, a4Hz) };
    }

private:
    PitchDetector detector;
    std::vector<float> scratch;
    double preparedRate = 0.0;
    std::uint64_t lastWritten = 0;
};
