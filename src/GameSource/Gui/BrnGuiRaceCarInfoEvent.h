#pragma once

// ===================================================================================
// BrnGui::GuiRaceCarInfoEvent  -- owning header
//   b5-decomp/src/GameSource/Gui/BrnGuiRaceCarInfoEvent.h
//
// The per-frame "race car info" GUI event: a fixed set of E_ACTIVE_RACE_CAR_INDEX_COUNT
// (8) entries, one per active race car, that BrnGameModule::BridgeWorldVehicleDataToGui
// fills from the world vehicle data. Each entry carries a position, a rival id and five
// per-entry flag bytes.
//
// Members are DWARF's (BrnGuiEventTypeDefs.h:1923..:1930: mav3CarPositions Vector3[8],
// mauRivalID CgsID[8], the five bool[8] arrays, miCarUsedCount). ARTIST orders the count
// ahead of the flag arrays, which DWARF's declaration order does not show: Construct 0x823A7658
// stores the count at +0xC0 and the flag bytes from +0xC4; DoWorstCase 0x823A6BB8 writes the same
// offsets.
//   mav3CarPositions[8] @0x00..0x7F  (16-byte vectors; Construct stvx128 zero, stride 16)
//   mauRivalID[8]       @0x80..0xBF  (8-byte; Construct std 0, stride 8)
//   miCarUsedCount      @0xC0        (word; Construct stw 0; DoWorstCase sets 8)
//   mabCarsUsed[8]      @0xC4..0xCB  (byte; Construct stb 0, stride 1; DoWorstCase sets 1)
//   mabConnecting[8]    @0xCC..0xD3  (byte; Construct stb 0, stride 1; DoWorstCase sets 0)
//   mabDisconnected[8]  @0xD4..0xDB  (byte; Construct stb 0, stride 1; DoWorstCase sets 0)
//   mabIsInRange[8]     @0xDC..0xE3  (byte; DoWorstCase sets 1; not touched by Construct)
//   mabIsCrashing[8]    @0xE4..0xEB  (byte; DoWorstCase sets 0; not touched by Construct)
// ===================================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"                 // Vector3 / Vector4
#include "GameSource/BurnoutConstants.h"    // E_ACTIVE_RACE_CAR_INDEX_COUNT

namespace BrnGui
{
    class GuiRaceCarInfoEvent
    {
    public:
        // Entry count == number of active race cars (BurnoutConstants.h).
        static const s32 KI_NUM_ENTRIES = E_ACTIVE_RACE_CAR_INDEX_COUNT; // 8
        // ARTIST BSS 0x82FB508B; written by GuiDebugComponent::UpdateWorstCaseHUD.
        static bool msbForceWorstCase;

        // @ 0x823A7658 (DWARF BrnGuiEventTypeDefs.h:1934; a header member, local liIndex at :7362 of
        // _compile/BrnGameUnity.cpp) -- zero every entry's position, identity and flag bytes, and clear
        // the entry count. Returns `this`.
        //   for (i=0; i<8; ++i) {
        //       stvx128 0   @ mav3CarPositions[i]   (16-byte zero)
        //       std     0   @ mauRivalID[i]         (8-byte zero)
        //       stb     0   @ mabCarsUsed[i], mabConnecting[i], mabDisconnected[i]
        //   }
        //   stw 0 @ miCarUsedCount
        GuiRaceCarInfoEvent* Construct()
        {
            for ( s32 liIndex = 0; liIndex < KI_NUM_ENTRIES; ++liIndex )
            {
                mav3CarPositions[liIndex].SetZero();
                mauRivalID[liIndex] = 0;
                mabCarsUsed[liIndex] = false;
                mabConnecting[liIndex] = false;
                mabDisconnected[liIndex] = false;
            }

            miCarUsedCount = 0;
            return this;
        }

        // @ 0x823A6BB8 (DWARF BrnGuiEventTypeDefs.h:1940; the body is a header member, local
        // leActiveRaceCarIndex at :1953). ARTIST passes the player index in r4 and the
        // Vector3 register in v1. For every active car but the player it places the car beside the
        // player's position, `position + direction * (2 * i) + Vector3(0, 0.1, 0.25) * i`, through the
        // rwmath Vector3 operators (DWARF's call list names Vector3::Vector3, operator*(Vector3, float)
        // twice and operator+(Vector3, Vector3) twice); the XDK fuses each product-and-sum into one
        // vmaddfp. The loop drives the bounds-checked operator++(EActiveRaceCarIndex&, int)
        // (BurnoutConstants.h:39, "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT"), which ARTIST inlines.
        // The three position constants are ARTIST's literals (flt_82001CC0 0.0, flt_82004014 0.1,
        // flt_82003F40 0.25) and the factor 2.0 is flt_82001D9C. Stores in ARTIST's order: used, in range,
        // crashing, disconnected, connecting, then the rival id of entry 0.
        void DoWorstCase(EActiveRaceCarIndex lePlayerRaceCarIndex, Vector3 lv3PlayerDirection)
        {
            for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                  leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                  leActiveRaceCarIndex++ )
            {
                if ( leActiveRaceCarIndex != lePlayerRaceCarIndex )
                {
                    mav3CarPositions[leActiveRaceCarIndex] =
                        mav3CarPositions[lePlayerRaceCarIndex]
                        + lv3PlayerDirection * ( 2.0f * leActiveRaceCarIndex )
                        + Vector3( 0.0f, 0.1f, 0.25f ) * static_cast<float>( leActiveRaceCarIndex );
                    mabCarsUsed[leActiveRaceCarIndex] = true;
                    mabIsInRange[leActiveRaceCarIndex] = true;
                    mabIsCrashing[leActiveRaceCarIndex] = false;
                    mabDisconnected[leActiveRaceCarIndex] = false;
                    mabConnecting[leActiveRaceCarIndex] = false;
                    mauRivalID[leActiveRaceCarIndex] = mauRivalID[0];
                }
            }

            miCarUsedCount = KI_NUM_ENTRIES; // 8
        }

        // AddGuiEvent<GuiRaceCarInfoEvent> @0x823DA738 -> AddEvent(&event, 207, 240).
        s32 GetEventType() const { return 207; }

        // [hud H3b tracking slice 2026-08-25 -- FLAG consumer-named faces] the X360
        // producer (BridgeWorldVehicleDataToGui @0x823E64E8..) fills the entries with raw
        // stores and the cache's case 207 copies the whole record over its mRaceCarInfo
        // SoA (memcpy(cache+0xA020, payload, 240)). On this build both ends go through
        // named faces: the byte copy is not portable (the serialized-slots rule does not
        // apply -- this is a runtime record -- but member-wise is the safe x64 form).
        void SetEntry(s32 liActiveIndex, const Vector4& lv4Position, u64 luIdentity,
                      bool lbUsed, bool lbConnecting, bool lbDisconnected,
                      bool lbInRange, bool lbCrashing)
        {
            mav3CarPositions[liActiveIndex].mV = lv4Position.mV;
            mauRivalID[liActiveIndex]          = luIdentity;
            mabCarsUsed[liActiveIndex]         = lbUsed;         // -> cache maRaceCarUsed
            mabConnecting[liActiveIndex]       = lbConnecting;   // -> maRaceCarConnecting
            mabDisconnected[liActiveIndex]     = lbDisconnected; // -> maRaceCarDisconnected
            mabIsInRange[liActiveIndex]        = lbInRange;      // -> maRaceCarInRange
            mabIsCrashing[liActiveIndex]       = lbCrashing;     // -> maRaceCarCrashing
        }
        void SetNumEntries(s32 liNum) { miCarUsedCount = liNum; }

        const Vector4 GetPosition(s32 liIndex) const  { return Vector4(mav3CarPositions[liIndex].mV); }
        u64  GetIdentity(s32 liIndex) const           { return mauRivalID[liIndex]; }
        s32  GetNumEntries() const                    { return miCarUsedCount; }
        bool GetUsedFlag(s32 liIndex) const           { return mabCarsUsed[liIndex]; }
        bool GetConnectingFlag(s32 liIndex) const     { return mabConnecting[liIndex]; }
        bool GetDisconnectedFlag(s32 liIndex) const   { return mabDisconnected[liIndex]; }
        bool GetInRangeFlag(s32 liIndex) const        { return mabIsInRange[liIndex]; }
        bool GetCrashingFlag(s32 liIndex) const       { return mabIsCrashing[liIndex]; }

        // Public in DWARF (:1923 .. :1930): GuiCache's accessors read mRaceCarInfo's arrays by name.
        Vector3 mav3CarPositions[KI_NUM_ENTRIES];  // @0x00 -- DWARF :1923
        CgsID   mauRivalID[KI_NUM_ENTRIES];        // @0x80 -- DWARF :1924
        s32     miCarUsedCount;                    // @0xC0 -- DWARF :1930
        bool    mabCarsUsed[KI_NUM_ENTRIES];       // @0xC4 -- DWARF :1925
        bool    mabConnecting[KI_NUM_ENTRIES];     // @0xCC -- DWARF :1926
        bool    mabDisconnected[KI_NUM_ENTRIES];   // @0xD4 -- DWARF :1927
        bool    mabIsInRange[KI_NUM_ENTRIES];      // @0xDC -- DWARF :1928
        bool    mabIsCrashing[KI_NUM_ENTRIES];     // @0xE4 -- DWARF :1929
    };
}
