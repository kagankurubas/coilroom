#pragma once

#include <juce_core/juce_core.h>

// Turkce arayuz metinleri icin. Kaynak dosyalar UTF-8 derlenir (MSVC /utf-8),
// ama juce::String (const char*) sadece ASCII kabul eder: Turkce karakterli
// literal'ler bu fonksiyondan gecer. Ornek: utf8 ("Gitar girişi").
inline juce::String utf8 (const char* text)
{
    return juce::String::fromUTF8 (text);
}

