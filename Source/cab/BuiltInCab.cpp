#include "cab/BuiltInCab.h"

#include "dsp/Biquad.h"

juce::AudioBuffer<float> createBuiltInCabImpulse (double sampleRate)
{
    // ~45 ms: bu filtrelerin darbe yaniti bu surede pratikte sonmus olur.
    const auto length = juce::roundToInt (0.045 * sampleRate);

    juce::AudioBuffer<float> impulse (1, length);
    impulse.clear();
    impulse.setSample (0, 0, 1.0f);

    const BiquadCoefficients stages[] {
        BiquadCoefficients::highPass (sampleRate,   75.0, 0.8),
        BiquadCoefficients::peak     (sampleRate,  110.0, 1.2,  4.0),
        BiquadCoefficients::peak     (sampleRate,  450.0, 1.0, -3.0),
        BiquadCoefficients::peak     (sampleRate, 2500.0, 1.4,  3.0),
        BiquadCoefficients::lowPass  (sampleRate, 5000.0, 0.707),
        BiquadCoefficients::lowPass  (sampleRate, 5000.0, 0.707), // 2 x 12 = 24 dB/oktav
    };

    const juce::dsp::AudioBlock<float> block (impulse);

    for (const auto& coefficients : stages)
    {
        Biquad filter;
        filter.setCoefficients (coefficients);
        filter.process (block);
    }

    // IR'in sonu kesik kalirsa (sifira inmeden bitiyorsa) duyulabilir bir
    // artefakt olur; son %10'u yumusakca sifira indir.
    const auto fadeLength = length / 10;
    impulse.applyGainRamp (length - fadeLength, fadeLength, 1.0f, 0.0f);

    return impulse;
}
