#pragma once

#include "types.hpp"
#include "GameSource/Network/MessageTypes.h"   // EMessageType
#include "GameShared/GameClasses/Network/Packeting/CgsCompressionAndEncryptionUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"  // CgsDev::DebugComponent base (complete type; needed for inheritance)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::PlayerManagerDebugComponent::_QSortMessageAndMax  @ 0x8287F370  (bodied)
//   CgsNetwork::PlayerManagerDebugComponent::OnActivate           @ 0x8287F278  (not yet homed)
//   CgsNetwork::PlayerManagerDebugComponent::DrawRow              @ 0x82893B50  (not yet homed)
//   CgsNetwork::PlayerManagerDebugComponent::DrawBar              @ 0x8288BA28  (not yet verified)
//   CgsNetwork::PlayerManagerDebugComponent::RenderHUD            @ 0x82893C88  (not yet verified)
//
// DebugComponent for the network PlayerManager (bandwidth-usage HUD). Class SHAPE + member
// NAMES from DWARF (CgsNetworkPlayerManagerDebugComponent.h/.cpp); member byte OFFSETS pinned
// to X360 asm.
//
// LAYOUT (X360 offsets, accessed BY NAME): the CgsDev::DebugComponent base occupies
// +0x00..+0x0B, then this class adds its members starting at +0x0C. Offsets cross-checked in
// RenderHUD asm: lwz 0xC (mpPlayerManager), lfs 0x10 (mfMaxBandwidthForGraph),
// lfs 0x14 (mfMaxBandwidth), lbz 0x18 (mbDrawBandwidthUsage), lbz 0x19
// (mbShowUsedRegisteredMessages), lwz 0x1C (miAverageType).
//
// SCOPE: all five functions are bodied in the .cpp. DrawBar's per-bar geometry (the VMX
// splat/subtract/multiply lane chain that scales the value against the virtual-screen width) is
// decoded into scalar float math + the shared debug-HUD helpers (MaybeDrawText / DrawBox /
// DrawLine), store-for-store against the X360 asm.

namespace CgsNetwork
{
    struct PlayerManager;
    struct NetworkPlayer;

}

namespace CgsDev
{
    class Debug2DImmediateRender;
}

namespace CgsNetwork
{
    struct PlayerManagerDebugComponent : public CgsDev::DebugComponent
    {
        // DWARF CgsNetworkPlayerManagerDebugComponent.cpp:53/78/99/122 (out of line; the unity
        // TU inlines them into PlayerManager's Construct / Prepare / Release / Destruct).
        void Construct(PlayerManager* lpPlayerManager);
        void Prepare();
        void Release();
        void Destruct();

        // qsort element: one message type and its max byte count. 8-byte stride (matches the asm
        // qsort SizeOfElements == 8 and the (type@0, bytes@4) field reads).
        struct MessageTypeAndMax
        {
            EMessageType meMessageType;   // +0x00
            s32          miMaxBytes;      // +0x04
        };

    protected:
        // ARTIST vtable 820CE35C: +0x0C -> 827DBBD0, +0x10 -> 827DBBE0.
        const char* GetName() const  { return "PlayerManager"; }
        const char* GetPath() const  { return "Network"; }
        // @0x8287F278 -- register the debug-menu surface (not yet homed).
        virtual void OnActivate();

        // @0x82893C88 -- the player-manager overlay (not yet verified).
        virtual void RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay);

        // @0x82893B50 -- build one message-type row + forward to DrawBar (not yet homed).
        void DrawRow(s32 liBarIndex, s32 liMessageType, s32 liBytesUsedForMessage,
                     NetworkPlayer* lpNetworkPlayer, CgsDev::Debug2DImmediateRender* lpDisplay);

        // @0x8288BA28 -- draw one labelled bandwidth bar (not yet verified).
        void DrawBar(s32 liBarIndex, const char* lpBarText, f32 lfMinValue, f32 lfTargetValue,
                     f32 lfMaxValue, f32 lfActualValue, CgsDev::Debug2DImmediateRender* lpDisplay);

    private:
        // DWARF CgsNetworkPlayerManagerDebugComponent.h:177, inline in DrawRow and RenderHUD.
        // Times 8.0f (0x82004C88), over 1000.0f: ARTIST multiplies by its inverse (0x82013F90, 0.001f; two fmuls at
        // 0x82893D18 / 0x82893D1C), PS3 divides.
        f32 BytesToKiloBits(s32 liBytes) { return (static_cast<f32>(liBytes) * 8.0f) / 1000.0f; }

        // @0x8287F370 -- qsort comparator: order MessageTypeAndMax by miMaxBytes descending.
        static int _QSortMessageAndMax(const void* lpA, const void* lpB);

        // ---- members (byte offsets pinned to the X360 asm; see header note) ----
        PlayerManager* mpPlayerManager;                 // +0x0C
        f32            mfMaxBandwidthForGraph;           // +0x10
        f32            mfMaxBandwidth;                   // +0x14
        bool           mbDrawBandwidthUsage;             // +0x18
        bool           mbShowUsedRegisteredMessages;     // +0x19
        s32            miAverageType;                    // +0x1C
        CompressionAndEncryptionUtils mCompressionUtils; // +0x20, DecFIGS header line 120
    };

    CGS_STATIC_ASSERT((sizeof(PlayerManagerDebugComponent) == 0x24),
                      "PlayerManagerDebugComponent occupies 0x24 native bytes");
}
