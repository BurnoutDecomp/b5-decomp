#pragma once

// CgsInput::InputPads -- the input module's owner of the physical controller pads, the
// per-player/per-port bind tables, and the jolt/rumble force-feedback effect tables.
//
// Recovered from BURNOUT_X360_ARTIST.XEX with member names/types from the DecFIGS DWARF
// (CgsInputPads.h). Every byte offset below is grounded in this TU's assembly
// (CgsInputPads.cpp Construct/Destruct/InitializePads/Prepare/FillRawData/PlayJoltEvent/
// PlayRumbleEvent/ChangeVolumeRumbleEvent/StopRumbleEvent/UpdatePadRumble @0x828E72xx /
// 0x828EFxxx / 0x828DCxxx). The X360 build supports KU_NUMBER_OF_PADS (==4) pads, so the
// per-pad arrays the DWARF dimensions [7] are dimensioned [KU_NUMBER_OF_PADS] here (the
// X360 Construct/InitializePads loops iterate exactly 4 times).
#include "types.hpp"
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"  // CgsInput::KU_NUMBER_OF_PADS, Device::WheelFFSpring
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h" // CgsInput::InputIO event payloads (JoltEffect, OutputBuffer, ...)
#include "GameShared/GameClasses/System/Input/Devices/X360/CgsInputManagerX360.h"
#include "rw/rwcore_structs.h"                                   // rw::IResourceAllocator (Prepare param)

#include <cstddef>   // offsetof (the X360-pinned member-offset static_asserts below)
#include <cstring>   // std::memcpy (SetActionMapping)

// rw::core::controller::DeviceState -- the RenderWare controller device-state record the
// per-port override slots point at. Construct only stores null pointers and no body in this
// TU dereferences the type, so an incomplete forward declaration is sufficient. Promote to
// the real RenderWare layout when the controller-device-state TU lands.
namespace rw { namespace core { namespace controller { struct DeviceState; } } }

namespace CgsInput
{
    // KU_INPUT_MEMORY_BUFFER_SIZE / KU_MAX_NUMBER_OF_JOLT_EFFECTS et al. from the DWARF
    // (CgsInputPads.h:39-42). KU_MAX_NUMBER_OF_JOLT_EFFECTS / KU_MAX_NUMBER_OF_RUMBLE_EFFECTS
    // are the "2 effects per pad" dimension the asm loops (`cmplwi v6, 2`) confirm.
    const u32 KU_INPUT_MEMORY_BUFFER_SIZE          = 4096;
    const u32 KU_INPUT_MEMORY_EXTENDED_BUFFER_SIZE = 8192;
    const u32 KU_MAX_NUMBER_OF_JOLT_EFFECTS        = 2;
    const u32 KU_MAX_NUMBER_OF_RUMBLE_EFFECTS      = 2;

   // the PC pad backend (System/Input/PC/CgsInputPadsPC.h) -- see the friend grant

    // ---- Per-player bind record. maPlayers[player] indexed by player id. -------------------
    // Construct/Destruct write {mbBound=0/false @+0, miPort=-1 @+4} per record, stride 8.
    // PlayJoltEvent reads mbBound (`8*(player+241)` => +1928+8*player) then miPort
    // (`+1932+8*player`) to resolve a player id to its bound physical port.
    struct InputPlayer
    {
        // DWARF CgsInputPlayer.h:44 (InputPads::Construct runs it per player, PS3 0xCFCE04;
        // ARTIST walks the records from +0x788, 0x828EFB0C).
        void Construct()
        {
            mbBound = false;
            miPort  = -1;
        }

        // DWARF CgsInputPlayer.h:64, :68 and :72 (BindPlayerToPort 0x828DBFC0..C8, UnBindPlayer
        // 0x828E7510..0x828E752C).
        s32 GetPort() const { return miPort; }
        void Bind(s32 liPort)
        {
            miPort  = liPort;
            mbBound = true;
        }
        void UnBind()
        {
            mbBound = false;
            miPort  = -1;
        }

        bool mbBound;   // +0x00  set false in Construct/Destruct
        u8   mau8Pad01[3];
        s32  miPort;    // +0x04  resolved physical port, -1 when unbound
    };

    // ---- Per-port bound-player record (DWARF CgsInputPort.h:42). maPorts[port], one s32 each. ---------------
    // InputPads::Update reads it through GetPlayerID (h:83, the sign-extending `slwi r11,r11,0` at 0x828F87D0) and
    // IsBound / IsUnbound (h:67 / :71, the `cmpwi -1` tests); InputPads::Construct / Destruct store -1 into every
    // record (0x828EFB0C.., 0x828EFBF0..) and Bind / UnBind (h:75 / :79) are the BindPlayerToPort / UnBindPlayer stores.
    struct InputPort
    {
        void Construct() { miPlayerID = -1; }
        void Destruct()  { miPlayerID = -1; }
        bool IsBound() const   { return miPlayerID != -1; }
        bool IsUnbound() const { return miPlayerID == -1; }
        void Bind(s32 liPlayerID) { miPlayerID = liPlayerID; }
        void UnBind()             { miPlayerID = -1; }
        s32  GetPlayerID() const  { return miPlayerID; }

    private:
        s32 miPlayerID;   // DWARF h:88; -1 when unbound
    };

    // ============================================================================
    // CgsInput::InputPads -- 0x10D4-byte head + tail flag bytes.
    // ============================================================================
    class InputPads
    {
    public:
        // X360 0x828EFAF0. Zero/seed every per-pad bind + jolt/rumble table, then construct the
        // four physical DeviceX360Pads. (DWARF: void Construct(); the asm returns the last pad's
        // Construct result, which the caller ignores.)
        void Construct();

        // X360 0x828E72C0. Re-prime the jolt/rumble effect tables (times 0.0, ids/priorities -1),
        // mark the pads prepared, enable rumble (mbRumbleEnabled=true) and un-pause (mbRumblePaused
        // =false). Returns mbPrepared. The PS3 build passes a resource allocator; the X360 build
        // does not use it (the asm consumes only `this`).
        bool Prepare(rw::IResourceAllocator* lpInputGeneralAllocator);

        // X360 0x828EFBF0. Reset all per-player/per-port bind records to unbound.
        void Destruct();

        // X360 0x828F8690. Poll pads and publish their mapped actions under the output write lock.
        void Update(InputIO::OutputBuffer* lpOutputBuffer);

        // X360 0x828DC128. Queue a jolt force-feedback effect on the requesting player's pad
        // (resolving player->port). No free slot or already-higher-priority slot => no-op.
        void PlayJoltEvent(const InputIO::PlayJoltEffectEvent& lJoltEvent);

        // X360 0x828DC208. Queue a rumble force-feedback effect (jolt envelope + id + volume).
        void PlayRumbleEvent(const InputIO::PlayRumbleEffectEvent& lRumbleEvent);

        // X360 0x828DC318. Update the volume of an already-playing rumble effect (matched by id).
        void ChangeVolumeRumbleEvent(const InputIO::ChangeVolumeRumbleEffectEvent& lChangeVolumeRumbleEvent);

        // X360 0x828DC3C0. Stop a playing rumble effect (matched by id): clear its slot.
        void StopRumbleEvent(const InputIO::StopRumbleEffectEvent& lStopRumbleEvent);

        // DWARF CgsInputPads.h:88 / X360 0x828DBEF0. Bind a player to a physical port: asserts and
        // returns E_BINDRESULTINVALIDPLAYER / INVALIDPORT past 3, OK when the player already holds
        // this port, PLAYERALREADYBOUND / PORTALREADYBOUND on a conflict, else records both sides.
        EBindResult BindPlayerToPort(s32 liPlayer, s32 liPort);
        // CgsInputPads.h. Release a player's port: INVALIDPLAYER past 3, PLAYERNOTBOUND
        // when it holds none, else clear both sides of the bind and return OK.
        EUnbindResult UnBindPlayer(s32 liPlayer);

        // DWARF CgsInputPads.h:125 (cpp :688, local `int32_t liPort`). No out-of-line copy on the
        // X360: InputModule::ProcessRumbleRequests @0x828FFE50 inlines it at 0x829000C4..0x829000F0 --
        // the three flags, then UpdatePadRumble(port, maPorts[port].GetPlayerID(), lfTimeStep) x4.
        void UpdateRumble(f32 lfTimeStep, bool lbPauseRumble, bool lbEnableRumble, bool lbEnableWheelForceFeedback);
        // DecFIGS CgsInputPads.h:129. The X360 post-world input body copies the two spring words
        // into this member through its embedded InputPads object.
        void SetWheelSpring(const CgsInput::Device::WheelFFSpring& lrSpring);

        // X360 0x823A5F38 (CgsInputPads.h:251) -- homed with the other InputPads methods in CgsInputPads.cpp.
        // Returns the address of the liPortIndex-th physical pad record.
        DeviceX360Pad* GetDebugGamePad(s32 liPortIndex);

        // DWARF CgsInputPads.h:122 `void UpdateMapping(const ActionMapping*, int32_t)`: header-inline (the
        // DWARF has no .cpp entry for it). InputModule::ProcessMappingQueue 0x828E7098 inlines it as a
        // 112-byte memcpy into the addressed pad's mapping row (maaMapping @+0x7B8), once per pad for the
        // broadcast port -1 (four `li r5,0x70 ; bl memcpy` at 0x828E7124..0x828E7140) and once for a single port.
        void UpdateMapping(const InputIO::ActionMapping* lpMapping, s32 liPort)
        {
            std::memcpy(maaMapping[liPort], lpMapping, sizeof(maaMapping[liPort]));
        }

        // DWARF CgsInputPads.h:71. Release the manager when prepared, then each pad; returns mbPrepared (@+0xCFC).
        // ARTIST has no out-of-line copy: InputModule::Release 0x828EF100 inlines it (0x828EF150..0x828EF178).
        bool Release();

    private:
        // X360 0x828E7238. Reset the embedded manager and construct the four pads.
        __declspec(noinline) void InitializePads();

        // X360 0x828E7350. Accumulate the pad's control values and clamped axes.
        void FillRawData(f32* lafNewRawData, InputIO::AnalogueAxisInformation* lpAxisInfo, s32 liPortIndex);   // DWARF h:150

        // X360 0x828EFC58. Per-pad: tick every active jolt + rumble effect through its envelope,
        // accumulate the strongest left/right motor magnitudes, age out finished effects, then
        // push the resulting magnitudes (or the wheel FF spring) to the DeviceX360Pad.
        void UpdatePadRumble(s32 liPort, s32 liPlayer, f32 lfTimeStep);

        // X360 0x828E7618. Evaluate one ADSR-style jolt envelope at lfTime (attack lerp / sustain
        // / release lerp / 0). lEnvelope = {attack, decay, sustain, release, peak, sustainLevel}.
        f32 UpdateJoltEnvelope(const InputIO::JoltEnvelope& lEnvelope, f32 lfTime);

        // DWARF CgsInputPads.h:195 / :199 (cpp :878 locals lfLeftJoltTime / lfRightJoltTime, :901).
        // Both inlined into UpdatePadRumble on the X360: the envelope's ((release + sustain) + decay)
        // + attack, and the larger of the two envelopes (`fcmpu ; bgt` -- the left one only when it is
        // strictly greater).
        f32 GetTotalJoltDuration(const InputIO::JoltEffect& lJoltEffect);
        f32 GetTotalJoltEnvelopeDuration(const InputIO::JoltEnvelope& lJoltEnvelope);

        // Never-called layout pin so any drift in a member offset is a compile error.
        friend void _InputPads_AssertLayout();

        ManagerX360   mInputManager;              // +0x00 .. +0x78 (X360)

        // ---- physical pad devices ----
        DeviceX360Pad maPads[KU_NUMBER_OF_PADS];    // +0x78, stride 0x1C4 => +0x788 (1928)

        // ---- per-player bind table ----
        InputPlayer   maPlayers[KU_NUMBER_OF_PADS]; // +0x788 (1928), stride 8 => +0x7A8 (1960)

        // ---- per-port resolved-player ids ----
        InputPort     maPorts[KU_NUMBER_OF_PADS];         // +0x7A8 (1960), DWARF h:153; -1 when unbound => +0x7B8 (1976)

        // Each of the 28 physical controls can map to four action IDs. -1 means unused.
        InputIO::ActionMapping maaMapping[KU_NUMBER_OF_PADS][InputIO::PadMapping::KI_NUM_ACTION_MAPPINGS]; // +0x7B8

        s32           miCurrentSetOfStates;         // +0x978 (2424) zeroed by Construct

        // ---- per-frame action-down bitmap [2 sets][pads][112 actions] ----
        // Construct memsets 0x380 (896) bytes at +0x97C (2428): 2 * KU_NUMBER_OF_PADS * 112 = 896.
        bool          maaabActionsDown[2][KU_NUMBER_OF_PADS][112]; // +0x97C (2428) => +0xCFC (3324)

        bool          mbPrepared;                   // +0xCFC (3324) Construct=false, Prepare=true

        // ---- per-port device-state override pointers ----
        // X360 POINTER-WIDTH STORAGE: these are `const rw::core::controller::DeviceState*` on the X360
        // (4-byte pointers there), set to null by Construct and never dereferenced by any body in this TU.
        // Modelled as 32-bit slots (not native PC 8-byte pointers) so the following jolt/rumble tables keep
        // their X360 byte offsets (an 8-byte PC pointer array would push maJoltEffects off +0xD10). The
        // OverrideDeviceState setter (own TU) can store an index/handle here; promote when it lands.
        u32 mauOverrideDeviceState[KU_NUMBER_OF_PADS]; // +0xD00 (3328) => +0xD10 (3344); X360 const DeviceState*

        // ---- jolt effect tables [port][effect] (KU_MAX_NUMBER_OF_JOLT_EFFECTS == 2) ----
        InputIO::JoltEffect maJoltEffects[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_JOLT_EFFECTS]; // +0xD10 (3344), 48B => +0xE90 (3728)
        s32 maiJoltEffectPriorities[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_JOLT_EFFECTS];       // +0xE90 (3728) => +0xEB0 (3760)
        f32 mafJoltTime[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_JOLT_EFFECTS];                   // +0xEB0 (3760) => +0xED0 (3792)

        // ---- rumble effect tables [port][effect] (KU_MAX_NUMBER_OF_RUMBLE_EFFECTS == 2) ----
        InputIO::JoltEffect maRumbleEffects[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_RUMBLE_EFFECTS]; // +0xED0 (3792), 48B => +0x1050 (4176)
        f32 mafRumbleTime[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_RUMBLE_EFFECTS];                   // +0x1050 (4176) => +0x1070 (4208)
        f32 mafRumbleVolume[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_RUMBLE_EFFECTS];                 // +0x1070 (4208) => +0x1090 (4240)
        s32 maiRumbleIds[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_RUMBLE_EFFECTS];                    // +0x1090 (4240) => +0x10B0 (4272)
        s32 maiRumbleEffectPriorities[KU_NUMBER_OF_PADS][KU_MAX_NUMBER_OF_RUMBLE_EFFECTS];       // +0x10B0 (4272) => +0x10D0 (4304)

        // ---- rumble / force-feedback enable flags ----
        bool mbRumblePaused;        // +0x10D0 (4304) Construct=false, Prepare=false
        bool mbRumbleEnabled;       // +0x10D1 (4305) Construct=true,  Prepare=true
        bool mbWheelFFEnabled;      // +0x10D2 (4306) Construct=true

        // ---- wheel force-feedback spring (UpdatePadRumble reads mfStrength/mfOffset
        //      at +0x10D4 / +0x10D8 when publishing the wheel FF to a wheel pad) ----
        u8                          mau8Pad10D3[0x10D4 - 0x10D3]; // +0x10D3 align
        CgsInput::Device::WheelFFSpring mWheelFFSpring;           // +0x10D4 (4308)
    };
}

// Layout pin: never-called helper so any drift in a member offset is a compile error.
namespace CgsInput
{
    inline void _InputPads_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(InputPlayer) == 8), "InputPlayer must be 8 bytes");
        CGS_STATIC_ASSERT((offsetof(InputPads, mInputManager)            == 0x00),   "mInputManager @ +0x00");
        CGS_STATIC_ASSERT((offsetof(InputPads, maPads)                  == 0x78),   "maPads @ +0x78");
        CGS_STATIC_ASSERT((offsetof(InputPads, maPlayers)               == 0x788),  "maPlayers @ +0x788 (1928)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maPorts)                 == 0x7A8),  "maPorts @ +0x7A8 (1960)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maaMapping)              == 0x7B8),  "maaMapping @ +0x7B8");
        CGS_STATIC_ASSERT((offsetof(InputPads, miCurrentSetOfStates)    == 0x978),  "miCurrentSetOfStates @ +0x978 (2424)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maaabActionsDown)        == 0x97C),  "maaabActionsDown @ +0x97C (2428)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mbPrepared)              == 0xCFC),  "mbPrepared @ +0xCFC (3324)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mauOverrideDeviceState)  == 0xD00),  "mauOverrideDeviceState @ +0xD00 (3328)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maJoltEffects)           == 0xD10),  "maJoltEffects @ +0xD10 (3344)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maiJoltEffectPriorities) == 0xE90),  "maiJoltEffectPriorities @ +0xE90 (3728)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mafJoltTime)             == 0xEB0),  "mafJoltTime @ +0xEB0 (3760)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maRumbleEffects)         == 0xED0),  "maRumbleEffects @ +0xED0 (3792)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mafRumbleTime)           == 0x1050), "mafRumbleTime @ +0x1050 (4176)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mafRumbleVolume)         == 0x1070), "mafRumbleVolume @ +0x1070 (4208)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maiRumbleIds)            == 0x1090), "maiRumbleIds @ +0x1090 (4240)");
        CGS_STATIC_ASSERT((offsetof(InputPads, maiRumbleEffectPriorities) == 0x10B0), "maiRumbleEffectPriorities @ +0x10B0 (4272)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mbRumblePaused)          == 0x10D0), "mbRumblePaused @ +0x10D0 (4304)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mbRumbleEnabled)         == 0x10D1), "mbRumbleEnabled @ +0x10D1 (4305)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mbWheelFFEnabled)        == 0x10D2), "mbWheelFFEnabled @ +0x10D2 (4306)");
        CGS_STATIC_ASSERT((offsetof(InputPads, mWheelFFSpring)          == 0x10D4), "mWheelFFSpring @ +0x10D4 (4308)");
    }
}
