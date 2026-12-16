// Bodies for the trigger-entity-module debug component, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct   @ 0x822A8F68
//   GetName     @ 0x822A8FF8
//   OnActivate  @ 0x822A9018
//   RenderHUD   @ 0x822C4368
//   RenderWorld @ 0x822DA1F0
//
// The X360 inlines the trigger-array walk (the CgsContainers::BitArray<512> used-trigger set and the
// 128-byte-stride trigger records) and folds the primitive draws into vector intrinsics. The draw-
// call SHAPES are taken from the LegacySrc partial source for this file (the designated inlining
// reference); the X360 pseudocode/asm is authority for the control flow, the per-type counters, the
// colours, and the member offsets (all confirmed against 0x822DA1F0 / 0x822C4368).

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. TriggerEntityModuleDebugComponent::RenderHUD 0x822C4368): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleDebugComponent.h"

#include "GameSource/World/Trigger/BrnTriggerEntityModule.h"          // TriggerEntityModule (GetTrigger / GetUsedTriggerList)
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerTypes.h" // Trigger / ETriggerTypeID / KF_PLANE_SEGMENT_TRIGGER_DEPTH
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h" // DrawBox / DrawSphere
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // DrawText
#include "GameShared/GameClasses/Development/CgsStrStream.h"           // CgsDev::StrStream
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                     // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleDebugComponent.cpp"

namespace BrnWorld
{
    namespace
    {
        // Per-type debug colours (X360 .rdata file-scope const RGBA; the sphere/box values match the
        // LegacySrc source). The plane-segment box is drawn with an inline mid-grey instead.
        const rw::RGBA KU_SPHERE_TRIGGER_COLOUR(0, 255, 0, 255);   // green
        const rw::RGBA KU_BOX_TRIGGER_COLOUR(0, 0, 255, 255);      // blue
    }

    // @ 0x822A8F68. Initialise for the module it debugs, defaulting every render toggle on and the
    // per-type counters to zero. (The X360's leading call is CgsDev::DebugComponent::Construct(),
    // emitted here as an empty COMDAT-folded body @ 0x8284CB38.)
    void TriggerEntityModuleDebugComponent::Construct(TriggerEntityModule* lpTriggerEntityModule)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x822A8F84 (folded at 0x8284CB38)
        CGS_ASSERT_AT(lpTriggerEntityModule != 0, "lpTriggerEntityModule != NULL", CGS_ARTIST_FILE, 53);
        mpTriggerEntityModule = lpTriggerEntityModule;

        mbRenderTriggers      = true;
        mbRenderTriggerCounts = true;

        mabTriggerTypeRenderFlags[E_TRIGGERTYPE_PLANE_SEGMENT] = true;
        mabTriggerTypeRenderFlags[E_TRIGGERTYPE_SPHERE]        = true;
        mabTriggerTypeRenderFlags[E_TRIGGERTYPE_BOX]           = true;

        miBoxTriggerCount    = 0;
        miSphereTriggerCount = 0;
        miPlaneTriggerCount  = 0;
    }

    // Inlined at ARTIST 0x822C4310 in TriggerEntityModule::Destruct.
    void TriggerEntityModuleDebugComponent::Destruct()
    {
        CGS_ASSERT_AT(mpTriggerEntityModule != NULL, "mpTriggerEntityModule != NULL", CGS_ARTIST_FILE, 81);
        mpTriggerEntityModule = NULL;
        CgsDev::DebugComponent::Destruct();
    }

    // @ 0x822A8FF8.
    const char* TriggerEntityModuleDebugComponent::GetName() const
    {
        return "Trigger Entities";
    }

    // @ 0x822A9018. Register the render toggles with the debug menu.
    void TriggerEntityModuleDebugComponent::OnActivate()
    {
        RegisterVariable(&mbRenderTriggers,      "Render Triggers");
        RegisterVariable(&mbRenderTriggerCounts, "Render Trigger Counts");
        RegisterVariable(&mabTriggerTypeRenderFlags[E_TRIGGERTYPE_PLANE_SEGMENT], "Draw Plane Segment Triggers");
        RegisterVariable(&mabTriggerTypeRenderFlags[E_TRIGGERTYPE_SPHERE],        "Draw Sphere Triggers");
        RegisterVariable(&mabTriggerTypeRenderFlags[E_TRIGGERTYPE_BOX],           "Draw Box Triggers");
    }

    // @ 0x822DA1F0. Draw every active trigger as its primitive, recounting the per-type totals as it
    // goes. Skipped entirely if the master toggle is off or all three type toggles are off.
    void TriggerEntityModuleDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (!mbRenderTriggers)
        {
            return;
        }

        if (!mabTriggerTypeRenderFlags[E_TRIGGERTYPE_PLANE_SEGMENT] &&
            !mabTriggerTypeRenderFlags[E_TRIGGERTYPE_SPHERE] &&
            !mabTriggerTypeRenderFlags[E_TRIGGERTYPE_BOX])
        {
            return;
        }

        miBoxTriggerCount    = 0;
        miSphereTriggerCount = 0;
        miPlaneTriggerCount  = 0;

        const CgsContainers::BitArray<512>& lrUsedTriggers = mpTriggerEntityModule->GetUsedTriggerList();
        for (s32 liIndex = lrUsedTriggers.GetFirstNonZeroBit();
             liIndex != -1;
             liIndex = lrUsedTriggers.GetNextNonZeroBit(liIndex))
        {
            Trigger& lrTrigger = mpTriggerEntityModule->GetTrigger(liIndex);

            CGS_ASSERT_AT(lrTrigger.meType > E_TRIGGERTYPE_INVALID && lrTrigger.meType < E_TRIGGERTYPE_COUNT,
                       "lTrigger.meType > BrnWorld::E_TRIGGERTYPE_INVALID && lTrigger.meType < BrnWorld::E_TRIGGERTYPE_COUNT", CGS_ARTIST_FILE, 167);

            if (!mabTriggerTypeRenderFlags[lrTrigger.meType])
            {
                continue;
            }

            switch (lrTrigger.meType)
            {
                case E_TRIGGERTYPE_PLANE_SEGMENT:
                {
                    // Half-extents from the trigger dimensions, with the Z (depth) collapsed to the
                    // thin plane-segment depth.
                    const rw::math::vpu::Vector3 lHalfDimensions(
                        lrTrigger.mDimensions.GetX().GetFloat() * 0.5f,
                        lrTrigger.mDimensions.GetY().GetFloat() * 0.5f,
                        KF_PLANE_SEGMENT_TRIGGER_DEPTH * 0.5f);

                    lpDisplay->DrawBox(lHalfDimensions, lHalfDimensions, lrTrigger.mTransform, rw::RGBA(100, 100, 100, 100));
                    ++miPlaneTriggerCount;
                }
                break;

                case E_TRIGGERTYPE_SPHERE:
                {
                    lpDisplay->DrawSphere(lrTrigger.mTransform.Pos(), lrTrigger.mfRadius, KU_SPHERE_TRIGGER_COLOUR);
                    ++miSphereTriggerCount;
                }
                break;

                case E_TRIGGERTYPE_BOX:
                {
                    const rw::math::vpu::Vector3 lHalfDimensions(
                        lrTrigger.mDimensions.GetX().GetFloat() * 0.5f,
                        lrTrigger.mDimensions.GetY().GetFloat() * 0.5f,
                        lrTrigger.mDimensions.GetZ().GetFloat() * 0.5f);
                    const rw::math::vpu::Vector3 lNegHalfDimensions(
                        -lHalfDimensions.GetX().GetFloat(),
                        -lHalfDimensions.GetY().GetFloat(),
                        -lHalfDimensions.GetZ().GetFloat());

                    lpDisplay->DrawBox(lNegHalfDimensions, lHalfDimensions, lrTrigger.mTransform, KU_BOX_TRIGGER_COLOUR);
                    ++miBoxTriggerCount;
                }
                break;

                case E_TRIGGERTYPE_INVALID:
                case E_TRIGGERTYPE_COUNT:
                default:
                {
                    CGS_FAIL_AT("Invalid trigger type!", CGS_ARTIST_FILE, 209);
                }
                break;
            }
        }
    }

    // @ 0x822C4368. HUD pass: a "Total trigger count" line, then one row per trigger type giving a
    // freshly recounted per-type total. Each per-type total is a LIVE rescan of the used-trigger set
    // (not the RenderWorld counters, which only feed the total here), so the HUD is accurate even on
    // frames where RenderWorld did not run. NOTE: the X360 reconstructs this directly (the LegacySrc
    // source has a different, drifted HUD); this follows the X360 build.
    void TriggerEntityModuleDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        if (!mbRenderTriggerCounts)
        {
            return;
        }

        CgsDev::SimpleStrStream lStream;
        lStream << "Total trigger count: " << (miBoxTriggerCount + miSphereTriggerCount + miPlaneTriggerCount);
        lpRenderer->DrawText(lStream.GetBuffer(), 50.0f, 80.0f, 16.0f, rw::RGBA(255, 255, 255, 255));

        // ARTIST reads the string-pointer table at off_82F2C8EC for liType 0..3. The raw
        // big-endian table pins those labels as Landmark, Blackspot, GenericRegion, and VFXBoxRegion.
        // The loop deliberately includes E_TRIGGERTYPE_COUNT (3), so that final row uses the fourth
        // table entry even though COUNT is the geometry-enum sentinel. Invalid (-1) uses "Unknown";
        // retain the original "<NULLSTRING>" fallback for a null or out-of-range table entry.
        static const char* const KAPC_TRIGGER_TYPE_NAMES[4] =
        {
            "Landmark",      // raw pointer at 0x82F2C8EC -> 0x820A3640
            "Blackspot",     // raw pointer at 0x82F2C8F0 -> 0x8202DD20
            "GenericRegion", // raw pointer at 0x82F2C8F4 -> 0x820A3630
            "VFXBoxRegion",  // raw pointer at 0x82F2C8F8 -> 0x8202DD2C
        };

        const CgsContainers::BitArray<512>& lrUsedTriggers = mpTriggerEntityModule->GetUsedTriggerList();
        for (s32 liType = E_TRIGGERTYPE_INVALID; liType <= E_TRIGGERTYPE_COUNT; ++liType)
        {
            s32 liCount = 0;
            for (s32 liIndex = lrUsedTriggers.GetFirstNonZeroBit();
                 liIndex != -1;
                 liIndex = lrUsedTriggers.GetNextNonZeroBit(liIndex))
            {
                if (mpTriggerEntityModule->GetTrigger(liIndex).miTriggerRegionType == liType)
                {
                    ++liCount;
                }
            }

            const char* lpcTypeName;
            if (liType == E_TRIGGERTYPE_INVALID)
            {
                lpcTypeName = "Unknown";
            }
            else if (liType >= 0 && liType < 4 && KAPC_TRIGGER_TYPE_NAMES[liType] != 0)
            {
                lpcTypeName = KAPC_TRIGGER_TYPE_NAMES[liType];
            }
            else
            {
                lpcTypeName = "<NULLSTRING>";
            }

            lStream.Reset();
            lStream << lpcTypeName << ": " << liCount;
            lpRenderer->DrawText(lStream.GetBuffer(), 50.0f, (static_cast<f32>(liType) * 16.0f) + 120.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
        }
    }
}

#undef CGS_ARTIST_FILE
