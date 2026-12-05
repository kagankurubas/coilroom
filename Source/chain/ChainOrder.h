#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <cstdint>

// Zincirdeki bloklarin sirasi: order[pozisyon] = blok index'i.
//
// En fazla 16 blok; her index 4 bit'e sigdigi icin tum sira tek bir uint64'e
// paketlenir. Bu sayede GUI thread yeni sirayi tek bir std::atomic<uint64_t>
// store'u ile audio thread'e lock'suz iletebilir (bkz. EffectChain).
class ChainOrder
{
public:
    static constexpr int maxBlocks = 16;

    ChainOrder() = default;

    static ChainOrder identity (int numBlocks) noexcept
    {
        jassert (numBlocks >= 0 && numBlocks <= maxBlocks);
        ChainOrder result;
        result.numBlocks = juce::jlimit (0, maxBlocks, numBlocks);
        for (int i = 0; i < result.numBlocks; ++i)
            result.order[(size_t) i] = (std::uint8_t) i;
        return result;
    }

    int size() const noexcept { return numBlocks; }

    // Verilen pozisyondaki blok index'i.
    int operator[] (int position) const noexcept
    {
        jassert (position >= 0 && position < numBlocks);
        return order[(size_t) position];
    }

    // Blok index'inin zincirdeki pozisyonu, yoksa -1.
    int positionOf (int blockIndex) const noexcept
    {
        for (int i = 0; i < numBlocks; ++i)
            if (order[(size_t) i] == blockIndex)
                return i;
        return -1;
    }

    // fromPosition'daki blogu cikarip toPosition'a (sonuc listesindeki yeri) koyar.
    ChainOrder withMove (int fromPosition, int toPosition) const noexcept
    {
        auto result = *this;

        if (fromPosition < 0 || fromPosition >= numBlocks
            || toPosition < 0 || toPosition >= numBlocks
            || fromPosition == toPosition)
            return result;

        auto first = result.order.begin();

        if (fromPosition < toPosition)
            std::rotate (first + fromPosition, first + fromPosition + 1, first + toPosition + 1);
        else
            std::rotate (first + toPosition, first + fromPosition, first + fromPosition + 1);

        return result;
    }

    // 0..size-1 arasinin bir permutasyonu mu?
    bool isValid() const noexcept
    {
        if (numBlocks < 0 || numBlocks > maxBlocks)
            return false;

        std::array<bool, maxBlocks> seen {};
        for (int i = 0; i < numBlocks; ++i)
        {
            const auto index = order[(size_t) i];
            if (index >= numBlocks || seen[index])
                return false;
            seen[index] = true;
        }
        return true;
    }

    std::uint64_t pack() const noexcept
    {
        std::uint64_t packed = 0;
        for (int i = 0; i < numBlocks; ++i)
            packed |= (std::uint64_t) (order[(size_t) i] & 0x0f) << (4 * i);
        return packed;
    }

    static ChainOrder unpack (std::uint64_t packed, int numBlocks) noexcept
    {
        ChainOrder result;
        result.numBlocks = juce::jlimit (0, maxBlocks, numBlocks);
        for (int i = 0; i < result.numBlocks; ++i)
            result.order[(size_t) i] = (std::uint8_t) ((packed >> (4 * i)) & 0x0f);
        return result;
    }

    bool operator== (const ChainOrder&) const noexcept = default;

    //==============================================================================
    // State kaydi icin: index yerine blok ID'leri yazilir ("gate,drive,amp,...").
    // Boylece ileride yeni blok eklense de eski projeler dogru yuklenir.
    juce::String toString (const juce::StringArray& blockIds) const
    {
        juce::StringArray ids;
        for (int i = 0; i < numBlocks; ++i)
            ids.add (blockIds[order[(size_t) i]]);
        return ids.joinIntoString (",");
    }

    // Bilinmeyen ID'leri ve tekrarlari atlar. Kayitta olmayan bloklar (sonradan
    // eklenmis yeni bloklar, or. "cab") varsayilan siradaki bir onceki blogun
    // hemen arkasina yerlesir: eski projede amp'in ardina eklenen cab, zincirin
    // sonuna degil amp'in arkasina gelir. blockIds varsayilan siradadir.
    // Sonuc her zaman gecerli bir permutasyondur.
    static ChainOrder fromString (const juce::String& text, const juce::StringArray& blockIds)
    {
        ChainOrder result;
        std::array<bool, maxBlocks> used {};
        const auto count = juce::jmin (blockIds.size(), maxBlocks);

        for (const auto& token : juce::StringArray::fromTokens (text, ",", {}))
        {
            const auto index = blockIds.indexOf (token.trim());
            if (index >= 0 && index < count && ! used[(size_t) index])
            {
                used[(size_t) index] = true;
                result.order[(size_t) result.numBlocks++] = (std::uint8_t) index;
            }
        }

        // Artan index sirasiyla gidildigi icin (index - 1) her zaman zaten listede.
        for (int index = 0; index < count; ++index)
        {
            if (used[(size_t) index])
                continue;

            const auto insertAt = index == 0 ? 0 : result.positionOf (index - 1) + 1;
            auto first = result.order.begin();
            std::move_backward (first + insertAt, first + result.numBlocks, first + result.numBlocks + 1);
            result.order[(size_t) insertAt] = (std::uint8_t) index;
            ++result.numBlocks;
            used[(size_t) index] = true;
        }

        return result;
    }

private:
    std::array<std::uint8_t, maxBlocks> order {};
    int numBlocks = 0;
};
