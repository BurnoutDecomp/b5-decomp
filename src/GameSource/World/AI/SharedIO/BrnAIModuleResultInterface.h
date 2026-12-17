#pragma once

// BrnAI::AIModuleIO -- the RESULT side of the AI module IO. The AI module publishes
// reset-on-track results (where it decided to put each car) and place-on-track requests
// here; consumers read them. Member layout/types recovered from the DecFIGS DWARF
// (BrnAIModuleResultInterface.h) and confirmed against the X360 queue constructors:
//   - EventQueue<ResetOnTrackResult,128>::Construct  @0x822E28E0 (maEvents @+0x10: 12-byte
//                                                                 base + 4 pad, element align 16)
//   - EventQueue<PlaceOnTrackRequest,128>::Construct @0x822E2950 (maEvents @+0x10, same shape)
// Both element structs embed two Vector3s (16-byte SIMD) so they are 16-byte aligned, which
// forces the queue's inline maEvents to +0x10 after the 12-byte base -- exactly what those
// constructors' `addi rN, r31, 0x10` shows.
//
// This is the type's own ledger home: it now carries the real EventQueue members instead of
// the earlier NOMINAL reserved blob. AIModuleResultInterface is embedded BY VALUE in
// RaceCarEntityModuleIO::InputBuffer_PrePhysics; that buffer only ever returns &member, so
// growing the size here is offset-safe for consumers (semantic-parity target).

#include "types.hpp"                                         // s32/f32
#include "BrnCommonTypes.h"                                  // Vector3 (rw::math::vpu::Vector3)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"     // CgsModule::EventQueue<T,N>
#include "GameSource/BurnoutConstants.h"                     // EGlobalRaceCarIndex

namespace BrnAI
{
    namespace AIModuleIO
    {
        // DWARF BrnAIModuleResultInterface.h:31.
        const s32 KI_RESET_POS_RESULT_QUEUE_SIZE = 128;

        // The result of resolving a reset-on-track request: the chosen position/direction,
        // success/failure, the car it applies to and the reset speed. DWARF
        // BrnAIModuleResultInterface.h:38 declares it `: public Event` (empty CgsModule event
        // base, EBO -> zero bytes). Field order/offsets:
        //   mResetPosition @+0x0 (V3), mResetDirection @+0x10 (V3), meState @+0x20,
        //   meGlobalRaceCarIndex @+0x24, mfResetSpeed @+0x28. 16-byte aligned; sizeof == 48.
        class CGS_ALIGN(16) ResetOnTrackResult
        {
        public:
            // DWARF BrnAIModuleResultInterface.h:41.
            enum State
            {
                E_STATE_SUCCESS = 0,
                E_STATE_FAILURE = 1,
            };

            // Header-inline: ARTIST keeps no out-of-line copy (ResetOnTrackManager::ProcessResetOnTrackRequest
            // 0x82799F5C / 0x82799FD0 stores the five fields on its stack).
            void Construct(State leState,
                           EGlobalRaceCarIndex leGlobalRaceCarIndex,
                           f32 lfResetSpeed,
                           Vector3 lResetPosition,
                           Vector3 lResetDirection)
            {
                mResetPosition       = lResetPosition;
                mResetDirection      = lResetDirection;
                meState              = leState;
                meGlobalRaceCarIndex = leGlobalRaceCarIndex;
                mfResetSpeed         = lfResetSpeed;
            }

            State               GetState() const               { return meState; }
            EGlobalRaceCarIndex GetGlobalRaceCarIndex() const   { return meGlobalRaceCarIndex; }
            f32                 GetResetSpeed() const           { return mfResetSpeed; }
            Vector3             GetResetPosition() const        { return mResetPosition; }
            Vector3             GetResetDirection() const       { return mResetDirection; }

        private:
            Vector3             mResetPosition;        // +0x00
            Vector3             mResetDirection;       // +0x10
            State               meState;               // +0x20
            EGlobalRaceCarIndex meGlobalRaceCarIndex;  // +0x24
            f32                 mfResetSpeed;           // +0x28
        };

        // A queued request to place a car at a specific on-track position/direction. DWARF
        // BrnAIModuleResultInterface.h:81 (`: public Event`, EBO). Field order/offsets:
        //   mResetPosition @+0x0 (V3), mResetDirection @+0x10 (V3), meGlobalRaceCarIndex @+0x20,
        //   mfResetSpeed @+0x24. 16-byte aligned; sizeof == 48.
        class CGS_ALIGN(16) PlaceOnTrackRequest
        {
        public:
            // Header-inline: ARTIST keeps no out-of-line copy (AIModule::UpdateDrivers 0x8279B3AC..0x8279B3D0
            // builds the request on its stack: vectors, speed, index).
            void Construct(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                           f32 lfResetSpeed,
                           Vector3 lResetPosition,
                           Vector3 lResetDirection)
            {
                mfResetSpeed         = lfResetSpeed;
                mResetPosition       = lResetPosition;
                mResetDirection      = lResetDirection;
                meGlobalRaceCarIndex = leGlobalRaceCarIndex;
            }

            EGlobalRaceCarIndex GetGlobalRaceCarIndex() const   { return meGlobalRaceCarIndex; }
            f32                 GetResetSpeed() const           { return mfResetSpeed; }
            Vector3             GetResetPosition() const        { return mResetPosition; }
            Vector3             GetResetDirection() const       { return mResetDirection; }

        private:
            Vector3             mResetPosition;        // +0x00
            Vector3             mResetDirection;       // +0x10
            EGlobalRaceCarIndex meGlobalRaceCarIndex;  // +0x20
            f32                 mfResetSpeed;           // +0x24
        };

        // DWARF BrnAIModuleResultInterface.h:121. Holds the reset-on-track result queue and
        // the place-on-track request queue, in that member order (DWARF :148, :149).
        struct AIModuleResultInterface
        {
            typedef CgsModule::EventQueue<ResetOnTrackResult,  KI_RESET_POS_RESULT_QUEUE_SIZE>
                    ResetOnTrackResultQueue;
            typedef CgsModule::EventQueue<PlaceOnTrackRequest, KI_RESET_POS_RESULT_QUEUE_SIZE>
                    PlaceOnTrackRequestQueue;

            // Header-inline: ARTIST's RaceCarEntityModuleIO::InputBuffer_PrePhysics::Construct calls
            // EventQueue<ResetOnTrackResult,128>::Construct (+0x30030, 0x822EA730) then
            // EventQueue<PlaceOnTrackRequest,128>::Construct (+0x31840, 0x822EA738) in member order.
            void Construct()
            {
                mResetPosResultEventQueue.Construct();
                mPlaceOnTrackRequestQueue.Construct();
            }
            // DWARF BrnAIModuleResultInterface.h:132, header-inline (the sibling of AddPlaceOnTrackRequest, h:142):
            // build the result, then the queue's AddEvent. ProcessResetOnTrackRequest (0x82799F5C / 0x82799FD0) is its caller.
            void AddResetOnTrackResult(ResetOnTrackResult::State leState, EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                       f32 lfResetSpeed, Vector3 lResetPosition, Vector3 lResetDirection)
            {
                ResetOnTrackResult lResult;
                lResult.Construct(leState, leGlobalRaceCarIndex, lfResetSpeed, lResetPosition, lResetDirection);
                mResetPosResultEventQueue.AddEvent(lResult);
            }
            const ResetOnTrackResultQueue* GetResetOnTrackResultQueue() const
            {
                return &mResetPosResultEventQueue;
            }
            // Non-const overloads: RaceCarEntityModuleIO::InputBuffer_PrePhysics::
            // SetAIModuleResultInterface (X360 0x827ACAF8) empties both member rings
            // (Clear()) and Appends the source rings, i.e. it mutates the queues in place.
            ResetOnTrackResultQueue* GetResetOnTrackResultQueue()
            {
                return &mResetPosResultEventQueue;
            }
            // DWARF BrnAIModuleResultInterface.h:142, header-inline (local lRequest :322): AIModule::UpdateDrivers
            // inlines it at 0x8279B3A4..0x8279B3D4 (request on the stack, then the queue's AddEvent).
            void AddPlaceOnTrackRequest(EGlobalRaceCarIndex leGlobalRaceCarIndex, f32 lfResetSpeed,
                                        Vector3 lResetPosition, Vector3 lResetDirection)
            {
                PlaceOnTrackRequest lRequest;
                lRequest.Construct(leGlobalRaceCarIndex, lfResetSpeed, lResetPosition, lResetDirection);
                mPlaceOnTrackRequestQueue.AddEvent(lRequest);
            }
            const PlaceOnTrackRequestQueue* GetPlaceOnTrackRequestQueue() const
            {
                return &mPlaceOnTrackRequestQueue;
            }
            PlaceOnTrackRequestQueue* GetPlaceOnTrackRequestQueue()
            {
                return &mPlaceOnTrackRequestQueue;
            }

        private:
            ResetOnTrackResultQueue  mResetPosResultEventQueue;   // DWARF :148
            PlaceOnTrackRequestQueue mPlaceOnTrackRequestQueue;   // DWARF :149
        };
    }
}
