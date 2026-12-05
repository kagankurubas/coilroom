#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Kullanici IR yuklemediginde kullanilan basit bir 4x12 kabin taklidi.
//
// Gercek bir IR, mikrofonlanmis bir kabinin olculmus "parmak izi"dir. Bu ise
// bir kabinin kaba frekans karakterini filtrelerle taklit eder:
//   - ~75 Hz alti duser (kapali kabin + hoparlor alt siniri)
//   - ~110 Hz'de kabin rezonansi
//   - ~450 Hz civarinda hafif cukur ("kutu" sesini azaltir)
//   - ~2.5 kHz'de presence tepesi
//   - ~5 kHz ustu dik duser (gitar hoparloru tiz uretmez; distortion
//     cizirtisini asil kesen bu)
// Bu filtre zincirine tek bir darbe (impulse) verip cikisini kaydederek IR
// elde ediyoruz. Iyi bir IR dosyasi her zaman daha gercekci duyulur.
juce::AudioBuffer<float> createBuiltInCabImpulse (double sampleRate);
