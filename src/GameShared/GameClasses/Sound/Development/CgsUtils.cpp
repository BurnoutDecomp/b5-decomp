#include "GameShared/GameClasses/Sound/Development/CgsUtils.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"

namespace Sound
{
namespace Development
{

// DWARF CgsUtils.cpp:219. ARTIST has no copy (nothing calls it, the linker drops it); the statements are the PS3 build's (lines :222..:251).
void Utils::DrawFreqContent(const f32* lpfBins, s32 liNumBins, f32 lfSampleRate, const PointLabel* lpLabels, s32 liNumLabels)
{
    CGS_ASSERT(lpfBins != 0, "lpfBins");                    // :222
    CGS_ASSERT(lpLabels != 0, "lpLabels");                   // :223
    CGS_ASSERT(liNumBins == liNumLabels, "liNumBins == liNumLabels");   // :224

    rw::math::vpu::Vector2 lPos;    // :226
    rw::math::vpu::Vector2 lSize;   // :227
    s32 liIndex;                    // :229
    CgsDev::DebugInterface lDebugInterface;   // :231
    for (liIndex = 0; liIndex < liNumBins; ++liIndex, ++lpLabels)
    {
        f32 lfCoordX = static_cast<f32>(liIndex) / static_cast<f32>(liNumBins) * KF_DRAW_FREQ_CONTENT_TOTAL_WIDTH
                       + KF_DRAW_FREQ_CONTENT_X_BASE;                                   // :234
        f32 lfHeight = lpfBins[liIndex] * KF_DRAW_FREQ_CONTENT_TOTAL_HEIGHT;            // :237
        lPos.Set(lfCoordX, KF_DRAW_FREQ_CONTENT_Y_BASE - lfHeight);
        lSize.Set(KF_DRAW_FREQ_CONTENT_TOTAL_WIDTH / static_cast<f32>(liNumBins), lfHeight);
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, rw::RGBA(0, 255, 0, 175));   // :244
        lfCoordX = static_cast<f32>(liIndex + 1) / static_cast<f32>(liNumBins) * KF_DRAW_FREQ_CONTENT_TOTAL_WIDTH
                   + KF_DRAW_FREQ_CONTENT_X_BASE;                                       // :246
        rw::math::vpu::Vector2 lTextPos(lfCoordX, KF_DRAW_FREQ_CONTENT_Y_BASE);         // :247
        lDebugInterface.Get2dRender().Draw2DText(lpLabels->mpcString, lTextPos, 16.0f, rw::RGBA(255, 255, 255, 255));   // :248
    }
}

} // namespace Development
} // namespace Sound
