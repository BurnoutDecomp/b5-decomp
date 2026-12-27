#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficLogger.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnTraffic::Logger::Construct  @ 0x82751AE0
//   BrnTraffic::Logger::HashState  @ 0x8275DFB8
//
// HashState builds a deterministic byte-image of the whole traffic simulation state
// (the module's RNG, every live/static param, the free + purgatory lists, and every
// active hull's light/occupancy state) into a fixed 0x12840-byte HashBuffer, then folds
// a CRC-32 of that buffer to 16 bits. The network layer compares the result across
// machines to detect traffic-sim divergence.

#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsArray.h"      // Array<PurgatoryInfo,N> (purgatory lists)
#include "GameShared/GameClasses/Containers/CgsStack.h"      // CgsContainers::Stack<T,N> (free lists)
#include "GameShared/GameClasses/Containers/CgsSet.h"        // Set<u16,72> (active hulls)
#include "GameShared/GameClasses/Containers/CgsHash.h"       // CgsContainers::CgsHash::CalculateHash
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"       // Param, ParamTransform, ParamListNode, ParamNeedToSlowData
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h" // StaticTrafficParam
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficHullRuntime.h" // HullRuntime
#include "SharedClasses/Traffic/BrnTrafficHull.h"                                     // Hull::muNumJunctions / muNumStoplines

#include <cstddef> // offsetof
#include <cstring> // std::memset, std::memcpy
#define CGS_ARTIST_FILE_BRNTRAFFICLOGGER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficLogger.cpp"
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModule.h"

namespace BrnTraffic
{
    // The Logger singleton. Construct stores `this` here (the console's one global word);
    // nothing on this build reads it back.
    Logger* Logger::gpLogger = 0;

    // Never called: pins the snapshot layout HashState's stores attest (see the header).
    // Pointer-free, so the host layout is the console's byte for byte.
    void HashBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(ParamData) == 0x50), "HashBuffer::ParamData is 0x50 bytes");
        CGS_STATIC_ASSERT((offsetof(ParamData, maPlans) == 0x14), "ParamData::maPlans at +0x14");
        CGS_STATIC_ASSERT((offsetof(ParamData, muParamInFront) == 0x20), "ParamData::muParamInFront at +0x20");
        CGS_STATIC_ASSERT((offsetof(ParamData, mfListParamAlong) == 0x2C), "ParamData::mfListParamAlong at +0x2C");
        CGS_STATIC_ASSERT((offsetof(ParamData, mPos) == 0x30), "ParamData::mPos at +0x30");
        CGS_STATIC_ASSERT((offsetof(ParamData, mDirAndAccel) == 0x40), "ParamData::mDirAndAccel at +0x40");
        CGS_STATIC_ASSERT((sizeof(StaticParamData) == 6), "HashBuffer::StaticParamData is 6 bytes");
        CGS_STATIC_ASSERT((sizeof(ActiveHullData) == 0x220), "HashBuffer::ActiveHullData is 0x220 bytes");
        CGS_STATIC_ASSERT((offsetof(ActiveHullData, mxStopLineStates) == 0x18), "ActiveHullData::mxStopLineStates at +0x18");

        CGS_STATIC_ASSERT((offsetof(HashBuffer, maParamData) == 0x30), "maParamData at +0x30");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, maStaticParamData) == 0x7D30), "maStaticParamData at +0x7D30");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, muNumFreeParams) == 0x81DC), "muNumFreeParams at +0x81DC");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, mauFreeParams) == 0x81E0), "mauFreeParams at +0x81E0");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, muNumFreeStaticParams) == 0x8500), "muNumFreeStaticParams at +0x8500");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, mauFreeStaticParams) == 0x8504), "mauFreeStaticParams at +0x8504");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, muNumParamsInPurgatory) == 0x85CC), "muNumParamsInPurgatory at +0x85CC");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, maParamPurgatory) == 0x85D0), "maParamPurgatory at +0x85D0");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, muNumStaticParamsInPurgatory) == 0x8C10), "muNumStaticParamsInPurgatory at +0x8C10");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, maStaticParamPurgatory) == 0x8C14), "maStaticParamPurgatory at +0x8C14");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, muNumActiveHulls) == 0x8F30), "muNumActiveHulls at +0x8F30");
        CGS_STATIC_ASSERT((offsetof(HashBuffer, maActiveHullData) == 0x8F38), "maActiveHullData at +0x8F38");
        CGS_STATIC_ASSERT((sizeof(HashBuffer) == 0x12840), "HashState clears and hashes 0x12840 bytes");
    }

    // -------------------------------------------------------------------------
    // @ 0x82751AE0 -- *result = 1; gpLogger = this. The single byte the X360 stores
    // (`li r11,1; stb r11,0(r3)`) is mbAllowDivergentBehaviour; it then publishes the
    // singleton (`stw r3, dword_8300D010`).
    // -------------------------------------------------------------------------
    void Logger::Construct()
    {
        mbAllowDivergentBehaviour = true;
        gpLogger = this;
    }

    // The module's reset leg calls this through mpLogger; the console's callee is a bare return.
    void Logger::Reset()
    {
    }

    // -------------------------------------------------------------------------
    // @ 0x8275DFB8 -- deterministic traffic-state fingerprint.
    //
    // Every module read below is a direct member load in the console (the Logger is a friend
    // of TrafficEntityModule, ParamTransform and HullRuntime); the asserts it fires are the
    // ones of the module accessors it inlines -- GetParam's bound, GetHull's and
    // GetHullRuntime's -- plus the containers' own.
    // -------------------------------------------------------------------------
    u16 Logger::HashState(const TrafficEntityModule* lpModule)
    {
        // Fill the whole snapshot with a fixed byte so every unwritten/padding byte hashes
        // deterministically, then overwrite the live state below.
        HashBuffer lHashBuffer;
        HashBuffer* lpHashBuffer = &lHashBuffer;
        std::memset(lpHashBuffer, 0xD2, sizeof(HashBuffer));

        // The module's RNG, copied whole (six 8-byte words).
        lpHashBuffer->mRand = lpModule->mRand;

        // ---- params ----------------------------------------------------------
        u32 luParam;
        for (luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
        {
            const Param*           lpParam = lpModule->GetParam(luParam);
            HashBuffer::ParamData* lpData  = &lpHashBuffer->maParamData[luParam];

            if (lpParam->IsAlive())
            {
                // Identity / behaviour: the flag byte keeps only ALIVE and IN_PURGATORY, the effect
                // byte only its three history bits.
                lpData->mxFlags        = static_cast<u8>(lpParam->mxFlags & (Param::E_FLAG_ALIVE | Param::E_FLAG_IN_PURGATORY));
                lpData->mxEffectHist   = static_cast<u8>(lpParam->mxEffectAndHistoryState & 0x0E);
                lpData->muHullIndex    = lpParam->muHullIndex;
                lpData->muSectionIndex = lpParam->muSectionIndex;
                lpData->miBehaviour    = lpParam->miBehaviour;
                lpData->mfParamAlong   = lpParam->GetParamAlong();
                lpData->mfTargetSpeed  = lpParam->mfTargetSpeed;
                lpData->mfStopDist     = lpParam->mfStopDist;

                // Queued plans: the type byte always, then the payload of that type. muDirection
                // is never sampled; bytes a type does not use keep the 0xD2 fill.
                for (u32 luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
                {
                    lpData->maPlans[luPlan].muType = lpParam->maPlans[luPlan].muType;

                    switch (lpParam->maPlans[luPlan].muType)
                    {
                    case ParamPlan::E_TYPE_NONE:
                        break;

                    case ParamPlan::E_TYPE_CHANGE_SECTION:
                        lpData->maPlans[luPlan].mChangeSectionData.muNewHull    = lpParam->maPlans[luPlan].mChangeSectionData.muNewHull;
                        lpData->maPlans[luPlan].mChangeSectionData.muNewSection = lpParam->maPlans[luPlan].mChangeSectionData.muNewSection;
                        break;

                    case ParamPlan::E_TYPE_CHANGE_LANE:
                        lpData->maPlans[luPlan].mChangeLaneData.muNeighbourData  = lpParam->maPlans[luPlan].mChangeLaneData.muNeighbourData;
                        lpData->maPlans[luPlan].mChangeLaneData.muNewSection     = lpParam->maPlans[luPlan].mChangeLaneData.muNewSection;
                        lpData->maPlans[luPlan].mChangeLaneData.muRungToCarryOut = lpParam->maPlans[luPlan].mChangeLaneData.muRungToCarryOut;
                        break;

                    default:
                        CGS_FAIL_STREAM_AT("Invalid param plan in log: " << static_cast<u32>(lpData->maPlans[luPlan].muType), CGS_ARTIST_FILE_BRNTRAFFICLOGGER_CPP, 433);
                        break;
                    }
                }

                // Parallel records sampled alongside the param.
                const ParamNeedToSlowData* lpSlowData = &lpModule->maParamNeedToSlowData[luParam];
                lpData->muParamInFront  = lpSlowData->muParamInFront;
                lpData->mfNextParamDist = lpSlowData->mfNextParamDist;

                const ParamListNode* lpNode = &lpModule->maParamListNodes[luParam];
                lpData->muPrevParam      = lpNode->muPrevParam;
                lpData->muNextParam      = lpNode->muNextParam;
                lpData->mfListParamAlong = lpNode->mfParamAlong;

                // The deterministic position goes in as (x, y, z, 0); the direction/acceleration
                // quad is copied whole.
                const ParamTransform* lpTransform = &lpModule->maParamTransforms[luParam];
                lpData->mPos.Set(lpTransform->mPos[0], lpTransform->mPos[1], lpTransform->mPos[2], rw::math::vpu::GetVecFloat_Zero());
                lpData->mDirAndAccel = lpTransform->mDirAndAccel;
            }
            else
            {
                // Dead slot: record just a zero flag byte (the rest stays at the 0xD2 fill).
                lpData->mxFlags = 0;
            }
        }

        // ---- static (parked) params -----------------------------------------
        for (luParam = 0; luParam < KU_MAX_STATIC_TRAFFIC; ++luParam)
        {
            const StaticTrafficParam*    lpParam = &lpModule->maStaticTrafficParams[luParam];
            HashBuffer::StaticParamData* lpData  = &lpHashBuffer->maStaticParamData[luParam];

            if (lpParam->IsAlive())
            {
                lpData->mxFlags                    = static_cast<u8>(lpParam->mxFlags & StaticTrafficParam::E_FLAG_ALIVE);
                lpData->muHullIndex                = lpParam->muHull;
                lpData->muStaticTrafficIndexOnHull = lpParam->muStaticTrafficIndexOnHull;
                lpData->muVehicleType              = lpParam->muVehicleType;
            }
            else
            {
                lpData->mxFlags = 0;
            }
        }

        // ---- free param list -------------------------------------------------
        lpHashBuffer->muNumFreeParams = static_cast<u32>(lpModule->mFreeParams.GetLength());
        for (u32 luFreeParam = 0; luFreeParam < static_cast<u32>(lpModule->mFreeParams.GetLength()); ++luFreeParam)
        {
            lpHashBuffer->mauFreeParams[luFreeParam] = lpModule->mFreeParams[static_cast<s32>(luFreeParam)];
        }

        // ---- free static param list ------------------------------------------
        lpHashBuffer->muNumFreeStaticParams = static_cast<u32>(lpModule->mFreeStaticParamStack.GetLength());
        for (u32 luFreeStaticParam = 0;
             luFreeStaticParam < static_cast<u32>(lpModule->mFreeStaticParamStack.GetLength());
             ++luFreeStaticParam)
        {
            lpHashBuffer->mauFreeStaticParams[luFreeStaticParam] =
                lpModule->mFreeStaticParamStack[static_cast<s32>(luFreeStaticParam)];
        }

        // ---- param purgatory list --------------------------------------------
        lpHashBuffer->muNumParamsInPurgatory = lpModule->maPurgatoryList.GetLength();
        for (u32 luPurgParam = 0; luPurgParam < lpModule->maPurgatoryList.GetLength(); ++luPurgParam)
        {
            lpHashBuffer->maParamPurgatory[luPurgParam] = lpModule->maPurgatoryList[luPurgParam];
        }

        // ---- static param purgatory list -------------------------------------
        lpHashBuffer->muNumStaticParamsInPurgatory = lpModule->mStaticParamPurgatoryList.GetLength();
        for (u32 luPurgSParam = 0; luPurgSParam < lpModule->mStaticParamPurgatoryList.GetLength(); ++luPurgSParam)
        {
            lpHashBuffer->maStaticParamPurgatory[luPurgSParam] =
                lpModule->mStaticParamPurgatoryList[luPurgSParam];
        }

        // ---- active hulls ----------------------------------------------------
        lpHashBuffer->muNumActiveHulls = lpModule->mActiveHulls.GetLength();
        for (u32 luActiveHull = 0; luActiveHull < lpModule->mActiveHulls.GetLength(); ++luActiveHull)
        {
            const Hull*                 lpHull        = lpModule->GetHull(lpModule->mActiveHulls[luActiveHull]);
            const HullRuntime*          lpHullRuntime = lpModule->GetHullRuntime(lpModule->mActiveHulls[luActiveHull]);
            HashBuffer::ActiveHullData* lpHullData        = &lpHashBuffer->maActiveHullData[luActiveHull];

            lpHullData->muHullIndex    = lpModule->mActiveHulls[luActiveHull];
            lpHullData->muNumJunctions = lpHull->muNumJunctions;
            lpHullData->muNumStopLines = lpHull->muNumStoplines;

            for (u32 luJunction = 0; luJunction < lpHull->muNumJunctions; ++luJunction)
            {
                lpHullData->mauJunctionStates[luJunction] = lpHullRuntime->GetJunctionCurrentStates()[luJunction];
            }

            // Stopline red-state packed into a 64-bit mask, one bit per stopline.
            u64 lxMask = 1;
            lpHullData->mxStopLineStates = 0;
            for (u32 luStopline = 0; luStopline < lpHull->muNumStoplines; ++luStopline)
            {
                if (lpHullRuntime->IsStoplineRed(luStopline))
                {
                    lpHullData->mxStopLineStates |= lxMask;
                }
                lxMask <<= 1;
            }

            // The whole section-span occupancy table (256 u16 == 0x200 bytes).
            std::memcpy(lpHullData->mauSectionSpanVehicleCount,
                        lpHullRuntime->mauSectionSpanVehicleCount,
                        sizeof(lpHullData->mauSectionSpanVehicleCount));
        }

        // Fold the CRC-32 of the whole snapshot to 16 bits.
        const u32 luHash32 = CgsContainers::CgsHash::CalculateHash(
            reinterpret_cast<char*>(lpHashBuffer), static_cast<int>(sizeof(HashBuffer)));
        const u16 luHash   = static_cast<u16>((luHash32 >> 16) ^ luHash32);
        return luHash;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_H
