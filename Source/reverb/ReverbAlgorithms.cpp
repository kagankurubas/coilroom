#include "reverb/FdnReverb.h"
#include "reverb/PlateReverb.h"

// Tip voicing'leri. Trim'ler: ayni gurultu girisinde (decay 2.5 sn) uc tip de
// girisle ~ayni wet seviyesini verecek sekilde ReverbTests raporuyla esitlendi.
namespace
{
    //                                 size  diffusion modMs early  spacing trimDb
    const FdnReverb::Voicing room    { 0.42f, 0.60f,   0.15f, 0.50f, 1.0f,  -4.3f };
    const FdnReverb::Voicing hall    { 1.00f, 0.70f,   0.25f, 0.18f, 2.2f,  -2.2f };

    //                                 bandwidthHz modDepth modHz trimDb
    const PlateReverb::Voicing vintage { 7000.0f,  2.0f,    0.6f, 2.3f };
}

std::vector<ReverbAlgorithmEntry> createReverbAlgorithms()
{
    std::vector<ReverbAlgorithmEntry> algorithms;
    algorithms.push_back ({ "Room",    std::make_unique<FdnReverb> (room) });
    algorithms.push_back ({ "Hall",    std::make_unique<FdnReverb> (hall) });
    algorithms.push_back ({ "Vintage", std::make_unique<PlateReverb> (vintage) });
    return algorithms;
}
