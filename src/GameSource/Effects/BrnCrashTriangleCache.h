#ifndef GAMESOURCE_EFFECTS_BRNCRASHTRIANGLECACHE_H
#define GAMESOURCE_EFFECTS_BRNCRASHTRIANGLECACHE_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector3Plus (BrnCrashLineTriangleCacheFormat)

// ============================================================================
// GameSource/Effects/BrnCrashTriangleCache.h
//
// BrnEffects::BrnCrashTriangleCache -- the effects module's cache of the world
// triangles the crashing player car is grinding over (EffectsModule::
// HandlePlayerTriangleCache @0x82296EA0 feeds it from the scene manager's
// triangle-cache interface; the crash-debris integrator reads it:
// BrnDebrisArrayLite::UpdateBucket @0x82C08410 -> CollideWithTriangleCache).
//
// 2026-09-02 (tyre-mark wave): the type used to live at the top of
// BrnCrashTriangleCache.cpp. EffectsModule embeds it BY VALUE
// (DWARF EffectsModule.h:621 `BrnCrashTriangleCache mCrashTriangleCache`, X360
// +0x2D400, constructed by EffectsModule::Construct @0x8228FE98), so the
// declarations moved here. Bodies stay in the .cpp (Construct @0x8227B240,
// AddTriangles @0x8228CDA8, CheckForDuplicateTriangles @0x822847B0,
// InsertTriangleIntoCache @0x8227B2D0, CollideWithTriangleCache @0x822849B8).
//
// 2026-09-23 (crash parity FX-FX, G09-D1..D6): the incoming batch type is the REAL
// CgsGeometric::Triangle4 (0xE0 bytes, DWARF h:123, PS3 mangled
// _ZN10BrnEffects21BrnCrashTriangleCache12AddTrianglesEPKN12CgsGeometric9Triangle4Ej). The
// local 0xA0-byte `BrnEffects::Triangle4` fork (9 vertex lanes + "mSurfaceTags" at +0x90,
// which is the real mValidMasks) and its `BrnEffects::CollisionTag` helper are gone; see
// the .cpp banner for what the fork did to every batch after the first.
// ============================================================================

namespace CgsGeometric
{
    // Pointer-only use here (AddTriangles' batch array). A forward declaration keeps
    // CgsTriangle4.h out of EffectsModule.h / BrnDispatchThreadInputBuffer.h, which embed
    // this cache by value; the .cpp includes the full type.
    struct Triangle4;
}

namespace BrnEffects
{
    static const u32 KU_MAX_NUMBER_PACKED_TRIANGLES = 48;   // DWARF BrnCrashTriangleCache.h:29

    // DWARF BrnCrashTriangleCache.h:42-61 -- one debris line segment handed to
    // CollideWithTriangleCache (X360 stride 0x30: `addi r11, r11, 0x30` @0x82284EC8).
    // BrnDebrisArrayLite::UpdateBucket seeds mLineIntersectNormalPlusLineParms with
    // {0, 0, 0, 1.0} (0x82C087AC..0x82C087C8); CollideWithTriangleCache overwrites it with the
    // unit normal (xyz) and line parameter (w) of the nearest front-facing hit whose parameter
    // is below the current w. (The DWARF also declares an inline `Initialise(Vector3, Vector3)`
    // at h:49; no X360 ledger row attests it, so it is not declared here.)
    struct BrnCrashLineTriangleCacheFormat
    {
        // DWARF h:49; ARTIST expands it in the debris job (0x82C08790..0x82C087C8).
        void Initialise(Vector3::InParam lLineStart, Vector3::InParam lLineEnd)
        {
            mLineStartPosition = lLineStart;
            mLineEndPos        = lLineEnd;
            mLineIntersectNormalPlusLineParms.SetZero();
            mLineIntersectNormalPlusLineParms.SetPlus(rw::math::vpu::GetVecFloat_One());
        }

        Vector3     mLineStartPosition;                 // h:59  +0x00
        Vector3     mLineEndPos;                        // h:60  +0x10
        Vector3Plus mLineIntersectNormalPlusLineParms;  // h:61  +0x20  xyz = normal, w = line param
    };

    // DWARF BrnCrashTriangleCache.h:65-98: four triangles, one per lane.
    struct BrnCrashTrianglePackedFormat
    {
        Vector4 mVertexHash;    // h:86  +0x00
        Vector4 mVertex0X;      // h:88  +0x10
        Vector4 mVertex0Y;
        Vector4 mVertex0Z;
        Vector4 mVertex1X;      // h:92  +0x40
        Vector4 mVertex1Y;
        Vector4 mVertex1Z;
        Vector4 mVertex2X;      // h:96  +0x70
        Vector4 mVertex2Y;
        Vector4 mVertex2Z;

        // h:70, inlined by BrnCrashTriangleCache::Construct (0x8227B28C..0x8227B2B4).
        void Clear()
        {
            mVertexHash.SetZero();
            mVertex0X.SetZero();
            mVertex0Y.SetZero();
            mVertex0Z.SetZero();
            mVertex1X.SetZero();
            mVertex1Y.SetZero();
            mVertex1Z.SetZero();
            mVertex2X.SetZero();
            mVertex2Y.SetZero();
            mVertex2Z.SetZero();
        }
    };

    // DecFIGS declares this cache itself 128-byte aligned (UDT sda=8): its
    // 48 records and three counters occupy 0x1E0C bytes and the type rounds to
    // 0x1E80. ARTIST embeds it at EffectsModule+0x2D400 and dispatch+0x3B00.
    struct CGS_ALIGN(128) BrnCrashTriangleCache
    {
        void Construct();
        // DWARF h:113 (PS3 definition BrnCrashTriangleCache.cpp:63): empties the counters and leaves the packed triangles.
        // Inlined in EffectsModule::HandleGameActions (0x822972D0..0x822972D8) and HandlePlayerTriangleCache.
        void Reset();
        // DWARF h:123. lnNum4Triangles counts Triangle4 BATCHES (four triangles each).
        void AddTriangles(const CgsGeometric::Triangle4* lpInTriangles, u32 lnNum4Triangles);
        void ResetAndPrimeCache(const CgsGeometric::Triangle4* const lpInTriangles, const u32 lnNum4Triangles);   // DWARF h:118
        // DWARF h:127 -- inline on the console: the debris integrator sub_82C08410 reads the count
        // word straight (`lwz r11, 0x1E00(r18) ; cmplwi r11, 0` @0x82C0886C) before it collides.
        bool IsEmpty() const { return mnNumberOfPackedTriangles == 0; }
        // DWARF h:135 (const: PS3 _ZNK...24CollideWithTriangleCache... @0xE0ADC).
        void CollideWithTriangleCache(BrnCrashLineTriangleCacheFormat* lpLinesToTest, u32 luNumberLines) const;
        // DWARF h:155. lpbAddTriangleBool[i] == true means "do NOT add triangle i" (the console
        // seeds its found-mask with all-ones for a true byte, 0x822847D8..0x82284830); the DWARF
        // name reads the other way round.
        void CheckForDuplicateTriangles(BrnCrashTrianglePackedFormat* lpaPackedTriangles, bool* lpbAddTriangleBool);
        void InsertTriangleIntoCache(BrnCrashTrianglePackedFormat* lpPackedTriangle);   // DWARF h:150

    private:
        void CalculateHashForPackedTriangle(BrnCrashTrianglePackedFormat* lpPackedTriangle);   // DWARF h:146

        BrnCrashTrianglePackedFormat maPackedTriangles[KU_MAX_NUMBER_PACKED_TRIANGLES];   // h:158  +0x0000
        u32 mnNumberOfPackedTriangles;                                                     // h:160  +0x1E00
        u32 mnNextPackedTriangleToFill;                                                    // h:161  +0x1E04
        u32 mnNextComponentToFill;                                                         // h:162  +0x1E08
    };

    CGS_STATIC_ASSERT((sizeof(BrnCrashTriangleCache) == 0x1E80), "BrnCrashTriangleCache size drift");
    CGS_STATIC_ASSERT((__alignof(BrnCrashTriangleCache) == 128), "BrnCrashTriangleCache alignment drift");
}

#endif // GAMESOURCE_EFFECTS_BRNCRASHTRIANGLECACHE_H
