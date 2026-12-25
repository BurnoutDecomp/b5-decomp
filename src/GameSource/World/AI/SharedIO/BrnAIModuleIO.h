#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/AI/SharedIO/BrnAIModuleIO.h
// ============================================================================
// BrnAI::AIModuleIO -- the AI module's per-frame IO buffer slice the world bridges
// drive. InputBuffer is a large CgsModule::IOBuffer payload (~113 KB on the console)
// the world bridges fill (write-locked) and the AI module reads (read-locked).
//
// NAMED LAYOUT 2026-09-03 (aiwave lane A4 -- the five AI world bridges).
// Until this wave InputBuffer was an attested-offset IMAGE BLOB: every accessor
// returned `MemberImage() + <X360 byte offset>` and Construct built exactly ONE of
// the ten members. That model cannot survive the bridges going live on the x64 host:
//   * CgsModule::EventQueue<T,N> leads with a pointer, so the host
//     EventQueue<RaceRouteRequest,1> parked at the console's +0x137D0 is longer than
//     the console's 144-byte gap to mRaceCarRaceDistanceInterface -- the very first
//     AppendRaceRouteRequestQueue would have written the race-distance block;
//   * the un-Constructed queues (game-action, takedown, race-route, scene-result)
//     carry mpEvents == NULL, and the bridges' Append / Clear+Append go through it.
// The DWARF (references/DecFIGS/dwarfdump/GameSource/World/AI/BrnAIModuleIO.h,
// struct InputBuffer :158-:168) names all ten members and every one of them has a
// reconstructed host home, so the blob is gone: members BY NAME in DWARF order,
// accessors return `&mMember`, and Construct builds everything the console's
// Construct @0x8278AB80 builds (see BrnAIModuleIO_InputBuffer_Accessors.cpp).
//
// Console member map -- documentation and identity evidence ONLY, never host
// addressing (pointer widths and alignment differ; the host layout is whatever the
// compiler gives these named members):
//   +0x00010 mRaceCarAIInterface            RaceCarAIInterface                 (Set copies 0x43D0)
//   +0x043E0 mTrafficAIInterface            TrafficAIInterface                 (Set copies 0xB7A0)
//   +0x0FB80 mTimerInterface                CgsSystem::TimerStatusInterface    (Set copies 48)
//   +0x0FBB0 mAIModuleRequestInterface      AIModuleRequestInterface
//   +0x103BC mGameActionQueue               VariableEventQueue<13312,16>
//   +0x137D0 mRaceRouteRequestQueue         EventQueue<RaceRouteRequest,1>
//   +0x13860 mRaceCarRaceDistanceInterface  GameStateModuleIO::RaceCarRaceDistanceInterface (10 words)
//   +0x13888 mSceneResultQueue              VariableEventQueue<32768,16>
//   +0x1B898 mTakedownEventQueue            EventQueue<TakedownEvent,8>
//   +0x1B9E8 mPlayerVehicleControls         BrnWorld::PlayerVehicleControls    (60 bytes)
//
// Lock-bit guard per the recurring IOBuffer prologue (the trailing "\n" matches the
// X360 rodata aNotLockedForRe/aNotLockedForWr; the non-null asserts have NO "\n"):
//   read-lock  (status>>4 & 1) => IsBufferLockedForReading()  ("Not locked for reading\n")
//   write-lock (status>>3 & 1) => IsBufferLockedForWriting()  ("Not locked for writing\n")
// getters read-lock (bit4) EXCEPT the MUTABLE game-action-queue getter @0x8279C4F8
// (IDA-truncated to "InputBuffer::Get") which asserts WRITE (bit3), reproduced
// verbatim; setters/appends write-lock (bit3). The X360-baked file path +
// line-number assert args are dropped per project policy.
//
// Signature compatibility: every pre-wave accessor NAME is kept. Three read getters
// that returned `const void*` (GetTrafficAI, GetGameActionQueue, GetPlayerVehicleControls)
// and the mutable Get() now return the DWARF pointer type instead; a typed pointer
// converts to the old void* implicitly, so existing callers still compile.

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                       // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                     // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"             // CgsModule::VariableEventQueue<N,A>
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"     // CgsSystem::TimerStatusInterface (mTimerInterface, DWARF :160)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"          // BrnPhysics::ContactSpy::ContactSpyInterface (embedded by value in InputBuffer_PostPhysics)
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"                   // BrnAI::RouteMapModuleIO::RaceRouteRequestQueue (DWARF :163)
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"             // BrnAI::AIModuleIO::RaceCarAIInterface (DWARF :158)
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h"        // BrnAI::AIModuleIO::AIModuleRequestInterface (DWARF :161)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficAIInterfaces.h"      // BrnTraffic::BrnTrafficIO::TrafficAIInterface (DWARF :75/:159)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h"    // BrnWorld::PlayerVehicleControls (DWARF :168)
#include "GameSource/GameState/BrnGameStateSharedIO.h"                       // GameStateModuleIO::GameActionQueue (DWARF :78) / RaceCarRaceDistanceInterface (DWARF :66)
#include "GameSource/GameState/TakedownManager/BrnTakedownManagerTypes.h"    // BrnGameState::TakedownEvent (DWARF :80 -> BrnTakedownManagerTypes.h:97)

namespace BrnAI
{
namespace AIModuleIO
{
    class InputBuffer : public CgsModule::IOBuffer
    {
    public:
        // ---- DWARF typedefs (BrnAIModuleIO.h:66-:80) ------------------------------------
        typedef BrnTraffic::BrnTrafficIO::TrafficAIInterface                    TrafficAIInterface;            // :75
        typedef BrnGameState::GameStateModuleIO::GameActionQueue                GameActionQueue;               // :78 (BaseGameActionQueue<13312> == VariableEventQueue<13312,16>)
        typedef RouteMapModuleIO::RaceRouteRequestQueue                         RaceRouteRequestQueue;         // :163 (EventQueue<RaceRouteRequest,1>)
        typedef BrnGameState::GameStateModuleIO::RaceCarRaceDistanceInterface   RaceCarRaceDistanceInterface;  // :66  (Construct calls ITS Clear @0x82357470)
        // :72 `typedef OutputBuffer::OutSmSceneQueryResultsQueue SceneResultQueue` -- the
        // console Construct calls VariableEventQueue<32768,16>::Construct on this member.
        typedef CgsModule::VariableEventQueue<32768, 16>                        SceneResultQueue;
        typedef CgsModule::EventQueue<BrnGameState::TakedownEvent, 8>           TakedownEventQueue;            // :80
        typedef BrnWorld::PlayerVehicleControls                                 PlayerVehicleControls;         // :168

        // X360 0x8278AB80 -- builds every member (see the .cpp for the console's own order).
        void Destruct();   // DecFIGS BrnAIModuleIO.cpp:77, out of line (ARTIST DestroyIOBuffer 0x827B9118 calls it)
        void Construct();                                                                     // :95

        // ---- setters / appends (write-lock bit3) ---------------------------------------
        void SetRaceCarAIInterface(const RaceCarAIInterface* lpInterface);                    // 0x8279C700 :108
        void SetTrafficAIInterface(const TrafficAIInterface* lpInterface);                    // 0x8279C7E0 :112
        void AppendAIModuleRequestInterface(const AIModuleRequestInterface* lpRequestInterface); // 0x827AC960 :116 (Clear()+Append)
        void SetTimerInterface(const CgsSystem::TimerStatusInterface* lpTimerInterface);      // 0x8279C8C0 :120
        void AppendRaceRouteRequestQueue(const RaceRouteRequestQueue* lpQueue);               // 0x827A9560 :140
        void SetRaceCarRaceDistanceInterface(const RaceCarRaceDistanceInterface* lpObject);   // 0x8279C428 :143 (10-word copy)
        void SetTakedownEventQueue(const TakedownEventQueue* lpQueue);                        // 0x827A9618 :152 (Clear()+Append)
        void SetPlayerVehicleControls(const PlayerVehicleControls* lpControls);               // 0x8279C5A0 :155 (60-byte copy)

        // ---- getters (read-lock bit4 unless noted) -------------------------------------
        const RaceCarAIInterface*              GetRaceCarAIInterface() const;                 // 0x8276D728 :124
        const TrafficAIInterface*              GetTrafficAIInterface() const;                 // 0x8276D7D0 :127
        const TrafficAIInterface*              GetTrafficAI() const;                          // same seat, pre-wave spelling (kept)
        const CgsSystem::TimerStatusInterface* GetTimerInterface() const;                     // 0x8276D920 :130
        const AIModuleRequestInterface*        GetAIModuleRequestInterface() const;           // 0x8276D878 :133
        AIModuleRequestInterface*              GetAIModuleRequestInterface();                 // :136 (W; no out-of-line X360 symbol -- inlined)
        const RaceRouteRequestQueue*           GetRaceRouteRequestQueue() const;              // 0x8276D488 :138
        RaceRouteRequestQueue*                 GetRaceRouteRequestQueue();                    // :139 (W; inlined on the console)
        const RaceCarRaceDistanceInterface*    GetRaceCarRaceDistanceInterface() const;       // :142 (inlined on the console)
        const SceneResultQueue*                GetSceneResultQueue() const;                   // :145 (inlined on the console)
        SceneResultQueue*                      GetSceneResultQueue();                         // :146 (W; inlined on the console)
        const GameActionQueue*                 GetGameActionQueue() const;                    // 0x8276D530 :148
        GameActionQueue*                       GetGameActionQueue();                          // 0x8279C4F8 :149 -- asserts the WRITE lock
        GameActionQueue*                       Get();                                         // the IDA-truncated spelling of :149 (kept); same seat
        const TakedownEventQueue*              GetTakedownEventQueue() const;                 // :151 (inlined on the console)
        const PlayerVehicleControls*           GetPlayerVehicleControls() const;              // 0x8276D5D8 :154

        // (DWARF :99 Destruct / :103 Clear are not reconstructed here: no caller in the
        //  tree, and the IOBufferStack path binds DestroyIOBuffer to the base Destruct.)

    private:
        RaceCarAIInterface              mRaceCarAIInterface;            // :158  X360 +0x00010
        TrafficAIInterface              mTrafficAIInterface;            // :159  X360 +0x043E0
        CgsSystem::TimerStatusInterface mTimerInterface;                // :160  X360 +0x0FB80
        AIModuleRequestInterface        mAIModuleRequestInterface;      // :161  X360 +0x0FBB0
        GameActionQueue                 mGameActionQueue;               // :162  X360 +0x103BC
        RaceRouteRequestQueue           mRaceRouteRequestQueue;         // :163  X360 +0x137D0
        RaceCarRaceDistanceInterface    mRaceCarRaceDistanceInterface;  // :165  X360 +0x13860
        SceneResultQueue                mSceneResultQueue;              // :166  X360 +0x13888
        TakedownEventQueue              mTakedownEventQueue;            // :167  X360 +0x1B898
        PlayerVehicleControls           mPlayerVehicleControls;         // :168  X360 +0x1B9E8
    };

    // ------------------------------------------------------------------------
    // InputBuffer_PostPhysics -- the AI module's post-physics INPUT buffer (a
    // SEPARATE, small CgsModule::IOBuffer from the large InputBuffer above). The
    // physics side fills it with the frame's contact-spy handle; the AI post-physics
    // step (AIModule::PostPhysicsUpdate @0x8276E428) drains it. Exactly one member
    // per the DWARF (BrnAIModuleIO.h:263/:286): the embedded contact-spy interface
    // at console +0x04 (right after the 1-byte IOBuffer status flag).
    // Construct/Destruct bodied in BrnAIModuleIO_InputBuffer_PostPhysics.cpp.
    // ------------------------------------------------------------------------
    class InputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
    public:
        typedef BrnPhysics::ContactSpy::ContactSpyInterface ContactSpyInterface;

        void Construct();   // X360 0x8277BCD0
        void Destruct();    // X360 0x8277BCE8

        // ---- ADDITIVE 2026-09-03 (aiwave lane A4) -- the two DWARF accessors the console
        //      INLINES (no out-of-line symbol for either; neither carries a lock assert
        //      at its inlined sites -- reproduced as plain inlines, not "fixed"): ----
        // DWARF :278. Inlined into AIModule::PostPhysicsUpdate @0x8276E488
        // (`lwz r10, 4(r31)` -- the handle word straight out of the buffer).
        const ContactSpyInterface* GetContactSpyInterface() const { return &mContactInterface; }
        // DWARF :282. Inlined into WorldModule::BridgePhysicsModuleToAIModule_PostPhysics
        // @0x827A56EC..0x827A56F0 (`lwz r11, 0(r3); stw r11, 4(r30)`): the interface IS
        // one handle word, so "append the contacts" is a copy of that handle.
        void AppendContacts(const ContactSpyInterface* lpInterface) { mContactInterface = *lpInterface; }

    private:
        static void _AssertLayout();

        ContactSpyInterface mContactInterface;   // +0x04  DWARF BrnAIModuleIO.h:286
    };
}
}

#ifndef CGS_ARTIST_BRNAIMODULEIO_H_FILE
#define CGS_ARTIST_BRNAIMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif
#ifndef CGS_ARTIST_BRNAIMODULEIO_H_FILE2
#define CGS_ARTIST_BRNAIMODULEIO_H_FILE2 "..\\..\\..\\GameSource\\World/AI/BrnAIModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnAI { namespace AIModuleIO {
    // X360 0x8276D728 (R, :124) -- the pre-scene race-car AI view (console +0x10).
    inline const RaceCarAIInterface* InputBuffer::GetRaceCarAIInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 366);
        return &mRaceCarAIInterface;
    }

    // X360 0x8276D7D0 (R, :127) -- the traffic-AI interface (console +0x43E0).
    inline const InputBuffer::TrafficAIInterface* InputBuffer::GetTrafficAIInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 373);
        return &mTrafficAIInterface;
    }

    // X360 0x8276D920 (R, :130) -- the timer-status interface (console +0xFB80).
    inline const CgsSystem::TimerStatusInterface* InputBuffer::GetTimerInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 394);
        return &mTimerInterface;
    }

    // X360 0x8276D878 (R, :133) -- the AI-module request interface (console +0xFBB0).
    inline const AIModuleRequestInterface* InputBuffer::GetAIModuleRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 387);
        return &mAIModuleRequestInterface;
    }

    // X360 0x8276D488 (R, :138) -- the race-route request queue (console +0x137D0).
    // Callers: BrnAI::AIModule::PausedUpdate / Update.
    inline const InputBuffer::RaceRouteRequestQueue* InputBuffer::GetRaceRouteRequestQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 138);
        return &mRaceRouteRequestQueue;
    }

    // X360 0x8276D530 (R, :148) -- the game-action queue (console +0x103BC).
    inline const InputBuffer::GameActionQueue* InputBuffer::GetGameActionQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 148);
        return &mGameActionQueue;
    }

    // X360 0x8279C4F8 (W, :149) -- the MUTABLE game-action queue. Asserts the WRITE lock
    // (`extrwi r11, r11, 1,28` == bit 3, "Not locked for writing\n"), reproduced verbatim.
    // IDA truncates this symbol to "InputBuffer::Get"; Get() below is that spelling.
    inline InputBuffer::GameActionQueue* InputBuffer::GetGameActionQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 149);
        return &mGameActionQueue;
    }

    // X360 0x8276D5D8 (R, :154) -- the player vehicle controls block (console +0x1B9E8).
    inline const InputBuffer::PlayerVehicleControls* InputBuffer::GetPlayerVehicleControls() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE, 154);
        return &mPlayerVehicleControls;
    }

    // X360 0x8279C700 (W, :108) -- copies a RaceCarAIInterface (console XMemCpy 0x43D0) into
    // the member. The type is pointer-free apart from its embedded VariableEventQueue, which
    // is itself an inline byte image, so the member copy IS the console block copy.
    // ARTIST: the streamed write-lock assert (h:322), the pointer assert (h:324), then
    // XMemCpy(&member, src, 0x43D0) (0x8279C7C4..0x8279C7D0); RaceCarAIInterface declares no
    // operator= (DWARF BrnRaceCarAIInterfaces.h), so the copy is the setter's own XMemCpy.
    inline void InputBuffer::SetRaceCarAIInterface(const RaceCarAIInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 322);
        CGS_ASSERT_AT(lpInterface != 0, "lpInterface != NULL", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 324);
        XMemCpy(&mRaceCarAIInterface, lpInterface, sizeof(RaceCarAIInterface));
    }

    // X360 0x8279C7E0 (W, :112) -- copies the traffic-AI interface (console XMemCpy 0xB7A0).
    // NOTE the copied EventQueue<RivalInTrafficUpdateEvent,34> keeps the SOURCE's mpEvents,
    // exactly as the console's byte copy does; readers see the source buffer's ring.
    inline void InputBuffer::SetTrafficAIInterface(const TrafficAIInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 333);
        CGS_ASSERT_AT(lpInterface != 0, "lpInterface != NULL", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 335);
        XMemCpy(&mTrafficAIInterface, lpInterface, sizeof(TrafficAIInterface));   // 0x8279C8B4
    }

    // X360 0x827AC960 (W, :116) -- `Clear(); Append(src);` on the 128-deep ResetOnTrackRequest
    // queue, the request interface's only member (DWARF BrnAIModuleRequestInterface.h:109).
    inline void InputBuffer::AppendAIModuleRequestInterface(const AIModuleRequestInterface* lpRequestInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 344);
        CGS_ASSERT_AT(lpRequestInterface != 0, "lpRequestInterface != NULL", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 346);

        typedef AIModuleRequestInterface::ResetOnTrackRequestQueue Queue;
        Queue& lDest = *mAIModuleRequestInterface.GetResetOnTrackRequestQueue();
        const Queue& lSource = *lpRequestInterface->GetResetOnTrackRequestQueue();

        lDest.Clear();
        lDest.Append(lSource);
    }

    // X360 0x8279C8C0 (W, :120) -- copies the 48-byte timer block (two 24-byte TimerStatus
    // runs: word/float/float/byte/word/float each, 0x8279C984..0x8279CA00): the type's own member-wise copy.
    inline void InputBuffer::SetTimerInterface(const CgsSystem::TimerStatusInterface* lpTimerInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 355);
        CGS_ASSERT_AT(lpTimerInterface != 0, "lpTimerInterface != NULL", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 357);
        CGS_STATIC_ASSERT((sizeof(CgsSystem::TimerStatusInterface) == 48),
                      "TimerStatusInterface is the console's two 24-byte TimerStatus runs");
        mTimerInterface = *lpTimerInterface;
    }

    // X360 0x827A9560 (W, :140) -- Append the race-route request queue (console +0x137D0).
    inline void InputBuffer::AppendRaceRouteRequestQueue(const RaceRouteRequestQueue* lpQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 140);
        mRaceRouteRequestQueue.Append(*lpQueue);
    }

    // X360 0x8279C428 (W, :143) -- the 10-word copy (`li r9, 0xA ; mtctr ; lwz/stw` loop,
    // 0x8279C4D0..0x8279C4E8) into the race-distance block (console +0x13860).
    inline void InputBuffer::SetRaceCarRaceDistanceInterface(const RaceCarRaceDistanceInterface* lpObject)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 143);
        CGS_STATIC_ASSERT((sizeof(RaceCarRaceDistanceInterface) == 40),
                      "RaceCarRaceDistanceInterface is the console's 10-word block");
        mRaceCarRaceDistanceInterface = *lpObject;
    }

    // X360 0x827A9618 (W, :152) -- `stw 0, 8(queue)` (the inlined Clear) then
    // EventQueue<TakedownEvent,8>::Append (console +0x1B898).
    inline void InputBuffer::SetTakedownEventQueue(const TakedownEventQueue* lpQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 152);
        mTakedownEventQueue = *lpQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194)
    }

    // X360 0x8279C5A0 (W, :155) -- memcpy(60) into the player vehicle controls (console +0x1B9E8).
    inline void InputBuffer::SetPlayerVehicleControls(const PlayerVehicleControls* lpControls)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNAIMODULEIO_H_FILE2, 155);
        CGS_STATIC_ASSERT((sizeof(PlayerVehicleControls) == 60),
                      "PlayerVehicleControls is the console's 60-byte block");
        mPlayerVehicleControls = *lpControls;
    }
}}
