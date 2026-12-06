#include "amp/AmpModel.h"
#include "amp/VoicedAmpModel.h"

// Model voicing'leri. Degerler baslangic noktasi: kulakla ince ayar yapilacak.
// Sira = model parametresindeki secenek sirasi; yeni modeller SONA eklenmeli.
//
// trim: 110 Hz / -12 dBFS giriste, knob'lar 5 iken her model ~-12 dBFS RMS
// verecek sekilde olculdu (AmpTests seviye raporu). Distortion'li ses ayni
// RMS'te bile daha yuksek algilanir; son denge kulakla yapilmali.
namespace
{
    //                       inHPF  emphHz  emphDb  gainMin gainMax stages interGain interHPF interLPF bias   midHz  postLPF  trim
    const AmpVoicing clean  { 40.0f,  800.0f, 0.0f,   -6.0f,  18.0f,  1,     0.0f,    20.0f,     0.0f, 0.00f, 800.0f, 9000.0f,  -2.5f };
    const AmpVoicing blues  { 60.0f,  800.0f, 3.0f,    0.0f,  30.0f,  1,     0.0f,    30.0f,     0.0f, 0.15f, 650.0f, 7000.0f,  -8.5f };
    const AmpVoicing crunch { 80.0f, 1000.0f, 4.0f,    6.0f,  36.0f,  2,    12.0f,    60.0f,  9000.0f, 0.20f, 600.0f, 6500.0f, -10.5f };
    const AmpVoicing metal  {120.0f,  900.0f, 6.0f,   12.0f,  42.0f,  3,    14.0f,    90.0f,  7000.0f, 0.10f, 500.0f, 6000.0f,  -9.5f };
}

std::vector<AmpModelEntry> createAmpModels()
{
    std::vector<AmpModelEntry> models;
    models.push_back ({ "Clean",  std::make_unique<VoicedAmpModel> (clean) });
    models.push_back ({ "Blues",  std::make_unique<VoicedAmpModel> (blues) });
    models.push_back ({ "Crunch", std::make_unique<VoicedAmpModel> (crunch) });
    models.push_back ({ "Metal",  std::make_unique<VoicedAmpModel> (metal) });
    return models;
}
