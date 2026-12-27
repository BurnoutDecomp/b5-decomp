#ifndef BRN_CRASH_COMBO_H
#define BRN_CRASH_COMBO_H

#include "types.hpp"
#include "rw/math/vpu/types.h"
#include "GameSource/GameState/BrnGameEvents.h"   // GameStateModuleIO::GameEventQueue
#include "GameSource/World/EntityModules/RaceCarEntityModule/CrashPlay/BrnCrashComboEnum.h"

namespace BrnWorld
{
    class ActiveRaceCar;
    namespace RaceCarEntityModuleIO { struct OutputBuffer_PrePhysics; }

    const s32 knCrashComboMaxSize  = 8;    // DWARF BrnCrashCombo.h:34
    const s32 knMaxVehiclesInCrash = 64;   // :35

    // DWARF BrnCrashCombo.h:42
    struct CrashComboItem
    {
        EComboEntryType meType;    // :44
        s32             miValue;   // :45
        f32             mfValue;   // :46
    };

    // DWARF BrnCrashCombo.h:50. Nothing creates a CrashCombo and ARTIST's image keeps none of its functions, but the
    // constants its .cpp reads stand in the unit's block at 0x82014A98..0x82014AA4.
    class CrashCombo
    {
    public:
        void Construct();                                                      // :57
        void Destruct();                                                       // :60
        void Prepare();                                                        // :63
        void Release();                                                        // :66
        void Update(f32 lfTimeStep, RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpOutput); // :71
        void UpdateCollidingPairs();                                           // :74
        void OnCrashStart(ActiveRaceCar* lpPlayerCar);                         // :79
        void OnCrashFinished();                                                // :82
        void OnVehicleHit();                                                   // :86
        void OnVehicleLeapt();                                                 // :89
        void OnNewRoad();                                                      // :92
        CrashComboItem* GetFirstItem(bool lbForwards);                         // :97
        CrashComboItem* GetNextItem();                                         // :100
        CrashComboItem* GetItemByIndex(s32 liIndex);                           // :104
        s32 GetComboSize() const;                                              // :107
        s32 GetNumNewItems();                                                  // :110

    private:
        void DetectAirAndGround(f32 lfTimeStep);                               // :193
        void DetectSkid();                                                     // :196
        void UpdateCurrentCombo(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, f32 lfTimeStep); // :202
        void UpdateVehicles(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue); // :206
        void UpdateSpins(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, f32 lfTimeStep); // :211
        void UpdateSkids(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, f32 lfTimeStep); // :216
        void UpdateAir(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue); // :220
        void UpdateExtras(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue); // :224
        CrashComboItem* AddUninitialisedItemToCombo();                         // :228
        void AddItemToCombo(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, EComboEntryType leType, s32 liValue); // :234
        void AddItemToCombo(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, EComboEntryType leType, f32 lfValue); // :240
        void AddLanding(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue); // :244
        ECrashComboSideUp GetSideFacingUp(rw::math::vpu::Matrix44Affine lMatrix); // :248
        void ResetData();                                                      // :251

        CrashComboItem maCombo[8];                                             // :115
        s32 miComboQueueSize;                                                  // :116
        s32 miComboQueueHead;                                                  // :117
        s32 miComboQueueTail;                                                  // :118
        CrashComboItem* mpNewComboItem;                                        // :119
        CrashComboItem* mpLastSkidComboEntry;                                  // :120
        CrashComboItem* mpLastAirComboEntry;                                   // :121
        s32 miNumNewItemsThisFrame;                                            // :122
        bool mbAddedItemThisFrame;                                             // :123
        bool mbCrashing;                                                       // :126
        bool mbCrashCausedByWall;                                              // :127
        f32 mfRampSkidIgnoreTime;                                              // :128
        rw::math::vpu::Vector3 mCrashStartPos;                                 // :131
        rw::math::vpu::Vector3 mLastPosition;                                  // :132
        static const s32 KI_MAX_SPINS = 3;                                     // :135
        rw::math::vpu::Vector3 mRotationDelta;                                 // :137
        bool mabSpinsFinished[3];                                              // :138
        s32 manCurrentSpins[3];                                                // :139
        s32 manTotalSpins[3];                                                  // :140
        s32 miAllTotalSpins;                                                   // :141
        f32 mafTotalSpinTime[3];                                               // :142
        f32 mafSpins[3];                                                       // :143
        ECrashComboSideUp meSideUp;                                            // :144
        s32 manTotalAxisSpins[7];                                              // :145
        s32 miTotalBackFlips;                                                  // :146
        bool mbLanded;                                                         // :149
        bool mbLandedThisFrame;                                                // :150
        bool mbInAir;                                                          // :151
        f32 mfAirTime;                                                         // :152
        f32 mfGroundTime;                                                      // :153
        f32 mfTotalAirTime;                                                    // :154
        f32 mfCurrentAirTime;                                                  // :155
        ECrashComboSideUp meHardestLanding;                                    // :157
        f32 mfHardestLandingVelocity;                                          // :158
        f32 mfLastLandingVelocity;                                             // :159
        rw::math::vpu::Vector3 mSkidStartPos;                                  // :162
        bool mbStoppedThisFrame;                                               // :163
        bool mbSkidFinished;                                                   // :164
        bool mbSkidding;                                                       // :165
        bool mbExploded;                                                       // :166
        bool mbOnFire;                                                         // :167
        f32 mfSkidDistance;                                                    // :168
        f32 mfTotalSkidTime;                                                   // :169
        f32 mfTotalSkidDistance;                                               // :170
        f32 mafSkidDistance[7];                                                // :171
        ECrashComboSideUp mePrevSideUp;                                        // :172
        rw::math::vpu::Vector3 mCurrentCarPos;                                 // :175
        ActiveRaceCar* mpCar;                                                  // :178
        s16 mi16CurrentComboIndex;                                             // :181
        bool mbReverse;                                                        // :182
        s32 miNumWheelsLastFrame;                                              // :183
        bool mbNeedToAddVehicleHit;                                            // :186
        bool mbNeedToAddVehicleLeapt;                                          // :187
        bool mbNeedToAddNewRoad;                                               // :188
    };
}

#endif // BRN_CRASH_COMBO_H
