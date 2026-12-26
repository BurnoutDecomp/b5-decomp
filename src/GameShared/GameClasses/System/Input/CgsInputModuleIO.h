#pragma once

// Input-module IO event payloads (the subset the boot-path event queues embed).
// Reconstructed from the DecFIGS DWARF. The input events derive from
// CgsModule::Event (DWARF CgsBaseEventQueue.h:46).
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"   // CgsInput::EBindResult, EUnbindResult, Device::WheelFFSpring
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"           // CgsModule::IOBuffer (lock state; status byte @ +0)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"         // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatusInterface (PreWorld timer snapshot @ +868)

#include <cstring>   // std::memset (PadOutputInformation::Construct)
#include <cstddef>   // offsetof (the X360-pinned member-offset static_asserts in the .cpp)

namespace CgsInput
{
   // PC pad-fill platform leaf (System/Input/PC/CgsInputPadsPC.h)

    // DWARF CgsInputModuleIO.h:69 (the dump prints the name only: internal linkage, value not shown). ARTIST's InputPads::Update
    // tests every action's value against the 0.1f at 0x820F78E4 (0x828F89B4 lfs / 0x828F89CC fcmpu).
    const f32 KF_BUTTONDOWNTHRESHOLD = 0.1f;

namespace InputIO
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    class BaseInputEvent : public CgsModule::Event
    {
    public:
        // DWARF CgsInputModuleIO.h:94 / :98 / :102 (header-inline). DWARF declares miPlayer / miPort private
        // (:105 / :106); the tree's writers outside this class still assign them directly, so they stay public
        // until those writers move to Construct (BrnRumbleManager, BrnGameStateInviteManager, BrnGameModule and
        // the GameBridge files are other lanes').
        void Construct(s32 liPlayer, s32 liPort)
        {
            miPlayer = liPlayer;
            miPort = liPort;
        }
        s32 GetPlayer() const { return miPlayer; }
        s32 GetPort() const { return miPort; }

        s32 miPlayer;
        s32 miPort;
    };

    struct BaseRumbleEvent : public BaseInputEvent
    {
        // DWARF CgsInputModuleIO.h:465, header-inline.
        void Construct(s32 liPlayer, s32 liPort, s32 liRumblePriority)
        {
            BaseInputEvent::Construct(liPlayer, liPort);
            miRumblePriority = liRumblePriority;
        }

        s32 miRumblePriority;
    };

    struct JoltEnvelope
    {
        f32 mfAttackTime;
        f32 mfDecayTime;
        f32 mfSustainTime;
        f32 mfReleaseTime;
        f32 mfPeakSpeedValue;
        f32 mfSustainSpeedValue;
    };

    struct JoltEffect
    {
        JoltEnvelope mLowFreqJoltData;
        JoltEnvelope mHighFreqJoltData;
    };

    class BindResult : public BaseInputEvent
    {
    public:
        CgsInput::EBindResult meResultCode;
    };

    class UnBindResult : public BaseInputEvent
    {
    public:
        CgsInput::EUnbindResult meResultCode;
    };

    class ChangeVolumeRumbleEffectEvent : public BaseInputEvent
    {
    public:
        // DWARF CgsInputModuleIO.h:575, header-inline. ARTIST 0x82378F0C..0x82378FAC stores the id and the volume
        // before it copies the effect.
        void Construct(s32 liPlayer, s32 liPort, const JoltEffect& lJoltEffect, s32 liRumbleId, f32 lfRumbleVolume)
        {
            BaseInputEvent::Construct(liPlayer, liPort);
            miRumbleId     = liRumbleId;
            mfRumbleVolume = lfRumbleVolume;
            mJoltEffect    = lJoltEffect;
        }

        JoltEffect mJoltEffect;
        s32        miRumbleId;
        f32        mfRumbleVolume;
    };

    class PlayJoltEffectEvent : public BaseRumbleEvent
    {
    public:
        // DWARF CgsInputModuleIO.h:523, header-inline.
        void Construct(s32 liPlayer, s32 liPort, s32 liRumblePriority, const JoltEffect& lJoltEffect)
        {
            BaseRumbleEvent::Construct(liPlayer, liPort, liRumblePriority);
            mJoltEffect = lJoltEffect;
        }

        JoltEffect mJoltEffect;
    };

    class PlayRumbleEffectEvent : public PlayJoltEffectEvent
    {
    public:
        // DWARF CgsInputModuleIO.h:549, header-inline.
        void Construct(s32 liPlayer, s32 liPort, s32 liRumblePriority, const JoltEffect& lJoltEffect, s32 liRumbleId,
                       f32 lfRumbleVolume)
        {
            PlayJoltEffectEvent::Construct(liPlayer, liPort, liRumblePriority, lJoltEffect);
            miRumbleId     = liRumbleId;
            mfRumbleVolume = lfRumbleVolume;
        }

        s32 miRumbleId;
        f32 mfRumbleVolume;
    };

    class StopRumbleEffectEvent : public BaseInputEvent
    {
    public:
        // DWARF CgsInputModuleIO.h:606, header-inline.
        void Construct(s32 liPlayer, s32 liPort, s32 liRumbleId)
        {
            BaseInputEvent::Construct(liPlayer, liPort);
            miRumbleId = liRumbleId;
        }

        s32 miRumbleId;
    };

    // ------------------------------------------------------------------------
    // IO payload buffers (subset). MINIMAL-SLICE NOTE (follows BrnGameStateModuleIO.h
    // precedent): only the members the lock-guarded Get* accessors touch are modelled,
    // each pinned to its exact X360 byte offset. The lock-guarded accessors assert the
    // IOBuffer lock (read bit4 / write bit3) then return &member-at-offset. Tail/untouched
    // members (PadOutputInformation[7], the PreWorld rumble queues + Timer/bool flags,
    // WheelFFSpring) are left to each buffer's own full-reconstruction TU.
    // ------------------------------------------------------------------------

    // ---- PostWorldInputBuffer (DWARF CgsInputModuleIO.h:776) ----------------
    //   GetBindRequestQueue() const -> X360 0x828E6A88, read-lock,  this+4
    //   GetPadMappingQueue()  const -> X360 0x828E6BD8, read-lock,  this+156
    //   GetWheelFFSpring()    const -> X360 0x828E6C80, read-lock,  this+632
    //   SetWheelFFSpring()          -> X360 0x823B0F80, write-lock, this+632 (copies 2 words)
    struct PostWorldInputBuffer : public CgsModule::IOBuffer
    {
        typedef CgsModule::EventQueue<BaseInputEvent, 8> BindRequestQueue;    // 76B
        typedef CgsModule::EventQueue<BaseInputEvent, 8> UnBindRequestQueue;  // 76B
        // Four slots on this build: PostWorldInputBuffer::Construct runs
        // EventQueue<PadMapping,4>::Construct on this queue (the original header's 7 is the other platform's count).
        typedef CgsModule::EventQueue<PadMapping,     4> PadMappingQueue;

        // ARTIST 0x828F8578 / 0x828EF880. The stack calls this derived lifecycle;
        // the base-only lifecycle does not bind the three queues' inline storage.
        void Construct();
        void Destruct();

        const BindRequestQueue*   GetBindRequestQueue() const;   // 0x828E6A88
        const UnBindRequestQueue* GetUnBindRequestQueue() const; // read-lock, this+80
        const PadMappingQueue*    GetPadMappingQueue() const;    // 0x828E6BD8

        // Write-locked request posts. A bind request is the
        // {player, port} pair, an unbind request the player with port 0; a mapping request
        // copies the caller's action-mapping table for the given port (-1 == every pad).
        void PostBindRequest(s32 liPlayer, s32 liPort);
        void PostUnbindRequest(s32 liPlayer);
        void PostMappingRequest(const ActionMapping* lpMapping, s32 liPortId);

        // X360 0x828E6C80 - read-lock accessor returning the published wheel FFB spring (this+632).
        const CgsInput::Device::WheelFFSpring* GetWheelFFSpring() const;      // 0x828E6C80
        // X360 0x823B0F80 - write-lock accessor that copies a WheelFFSpring into the buffer (this+632).
        void SetWheelFFSpring(const CgsInput::Device::WheelFFSpring& lSpring); // 0x823B0F80

        // Console member offsets are this+4 / +80 / +156 / +632 (the WheelFFSpring at +632 = 0x278:
        // 156 + 12 + 4 * 116). The PC model's byte offsets differ because BaseEventQueue::mpEvents is a
        // pointer (4 bytes on the console, 8 on x64), so each queue is wider here. These buffers are
        // engine-internal (allocated/exchanged via CgsModule::IOBufferStack, never serialised), so the
        // contract is the typed member each accessor returns under the asserted lock direction, in the
        // console's member order.
    private:
        BindRequestQueue   mBindRequestQueue;    // X360 this+4
        UnBindRequestQueue mUnBindRequestQueue;  // X360 this+80
        PadMappingQueue    mPadMappingQueue;     // console this+156
        CgsInput::Device::WheelFFSpring mWheelFFSpring; // console this+632 (=0x278)
    };

    // ------------------------------------------------------------------------
    // PadOutputInformation is the per-pad input/output record the input module publishes for
    // each connected pad. GetPadInfo(port) returns &maPadOutputInformation[port]; the game's
    // controller bridges (BrnGame::BrnGameModule::BridgeControllerTo*) read this record by field.
    //
    // ADDITIVE GROW (was an opaque u8[932] placeholder). The fields named below are exactly the
    // ones the bridge funcs + SetButtonPressed + MapActionInfoToDebugController read, each pinned
    // to its X360 byte offset; the full action table reaches the fixed record size, leaving
    // only the final three bytes explicit padding. The maPadOutputInformation[7]
    // array offsets do not move. FLAG: the precise semantics of most fields (axis identities,
    // which action each ActionInfo slot is) are not DWARF/reference-attested -- they are named from
    // their bridge usage (analogue stick deflections, per-action {value,status} pairs, the
    // controller connection/state/user-index tail). Promote field names as more callers land.
    //
    // ActionInfo is the per-action {value, status} pair the bridges index as `&record.maActionInfo[k]`
    // (X360 `v15 = padRecord + 0x18; v15[2*k]`). The action-index tables map a GUI/world action id k
    // to a slot; status bit0 == held this frame, bit1 == pressed this frame, bit2 == released this
    // frame (the &1 / >>1&1 / >>2&1 tests across the bridges + SetButtonPressed). The block also holds
    // the two analogue stick deflections at its head (the >0.25 / >0.1 magnitude tests).
    struct ActionInfo
    {
        // DWARF CgsInputModuleIO.h:249 (header-inline): the cleared pair. ARTIST inlines it into
        // OutputBuffer::Construct 0x828F85E0 as `lfs f0,0x1cc0(r11)` (0x82001CC0 = 0.0f) / `stfs f0,0(r11)` /
        // `stw r8,4(r11)`, one pair per element (0x828F8650..0x828F8664).
        void Construct()
        {
            mfValue = 0.0f;
            muStatus = 0;
        }

        // DWARF CgsInputModuleIO.h:253..:277 (header-inline), the status bits InputPads::Update sets: ARTIST stores them
        // as `ori r9,r9,1` / `rlwinm r9,r9,0,0,0x1e` (down / up, bit 0), `ori 2` / `rlwinm 0,0x1f,0x1d` (pressed /
        // not pressed, bit 1) and `ori 4` / `rlwinm 0,0x1e,0x1c` (released / not released, bit 2): 0x828F89F4..0x828F8A78.
        void SetAsUp()          { muStatus &= ~1u; }                         // :253
        void SetAsDown()        { muStatus |= 1u; }                          // :257
        void SetAsPressed()     { muStatus |= 2u; }                          // :261
        void SetAsNotPressed()  { muStatus &= ~2u; }                         // :265
        void SetAsReleased()    { muStatus |= 4u; }                          // :269
        void SetAsNotReleased() { muStatus &= ~4u; }                         // :273
        void SetValue(f32 lfValue) { mfValue = lfValue; }                    // :277

        // DWARF CgsInputModuleIO.h:281..297. Each reads one status bit as a shifted single-bit
        // field: ARTIST tests the pressed bit as `rlwinm rN, rN, 31, 31, 31` ((x >> 1) & 1), e.g.
        // BrnGameModule::DoUpdate_Effects 0x823DD18C and QueryRequestDoStepFrame 0x823C55D8.
        bool IsDown() const     { return (muStatus & 1) != 0; }          // :285
        bool IsPressed() const  { return ((muStatus >> 1) & 1) != 0; }   // :289
        bool IsReleased() const { return ((muStatus >> 2) & 1) != 0; }   // :293
        f32  GetValue() const   { return mfValue; }                      // :297

        f32 mfValue;    // +0x00 analogue / axis magnitude for this action slot
        u32 muStatus;   // +0x04 bit0 held, bit1 pressed-this-frame, bit2 released-this-frame
    };

    // DWARF CgsInputModuleIO.h:315: the pad's analogue axes. The DWARF build (PS3) holds ten (`float32_t mafAxisValue[10]`,
    // h:333); the X360 record is narrower: ARTIST's six-axis loops (InputPads::FillRawData 0x828E7350, the six zero
    // words OutputBuffer::Construct 0x828F85E0 stores at 0x828F863C) and the 0x18-byte lead before the action table
    // give six. Construct (h:319) is the six integer-zero stores; GetValue / SetValue (h:324 / h:329) are plain
    // element accesses (ARTIST's FillRawData reads `lfs f13,0(r29)` and stores `stfs f0,0(r29)` through a walking pointer).
    struct AnalogueAxisInformation
    {
        void Construct()
        {
            std::memset(mafAxisValue, 0, sizeof(mafAxisValue));
        }

        f32 GetValue(EPadAxis leAxis) const { return mafAxisValue[leAxis]; }

        void SetValue(EPadAxis leAxis, f32 lfValue) { mafAxisValue[leAxis] = lfValue; }

        f32 mafAxisValue[E_PADAXIS_COUNT];   // DWARF h:333 (count 6 on X360)
    };

    // ⭐ 2026-08-11 (driving-input wave) -- THE DWARF NAMES ARE NOW KNOWN and they confirm the
    // byte layout below exactly. references/DecFIGS/dwarfdump/GameShared/GameClasses/System/
    // Input/CgsInputModuleIO.h:345 declares
    //     struct PadOutputInformation {
    //         AnalogueAxisInformation mAxisInfo;      // float32_t mafAxisValue[N]
    //         ActionInfo              maActions[N2];
    //         int32_t                 miPlayerId;
    //         CgsInput::Device::EType meControllerType;
    //         bool                    mbPadIdle;
    //     };
    // The DWARF is the PS3 build (N=10 axes, N2=136 actions); the X360 build is narrower and
    // its counts fall out of the attested 932-byte (0x3A4) stride and the bridges' +0x18 action
    // base: N = 6 axes (0x18/4) and N2 = 112 actions, since 0x18 + 112*8 = 0x398 and the three
    // tail members then close the record at 0x3A4. So the three tail fields below are, by name:
    //     +0x398 muConnectionWord  == miPlayerId        (GetPadInfoForPlayer0's "== 0" gate is
    //                                                    "this pad is bound to player 0")
    //     +0x39C meControllerState == meControllerType  (CgsInput::Device::EType; the "== 2"
    //                                                    tests in the bridges are the WHEEL arm)
    //     +0x3A0 mbDisconnected    == mbPadIdle         (set by InputPads::Update's SetPadIdle)
    // and the six leading floats are CgsInput::EPadAxis (CgsInputDevicePS3Pad.h:84):
    //     0 E_PADAXIS_0_X, 1 E_PADAXIS_0_Y (left stick), 2 E_PADAXIS_1_X, 3 E_PADAXIS_1_Y
    //     (right stick), 4 E_WHEELAXIS_STEERING, 5 E_WHEELAXIS_PEDALS -- the last two written
    //     only by DeviceX360Pad::Update's wheel arm, which is why the bridges read mfAxis10 /
    //     mfAxis14 exclusively under their meControllerState == 2 branches.
    // The existing maActionInfo member name remains for current consumers. The full 112-entry
    // table occupies the X360 span +0x18..+0x398 and leaves the three named tail offsets unchanged.
    struct PadOutputInformation
    {
        // ---- leading analogue axes ---------------------------------------------------------------
        // DWARF CgsInputModuleIO.h:391 (private there; kept public for the offsetof pin in CgsInputModuleIO.cpp):
        // the six X360 axes, read through GetAxisInfo() (h:362 / h:366) by the bridges and filled by
        // InputPads::FillRawData. The GUI bridge forwards {0_X,0_Y} and {1_X,1_Y} as GuiEventControllerAxis,
        // the world bridge maps 0_X through the steering response curve, and SetButtonPressed tests
        // |0_X|>0.25 && |1_Y?|>0.25 for the both-sticks-deflected flag.
        AnalogueAxisInformation mAxisInfo;   // +0x00 .. +0x17
        // ---- per-action {value,status} table @ +0x18 ---------------------------------------------
        // 112 entries (8-byte stride) spanning +0x18..+0x398. Indexed by-name via maActionInfo[k];
        // the bridges read selected slots and MapActionInfoToDebugController copies [0..21].
        // InputPads::Update uses the full table; its end is the connection/state tail at +0x398.
        ActionInfo maActionInfo[(0x398 - 0x18) / sizeof(ActionInfo)]; // 112 X360 entries
        // ---- connection / controller-state / connected-this-scan tail ----------------------------
        u32  muConnectionWord;  // +0x398 (GetPadInfoForPlayer0: `*(PadInfo+920)`; 0 => use this pad)
        s32  meControllerState; // +0x39C (==2 test feeds the pressed-bit in ToGameState / ToWorld / ToGui)
        bool mbDisconnected;    // +0x3A0 == DWARF bool mbPadIdle (h:395): true = no action held or released this frame
                                //   (InputPads::Update `stb r7, 0x3A0(r25)` @0x828F8CB0; Construct seeds 1)
        u8   maPad0x3A1[0x3A4 - 0x3A1]; // +0x3A1 close the 932-byte (0x3A4) record

        // DWARF CgsInputModuleIO.h:350 (header-inline; ARTIST inlines it into OutputBuffer::Construct, 0x828F8630
        // `stb r30,0x388(r9)` the idle flag, then the six zeroed axis words 0x828F863C, then the 112-element
        // ActionInfo::Construct loop 0x828F8650). The record's player id and controller type are not written.
        void Construct()
        {
            mbDisconnected = true;
            mAxisInfo.Construct();
            for (u32 i = 0; i < sizeof(maActionInfo) / sizeof(maActionInfo[0]); ++i)
                maActionInfo[i].Construct();
        }

        // DWARF CgsInputModuleIO.h:362 / :366 (header-inline): the record's axis block.
        AnalogueAxisInformation*       GetAxisInfo()       { return &mAxisInfo; }
        const AnalogueAxisInformation* GetAxisInfo() const { return &mAxisInfo; }

        // DWARF CgsInputModuleIO.h:370 / :374 (header-inline): the action table that starts at +0x18.
        ActionInfo*       GetActionInfo()       { return maActionInfo; }
        const ActionInfo* GetActionInfo() const { return maActionInfo; }
    };

    // ---- OutputBuffer (DWARF CgsInputModuleIO.h:844) ------------------------
    //   GetBindResultQueue()      const -> X360 0x823B1038, read-lock,  this+4
    //   GetUnbindResultQueue()    const -> X360 0x823B10E0, read-lock,  this+112
    //   GetPadDisconnectedQueue() const -> X360 0x823B1188, read-lock,  this+220
    //   GetBindResultQueue()            -> X360 0x828E6D28, write-lock, this+4
    //   GetUnbindResultQueue()          -> X360 0x828E6DD0, write-lock, this+112
    //   GetPadDisconnectedQueue()       -> X360 0x828E6E78, write-lock, this+220
    //   GetPadInfo(pad)                 -> X360 0x828E6F20, write-lock, this+296+932*pad
    //   GetPadInfo(pad)           const -> X360 0x823B1230, read-lock,  this+296+932*pad
    struct OutputBuffer : public CgsModule::IOBuffer
    {
        typedef CgsModule::EventQueue<BindResult,     8> BindResultQueue;      // 108B (BindResult=12B)
        typedef CgsModule::EventQueue<UnBindResult,   8> UnBindResultQueue;    // 108B (UnBindResult=12B)
        typedef CgsModule::EventQueue<BaseInputEvent, 8> PadDisconnectedQueue; // 76B

        // X360 0x828F85E0 - bring the buffer up: set the constructed status byte, Construct
        // the three result/disconnect queues, then reset the first four pad records (zero the
        // stick/axis head + the 112 {value,status} pairs from +0x18, mbDisconnected = 1).
        void Construct();                                             // 0x828F85E0
        // X360 0x828EFAD8 (DWARF :853): the three queue lengths to 0, then IOBuffer::Destruct.
        void Destruct();                                              // 0x828EFAD8

        const BindResultQueue*      GetBindResultQueue() const;      // 0x823B1038
        const UnBindResultQueue*    GetUnbindResultQueue() const;    // 0x823B10E0 (DWARF spells it "Unbind")
        const PadDisconnectedQueue* GetPadDisconnectedQueue() const; // 0x823B1188
        BindResultQueue*            GetBindResultQueue();            // 0x828E6D28 (InputModule::PreWorldUpdate's Append target)
        UnBindResultQueue*          GetUnbindResultQueue();          // 0x828E6DD0
        PadDisconnectedQueue*       GetPadDisconnectedQueue();       // 0x828E6E78

        // X360 0x828E6F20 - write-lock accessor used by InputPads::Update.
        PadOutputInformation* GetPadInfo(s32 iPort);                 // 0x828E6F20
        // X360 0x823B1230 - read-lock accessor returning the same iPort-th record.
        const PadOutputInformation* GetPadInfo(s32 iPort) const;     // 0x823B1230

    private:

        BindResultQueue      mBindResultQueue;          // @ +4   .. +112
        UnBindResultQueue    mUnBindResultQueue;        // @ +112 .. +220
        PadDisconnectedQueue mPadDisconnectedQueue;     // @ +220 .. +296
        // DWARF CgsInputModuleIO.h:897 spells the dimension KU_NUMBER_OF_PADS (7 in the PS3 dump). ARTIST allocates
        // 0xFB8 = 296 + 4 * 932 bytes for this buffer (CreateIOBuffer<InputIO::OutputBuffer> 0x823AD2B0 Alloc(0xFB8)),
        // the X360's four pads.
        PadOutputInformation maPadOutputInformation[KU_NUMBER_OF_PADS]; // @ +296 .. +4024
    };

    // ---- PreWorldInputBuffer (DWARF CgsInputModuleIO.h:638) -----------------
    // The rumble request buffer the game hands the input module at the top of every update step:
    // BrnGameModule::DoUpdate_InputPreWorld @0x823C5650 creates it ("InputPreWorld", 920 bytes on the
    // X360 -- CreateIOBuffer<PreWorldInputBuffer> @0x823AEE18 `Alloc(920)`), RumbleManager::
    // BridgeRumbleToInput @0x82364978 fills it under the write lock, and InputModule::PreWorldUpdate
    // @0x82903328 -> ProcessRumbleRequests @0x828FFE50 drains it under the read lock.
    //
    // ⭐ FX-RUMBLE3 2026-09-24: THE WHOLE DWARF SHAPE. This was a slice of the jolt + play queues and the
    // timer, with the ChangeVolume/Stop queues and the three flags held as a padding gap "sized so the
    // timer keeps the X360 868-byte stride" -- which is exactly why nothing could post a stop, a volume
    // change or the pause / enable / force-feedback state. Every member is the DWARF's (:754..:764) in
    // its order; the X360 offsets come from the accessors and posts below:
    //     +0x004 jolt queue      (GetPlayJoltEffectEventQueue 0x828E6740 `addi r3,this,4`; Post @0x828EF370)
    //     +0x100 play queue      (0x828E67E8 `+256`;  PostPlayRumbleEffectByPlayer 0x828EF4B0 -> AddEvent(this+256))
    //     +0x21C volume queue    (0x828E6890 `+540`;  PostChangeVolumeRumbleEffectByPlayer 0x828EF608 -> this+540)
    //     +0x328 stop queue      (0x828E6938 `+808`;  PostStopRumbleEffectByPlayer 0x828EF758 -> this+808)
    //     +0x364 timer snapshot  (0x828E69E0 `+868`;  SetTimerStatusInterface 0x82362418 copies 48 bytes)
    //     +0x394 mbPauseRumble, +0x395 mbEnableRumble, +0x396 mbForceFeedback (Construct 0x828F8500 stb's;
    //            BridgeRumbleToInput stb's them 0x82364BC0..0x82364BD0; ProcessRumbleRequests lbz's them)
    // The PC byte offsets are wider (BaseEventQueue::mpEvents is 8 bytes on x64); the buffer is
    // engine-internal and never serialised, so the contract is the typed member + the lock direction.
    struct PreWorldInputBuffer : public CgsModule::IOBuffer
    {
        typedef CgsModule::EventQueue<PlayJoltEffectEvent, 4>           PlayJoltEffectEventQueue;           // :534, 60 B events
        typedef CgsModule::EventQueue<PlayRumbleEffectEvent, 4>         PlayRumbleEffectEventQueue;         // :617, 68 B events
        typedef CgsModule::EventQueue<ChangeVolumeRumbleEffectEvent, 4> ChangeVolumeRumbleEffectEventQueue; // :618, 64 B events
        typedef CgsModule::EventQueue<StopRumbleEffectEvent, 4>         StopRumbleEffectEventQueue;         // :619, 12 B events

        // X360 0x828F8500 (DWARF :643) -- IOBuffer status, the four queues, enable + force-feedback on,
        // pause off. CreateIOBuffer<T> binds T::Construct statically, so this is the one that runs.
        void Construct();
        // X360 0x828EF358 (DWARF :647) -- the four queue lengths to 0, then IOBuffer::Destruct.
        void Destruct();

        // The four posts (write lock + "player >= 0" asserts, {player, port -1, ...} event, AddEvent).
        void PostPlayJoltEffectByPlayer(s32 liPlayer, s32 liRumblePriority,
                                        const JoltEffect& lJoltEffect);                    // 0x828EF370 (:661)
        void PostPlayRumbleEffectByPlayer(s32 liPlayer, s32 liRumblePriority, const JoltEffect& lJoltEffect,
                                          s32 liRumbleId, f32 lfRumbleVolume);               // 0x828EF4B0 (:683)
        void PostChangeVolumeRumbleEffectByPlayer(s32 liPlayer, const JoltEffect& lJoltEffect,
                                                  s32 liRumbleId, f32 lfRumbleVolume);       // 0x828EF608 (:703)
        void PostStopRumbleEffectByPlayer(s32 liPlayer, s32 liRumbleId);                     // 0x828EF758 (:719)

        // The read-lock queue accessors ProcessRumbleRequests drains through (asserts at :913/:927/:941/:955).
        const PlayJoltEffectEventQueue*           GetPlayJoltEffectEventQueue() const;           // 0x828E6740
        const PlayRumbleEffectEventQueue*         GetPlayRumbleEffectEventQueue() const;         // 0x828E67E8
        const ChangeVolumeRumbleEffectEventQueue* GetChangeVolumeRumbleEffectEventQueue() const; // 0x828E6890
        const StopRumbleEffectEventQueue*         GetStopRumbleEffectEventQueue() const;         // 0x828E6938

        // X360 0x828E69E0 - read-lock accessor returning the published timer snapshot (this+868).
        // (DWARF :725 spells it GetTimerStatusInterface; the tree's name is kept.)
        const CgsSystem::TimerStatusInterface* GetTimerStatusInt() const;    // 0x828E69E0
        // X360 0x82362418 - write-lock accessor copying a TimerStatusInterface into the buffer (this+868).
        void SetTimerStatusInterface(const CgsSystem::TimerStatusInterface& lTimerStatus); // 0x82362418

        // DWARF :732..:750, inline: plain byte stores / loads -- the X360 writers (RumbleManager::
        // BridgeRumbleToInput `stb` 0x82364BC0/0x82364BC8/0x82364BD0) and the reader (ProcessRumbleRequests
        // `lbz` 0x82900084/0x829000B0/0x829000B8) carry no lock assert around them.
        bool GetRumblePaused() const                    { return mbPauseRumble; }
        void SetRumblePaused(bool lbPaused)             { mbPauseRumble = lbPaused; }
        bool GetRumbleEnabled() const                   { return mbEnableRumble; }
        void SetRumbleEnabled(bool lbEnabled)           { mbEnableRumble = lbEnabled; }
        void SetWheelForceFeedbackEnabled(bool lbEnabled) { mbForceFeedback = lbEnabled; }
        const bool GetWheelForceFeedbackEnabled() const { return mbForceFeedback; }

    private:
        PlayJoltEffectEventQueue           mPlayJoltEffectEventQueue;           // :754  X360 +0x004
        PlayRumbleEffectEventQueue         mPlayRumbleEffectEventQueue;         // :755  X360 +0x100
        ChangeVolumeRumbleEffectEventQueue mChangeVolumeRumbleEffectEventQueue; // :756  X360 +0x21C
        StopRumbleEffectEventQueue         mStopRumbleEffectEventQueue;         // :757  X360 +0x328
        CgsSystem::TimerStatusInterface    mTimerStatusInterface;               // :760  X360 +0x364 (DWARF mTimerInterface)
        bool                               mbPauseRumble;                       // :762  X360 +0x394
        bool                               mbEnableRumble;                      // :763  X360 +0x395
        bool                               mbForceFeedback;                     // :764  X360 +0x396
    };
}
}

#ifndef CGS_ARTIST_CGSINPUTMODULEIO_H_FILE
#define CGS_ARTIST_CGSINPUTMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsInput { namespace InputIO {
// X360 0x828E6A88 - read-lock accessor for the bind-request queue (this+4).
// Caller: CgsInput::InputModule::ProcessBindRequestQueue.
inline const PostWorldInputBuffer::BindRequestQueue* PostWorldInputBuffer::GetBindRequestQueue() const
{
    // ARTIST 0x828E6B0C `li r5, 0x438`: the streamed assert of the header's accessor (CgsInputModuleIO.h:1080).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1080);
    return &mBindRequestQueue;
}

// Read-lock accessor for the unbind-request queue (this+80, assert).
// Caller: CgsInput::InputModule::ProcessUnbindRequestQueue.
inline const PostWorldInputBuffer::UnBindRequestQueue* PostWorldInputBuffer::GetUnBindRequestQueue() const
{
    // ARTIST 0x828E6BB4 `li r5, 0x446` (CgsInputModuleIO.h:1094).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1094);
    return &mUnBindRequestQueue;
}

// X360 0x828E6BD8 - read-lock accessor for the pad-mapping queue (this+156).
// Caller: CgsInput::InputModule::ProcessMappingQueue.
inline const PostWorldInputBuffer::PadMappingQueue* PostWorldInputBuffer::GetPadMappingQueue() const
{
    // ARTIST 0x828E6C5C `li r5, 0x454` (CgsInputModuleIO.h:1108).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1108);
    return &mPadMappingQueue;
}

// X360 0x828E6C80 - read-lock accessor returning the published wheel FFB spring (this+632).
// Caller: CgsInput::InputModule::PostWorldUpdate (copies the two spring words into its module state).
inline const CgsInput::Device::WheelFFSpring* PostWorldInputBuffer::GetWheelFFSpring() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1122);
    return &mWheelFFSpring;
}

// X360 0x823B0F80 - write-lock accessor that copies a WheelFFSpring into the buffer (this+632).
// Caller: BrnGame::BrnGameModule::DoUpdate_InputPostWorld (passes the vehicle output interface's
// WheelFFSpring sub-record). The X360 body copies the two source words verbatim into this+632/+636.
inline void PostWorldInputBuffer::SetWheelFFSpring(const CgsInput::Device::WheelFFSpring& lSpring)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1137);
    mWheelFFSpring = lSpring;
}

// X360 0x823B1038 (ledger "OutputBuf") - read-lock accessor for the bind-result queue (this+4).
inline const OutputBuffer::BindResultQueue* OutputBuffer::GetBindResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1153);   // ARTIST 0x823B10BC li r5,0x481
    return &mBindResultQueue;
}

// X360 0x828E6D28 (export hole; ppcdis) - write-lock accessor for the bind-result queue (this+4):
// `lbz r11,0(this) ; rlwinm ..,0x1d,0x1f,0x1f` (bit 3, write lock) -> "Not locked for writing\n"
// (CgsInputModuleIO.h:1223) -> `addi r3,this,4`. Caller: CgsInput::InputModule::PreWorldUpdate
// @0x82903328 (0x82903388), which Appends the module's bind results into it.
inline OutputBuffer::BindResultQueue* OutputBuffer::GetBindResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1223);   // ARTIST 0x828E6DAC li r5,0x4c7
    return &mBindResultQueue;
}

// X360 0x823B10E0 (ledger "OutputB") - read-lock accessor for the unbind-result queue (this+112).
inline const OutputBuffer::UnBindResultQueue* OutputBuffer::GetUnbindResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1169);   // ARTIST 0x823B1164 li r5,0x491
    return &mUnBindResultQueue;
}

// X360 0x823B1188 (ledger "Outpu") - read-lock accessor for the pad-disconnected queue (this+220).
inline const OutputBuffer::PadDisconnectedQueue* OutputBuffer::GetPadDisconnectedQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1185);
    return &mPadDisconnectedQueue;
}

// X360 0x828E6DD0 (ledger "OutputBuffer_") - write-lock accessor for the unbind-result queue (this+112).
// Caller: CgsInput::InputModule::PreWorldUpdate. (DWARF spells the name "Unbind".)
inline OutputBuffer::UnBindResultQueue* OutputBuffer::GetUnbindResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1239);   // ARTIST 0x828E6E54 li r5,0x4d7
    return &mUnBindResultQueue;
}

// X360 0x828E6E78 (ledger "OutputBuffe") - write-lock accessor for the pad-disconnected queue (this+220).
// Caller: CgsInput::InputPads::Update.
inline OutputBuffer::PadDisconnectedQueue* OutputBuffer::GetPadDisconnectedQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 1255);   // ARTIST 0x828E6EFC li r5,0x4e7
    return &mPadDisconnectedQueue;
}

// X360 0x828E6740 - read-lock accessor for the play-jolt-effect event queue (this+4).
// Caller chain: CgsInput::InputModule::ProcessRumbleRequests.
inline const PreWorldInputBuffer::PlayJoltEffectEventQueue* PreWorldInputBuffer::GetPlayJoltEffectEventQueue() const
{
    // ARTIST 0x828E67C4 `li r5, 0x391` (CgsInputModuleIO.h:913).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 913);
    return &mPlayJoltEffectEventQueue;
}

// X360 0x828E6890 - read-lock accessor for the change-volume queue (this+540; CgsInputModuleIO.h:941).
// Caller: CgsInput::InputModule::ProcessRumbleRequests (0x828FFFCC / 0x828FFFEC).
inline const PreWorldInputBuffer::ChangeVolumeRumbleEffectEventQueue*
PreWorldInputBuffer::GetChangeVolumeRumbleEffectEventQueue() const
{
    // ARTIST 0x828E6914 `li r5, 0x3AD` (CgsInputModuleIO.h:941).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 941);
    return &mChangeVolumeRumbleEffectEventQueue;
}

// X360 0x828E6938 - read-lock accessor for the stop queue (this+808; CgsInputModuleIO.h:955).
// Caller: CgsInput::InputModule::ProcessRumbleRequests (0x828FFEB4 / 0x828FFED0).
inline const PreWorldInputBuffer::StopRumbleEffectEventQueue*
PreWorldInputBuffer::GetStopRumbleEffectEventQueue() const
{
    // ARTIST 0x828E69BC `li r5, 0x3BB` (CgsInputModuleIO.h:955).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 955);
    return &mStopRumbleEffectEventQueue;
}

// X360 0x828E69E0 - read-lock accessor returning the published timer snapshot (this+868).
// Caller: CgsInput::InputModule::ProcessRumbleRequests. (DWARF abbreviates the name to
// "GetTimerStatusInt"; it returns the TimerStatusInterface pointer at this+868.)
inline const CgsSystem::TimerStatusInterface* PreWorldInputBuffer::GetTimerStatusInt() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 969);
    return &mTimerStatusInterface;
}

// X360 0x82362418 - write-lock accessor copying a TimerStatusInterface into the buffer (this+868).
// Caller: BrnGameState::RumbleManager::BridgeRumbleToInput. The X360 body copies the source
// interface's game and simulation TimerStatus blocks through their memberwise assignment.
inline void PreWorldInputBuffer::SetTimerStatusInterface(const CgsSystem::TimerStatusInterface& lTimerStatus)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n",
                         "..\\..\\..\\GameShared\\GameClasses\\System/Input/CgsInputModuleIO.h", 984);
    mTimerStatusInterface = lTimerStatus;
}
}}


namespace CgsInput { namespace InputIO {
// @ 0x828E67E8 - read-lock accessor returning the play-rumble-effect event queue (this+256).
// asm: lbz r11,0(this); extrwi r11,r11,1,27 (bit 4 = read-lock); bne skip;
//      <Begin/Fire("Not locked for reading\n", CgsInputModuleIO.h, 927)/End>;
//      addi r3,this,0x100 (== this+256). Mirrors GetTimerStatusInt @0x828E69E0 (this+868,
//      line 969). Caller: CgsInput::InputModule::ProcessRumbleRequests.
// (FX-RUMBLE3 2026-09-24: the "+868 stride" static_assert that stood here pinned a PADDING GAP the
// header held in place of the ChangeVolume / Stop queues and the three flags; the buffer now carries
// all of them by name, in the DWARF order, so the PC offsets are simply the PC widths -- see the
// header banner. The member ORDER is what matches the console, not the byte offset.)
inline const PreWorldInputBuffer::PlayRumbleEffectEventQueue*
PreWorldInputBuffer::GetPlayRumbleEffectEventQueue() const
{
    CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mPlayJoltEffectEventQueue) < offsetof(PreWorldInputBuffer, mPlayRumbleEffectEventQueue)
                  && offsetof(PreWorldInputBuffer, mPlayRumbleEffectEventQueue) < offsetof(PreWorldInputBuffer, mChangeVolumeRumbleEffectEventQueue)
                  && offsetof(PreWorldInputBuffer, mChangeVolumeRumbleEffectEventQueue) < offsetof(PreWorldInputBuffer, mStopRumbleEffectEventQueue)
                  && offsetof(PreWorldInputBuffer, mStopRumbleEffectEventQueue) < offsetof(PreWorldInputBuffer, mTimerStatusInterface)),
                  "PreWorldInputBuffer keeps the console member order (+0x4 / +0x100 / +0x21C / +0x328 / +0x364)");
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSINPUTMODULEIO_H_FILE, 927);
    return &mPlayRumbleEffectEventQueue;
}
}}
