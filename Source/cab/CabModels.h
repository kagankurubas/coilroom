#pragma once

#include <CabIrData.h>

#include <array>
#include <cstddef>

// Cab blogunun hazir kabinleri: uygulamaya gomulu IR'lar (WAV, assets/ir/).
// Seviyeleri esitlenmistir (assets/ir/prepare_irs.py), model degisince ses
// duzeyi ziplamaz. Lisanslar: CREDITS.md.
//
// SIRA SABIT: "cab_model" parametresi index'i kaydeder (preset'ler, projeler).
// Yeni kabin SONA eklenir.
namespace CabModels
{
    struct Model
    {
        const char* name;       // panelde ve preset referansinda gorunen ad
        const char* source;     // kim kaydetti / uretti (tooltip, docs)
        const void* data;       // WAV dosyasinin baytlari
        std::size_t size;
    };

    inline const std::array<Model, 4>& all()
    {
        static const std::array<Model, 4> models {{
            { "1x12 SM57",   "Zach Weeks: EV TL806 1x12, Crimson SM57 (CC BY-SA 4.0)",
              CabIrData::TL806Crimson57_wav, (std::size_t) CabIrData::TL806Crimson57_wavSize },
            { "1x12 Ribbon", "Zach Weeks: EV TL806 1x12, AEA N22 ribbon (CC BY-SA 4.0)",
              CabIrData::TL806AEAN22_wav, (std::size_t) CabIrData::TL806AEAN22_wavSize },
            { "1x12 Mix",    "Zach Weeks: EV TL806 1x12, SM57 + ribbon (CC BY-SA 4.0)",
              CabIrData::TL806Summed_wav, (std::size_t) CabIrData::TL806Summed_wavSize },
            { "4x12 Grit",   "Darwin's Cat: synthesized 4x12, half-open back (CC BY 4.0)",
              CabIrData::rock024x12grit_wav, (std::size_t) CabIrData::rock024x12grit_wavSize },
        }};
        return models;
    }
}
