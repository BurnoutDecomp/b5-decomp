#include "GameShared/GameClasses/Gui/CgsGuiShared.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
// The start-up constants of these headers open the unit in this order (ARTIST 0x82CD2D44..0x82CD2DAC).
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiShared.h"
#define CGS_ARTIST_FILE_CGSGUISHARED_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsGuiShared.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x8240E388.

namespace CgsGui
{
    // @ 0x8240E388 - assert the gui-cache pointer has been wired up (read at +0x10)
    // and return it. Path/line from the baked assert string
    // (GameShared/GameClasses/Gui/CgsGuiShared.h:201).

    // GetFlaptManager -- DWARF home CgsGuiShared.h:194 (X360 header-inline; no
    // standalone body was emitted -- the assert+load pair is carried inlined at
    // e.g. BrnGui::InvisibleOverlayState::OnEnter @0x824B1568 and
    // BrnGui::BaseOverlayState::Prepare @0x824B1F80). Same shape as GetGuiCache
    // above: assert the pointer has been wired up, then return it.

    // Header-inline access-pointer setters in the original build.  GuiModule::Construct
    // calls both before either the HUD or overlay flow can enter its first state.
    void GuiAccessPointers::SetFlaptManager(BrnFlapt::FlaptManager* lpFlaptManager)
    {
        mpFlaptManager = lpFlaptManager;
    }

    void GuiAccessPointers::SetGuiCache(BrnGui::GuiCache* lpGuiCache)
    {
        // ARTIST82518CB0..CE4: assert and continue to the store.
        if (lpGuiCache == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpGuiCache", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 209));
            CgsDev::Assert::EndAssert();
        }
        mpGuiCache = lpGuiCache;
    }

    // ARTIST82518CE0..D24 inlines the original serialiser setter. Its
    // source name is inferred from the adjacent SetGuiCache/receiver pattern.
    void GuiAccessPointers::SetSerialiser(BrnReplays::GuiModuleSerialiser* lpSerialiser)
    {
        if (lpSerialiser == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpSerialiser", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 224));
            CgsDev::Assert::EndAssert();
        }
        mpSerialiser = lpSerialiser;
    }

    // ARTIST82427AEC..B18: the original assertion is followed by the
    // load even if the assert handler continues. No readiness fallback.

    // DecFIGS CgsGuiShared.h:106; ARTIST82518CE8 binds the contained
    // receiver queue. This store has no null assertion.
    void GuiAccessPointers::SetGDMReceiverQueue(GuiEventReceiverQueue* lpReceiverQueue)
    {
        mpGDMReceiverQueue = lpReceiverQueue;
    }

    // @0x82847580 (DWARF CgsGuiShared.cpp:111, `using namespace rw::math`): the normalised [0,1] (y down) -> renderer
    // clip-space matrix, a function-static built on first use (guard 0x8305F1F0 bit 0, matrix 0x8305F1B0): x scaled by 2,
    // y by -2, translation (-1, 1, 0). ARTIST builds the four rows from scalar stores in the frame's red zone and copies them
    // with lvx128 / stvx128.
    const rw::math::vpu::Matrix44& GetNormalisedToRendererTransform()
    {
        static const rw::math::vpu::Matrix44 lNormalisedToRenderer(2.0f, 0.0f, 0.0f, 0.0f,
                                                                   0.0f, -2.0f, 0.0f, 0.0f,
                                                                   0.0f, 0.0f, 1.0f, 0.0f,
                                                                   -1.0f, 1.0f, 0.0f, 1.0f);
        return lNormalisedToRenderer;
    }

    // ---- the GUI camera selector -------------------------------------------------------
    // X360 dword_8305A6C4 (0x8305A6C4). DWARF CgsGuiShared.cpp:177 prints it without `extern`: internal
    // linkage, so `static`. Zero in the shipped image (E_GUICAMERA_ORTHO), which is also the C++
    // zero-init value, so no explicit seeding is needed.
    static eGuiCameraType mCurrentGuiCamera = E_GUICAMERA_ORTHO;

    // @0x82847658 (recovered from the image -- the export set has no entry for it; see the
    // instruction listing in CgsGuiShared.h). Assert the type is in range, then store it.
    // ⚠️ The store is UNCONDITIONAL on the console: the `blt` only skips the assert block,
    // it does not skip the write, so an out-of-range value is asserted AND stored. Kept.
    void SetGuiCamera(eGuiCameraType lCameraType)
    {
        CGS_ASSERT_AT(lCameraType < E_GUICAMERA_COUNT, "lCameraType<E_GUICAMERA_COUNT", CGS_ARTIST_FILE_CGSGUISHARED_CPP, 182);
        mCurrentGuiCamera = lCameraType;
    }

    // ARTIST 0x82857468..0x82857740, recovered from raw image instructions.
    // Function-local initialization caches hold aspect 1.0 (8305F268), near
    // 0.1 (8305F264, source 820E07D8), far 1000 (8305F260, source 820E07DC),
    // and the LookAt vectors below. Their guard word is 8305F26C.
    CgsGraphics::Camera GetGuiCamera()
    {
        static const f32 KF_GUI_ASPECT_RATIO = 1.0f; // 82001C98 -> 8305F268
        static const f32 KF_GUI_NEAR_CLIP = 0.1f;    // 820E07D8 -> 8305F264
        static const f32 KF_GUI_FAR_CLIP = 1000.0f;  // 820E07DC -> 8305F260
        CgsGraphics::Camera lCamera;

        switch (mCurrentGuiCamera)
        {
        case E_GUICAMERA_PERSPECTIVE:
        {
            lCamera.Construct(0.9f, KF_GUI_ASPECT_RATIO, KF_GUI_NEAR_CLIP, KF_GUI_FAR_CLIP); // 820E3E70
            static const Vector3 sEye(-0.4f, 0.0f, 2.0f);       // 8305F250; 82012EF8/82001D9C
            static const Vector3 sUp(0.0f, 1.0f, 0.0f);         // 8305F240; vector 82181510
            static const Vector3 sTarget(-0.08f, 0.0f, 0.0f);   // 8305F230; 8200D5B0
            lCamera.LookAt(sEye, sUp, sTarget);
            break;
        }
        case E_GUICAMERA_ORTHO:
        {
            // DecFIGS names selector 0 ORTHO, but ARTIST calls the same perspective
            // constructor with the narrow 0.02-radian FOV. No orthogonal setter runs.
            lCamera.Construct(0.02f, KF_GUI_ASPECT_RATIO, KF_GUI_NEAR_CLIP, KF_GUI_FAR_CLIP); // 820E3E6C
            static const Vector3 sEye(0.0f, 0.0f, 100.0f);  // 8305F220; 820049E0
            static const Vector3 sUp(0.0f, 1.0f, 0.0f);      // 8305F210; vector 82181510
            static const Vector3 sTarget(0.0f, 0.0f, 0.0f);  // 8305F200
            lCamera.LookAt(sEye, sUp, sTarget);
            break;
        }
        default:
            // The console asserts then returns its untouched result storage.
            // It does not choose a different selector or construct a fallback camera.
            CGS_FAIL_AT("Bad GuiCamera type\n", CGS_ARTIST_FILE_CGSGUISHARED_CPP, 233); // 820E3E74, CgsGuiShared.cpp:233
            break;
        }
        return lCamera;
    }

    // Null every shared-resource pointer; the owners install each one as its
    // subsystem comes up (mpAptAux from the Apt bring-up, the flapt/cache/queue
    // pointers from their modules).
    void GuiAccessPointers::Construct()
    {
        mpAptAux           = 0;
        mpLanguageManager  = 0;
        mpFlaptFile        = 0;
        mpFlaptManager     = 0;
        mpGuiCache         = 0;
        mpSerialiser       = 0;
        mpGDMInput         = 0;
        mpGDMReceiverQueue = 0;
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSGUISHARED_CPP
