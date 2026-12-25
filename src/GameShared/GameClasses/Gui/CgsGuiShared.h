#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"

// CgsGui::GuiAccessPointers is the module-owned state-access bundle. DecFIGS
// supplies the declaration shape; ARTIST82518C50..82518D24 additionally attests
// the GUI replay serialiser between the cache and real GameData input pointers.
namespace CgsModule { template <s32, s32> class EventReceiverQueue; }
namespace CgsLanguage { class LanguageManager; }
// struct (not class) to match the defining headers (BrnFlaptFileRef.h /
// BrnFlaptManager.h) -- MSVC mangles the class-key, so a mismatched forward
// declaration forks the decorated names of every function taking these types.
namespace BrnFlapt { struct FileRef; struct FlaptManager; }

namespace BrnReplays { class GuiModuleSerialiser; }
namespace BrnResource { namespace GameDataIO { struct InputBuffer; } }

namespace CgsGui
{
    // CgsGui::AptAux drives the Flash/apt view layer; its owning home is
    // View/AptInterface/CgsAptAux.h (which declares UpdateFlashComponent /
    // UpdateComponents / the communicator member). Forward-declared here:
    // GuiAccessPointers only holds a pointer to it. (The old stub class that
    // re-DEFINED AptAux here was retired 2026-07-05 -- it collided with the real
    // class the moment one TU saw both headers.)
    class AptAux;
}

namespace BrnGui
{
    class GuiCache;
}

namespace CgsGui
{
    struct GuiAccessPointers
    {
        typedef CgsModule::EventReceiverQueue<1024, 16> GuiEventReceiverQueue;

        CgsGui::AptAux*              mpAptAux;
        CgsLanguage::LanguageManager* mpLanguageManager;

    private:
        BrnFlapt::FileRef*          mpFlaptFile;
        BrnFlapt::FlaptManager*     mpFlaptManager;
        BrnGui::GuiCache*           mpGuiCache;
        BrnReplays::GuiModuleSerialiser* mpSerialiser;
        BrnResource::GameDataIO::InputBuffer* mpGDMInput;
        GuiEventReceiverQueue*      mpGDMReceiverQueue;

    public:
        void Construct();

        void SetFlaptFile(const BrnFlapt::FileRef& lFlaptFile);
        void SetFlaptManager(BrnFlapt::FlaptManager* lpFlaptManager);
        void SetGuiCache(BrnGui::GuiCache* lpGuiCache);
        void SetSerialiser(BrnReplays::GuiModuleSerialiser* lpSerialiser);
        void SetGDMInput(BrnResource::GameDataIO::InputBuffer* lpInput) { mpGDMInput = lpInput; }   // h:102, inlined in ARTIST (0x82527BC4)
        void SetGDMReceiverQueue(GuiEventReceiverQueue* lpReceiverQueue);

        BrnFlapt::FileRef*      GetFlaptFile();
        BrnFlapt::FlaptManager* GetFlaptManager()
        {
            CGS_ASSERT_AT(mpFlaptManager != 0, "NULL != mpFlaptManager",
                          "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiShared.h", 194);
            return mpFlaptManager;
        }
        BrnGui::GuiCache* GetGuiCache()
        {
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache",
                          "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiShared.h", 201);
            return mpGuiCache;
        }
        BrnReplays::GuiModuleSerialiser* GetSerialiser()
        {
            CGS_ASSERT_AT(mpSerialiser != 0, "mpSerialiser",
                          "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiShared.h", 216);
            return mpSerialiser;
        }
        BrnResource::GameDataIO::InputBuffer* GetGDMInput();
        GuiEventReceiverQueue*  GetGDMReceiverQueue();
    };

    // ---------------------------------------------------------------------------------
    // The GUI camera selector -- CgsGuiShared.cpp:182, X360 CgsGui::SetGuiCamera
    // @0x82847658.
    //
    // ⚠️ That address is a HOLE in the IDA export set (no 0x82847658.json). It is not
    // missing from the game: BrnGui::CustomRendererManager::RecvEvent @0x824443D0 lists it
    // in xrefs_from, and its 22 instructions read cleanly out of the unpacked image. The
    // body and both assert strings below were recovered from those bytes, not guessed.
    //
    //   82847658  mflr r12 / stw r12,-8(r1) / std r31,-16(r1) / stwu r1,-0x60(r1)
    //   82847668  mr    r31, r3
    //   8284766C  cmpwi cr6, r31, 2
    //   82847670  blt   cr6, 0x82847694          ; skip the assert when < 2
    //   82847674  bl    BeginAssert
    //   8284767C  li    r5, 182                  ; line
    //   82847680  addi  r4, r11, 0x0ED0          ; "d:\p45_main\...\gui\CgsGuiShared.cpp"
    //   82847688  addi  r3, r11, 0x0EAC          ; "lCameraType<E_GUICAMERA_COUNT"
    //   8284768C  bl    FireAssert  /  bl EndAssert
    //   82847694  stw   r31, dword_8305A6C4      ; the store happens on BOTH paths
    //   828476AC  blr
    //
    // The global it writes (0x8305A6C4) sits immediately before
    // AptAuxPointer::mpAptAuxInst (0x8305A6C8).
    // DWARF CgsGuiShared.h:258 eGuiCameraType (the selector's values are named ORTHO / PERSPECTIVE);
    // RecvEvent 213 passes ORTHO when the full map turns ON and PERSPECTIVE when it turns off.
    enum eGuiCameraType
    {
        E_GUICAMERA_ORTHO       = 0,
        E_GUICAMERA_PERSPECTIVE = 1,
        E_GUICAMERA_COUNT       = 2     // from the assert string
    };

    // DWARF CgsGuiShared.cpp:180: extern void SetGuiCamera(eGuiCameraType); the console body returns nothing
    // (r3 is only left holding the argument). The selected camera it stores into is the file-scope
    // `static mCurrentGuiCamera` (DWARF CgsGuiShared.cpp:177, no `extern`), defined in CgsGuiShared.cpp.
    void SetGuiCamera(eGuiCameraType lCameraType);

    // ARTIST 0x82857468 (export hole), DecFIGS CgsGuiShared.cpp:189. Returns
    // the complete camera by value; the console caller supplies hidden result
    // storage in r3, not an explicit camera parameter.
    CgsGraphics::Camera GetGuiCamera();
    const rw::math::vpu::Matrix44& GetNormalisedToRendererTransform();   // DWARF CgsGuiShared.cpp:111
}

#ifndef CGS_ARTIST_CGSGUISHARED_H_FILE
#define CGS_ARTIST_CGSGUISHARED_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiShared.h"   // the header-inline accessors' assert path
#endif

namespace CgsGui {
    // Header-inline access-pointer setters in the original build.  GuiModule::Construct
    // calls both before either the HUD or overlay flow can enter its first state.
    inline void GuiAccessPointers::SetFlaptManager(BrnFlapt::FlaptManager* lpFlaptManager)
    {
        mpFlaptManager = lpFlaptManager;
    }

    inline void GuiAccessPointers::SetGuiCache(BrnGui::GuiCache* lpGuiCache)
    {
        // ARTIST82518CB0..CE4: assert and continue to the store.
        if (lpGuiCache == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpGuiCache", CGS_ASSERT_LOCATION(CGS_ARTIST_CGSGUISHARED_H_FILE, 209));
            CgsDev::Assert::EndAssert();
        }
        mpGuiCache = lpGuiCache;
    }

    // ARTIST82518CE0..D24 inlines the original serialiser setter. Its
    // source name is inferred from the adjacent SetGuiCache/receiver pattern.
    inline void GuiAccessPointers::SetSerialiser(BrnReplays::GuiModuleSerialiser* lpSerialiser)
    {
        if (lpSerialiser == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpSerialiser", CGS_ASSERT_LOCATION(CGS_ARTIST_CGSGUISHARED_H_FILE, 224));
            CgsDev::Assert::EndAssert();
        }
        mpSerialiser = lpSerialiser;
    }

    // DecFIGS CgsGuiShared.h:106; ARTIST82518CE8 binds the contained
    // receiver queue. This store has no null assertion.
    inline void GuiAccessPointers::SetGDMReceiverQueue(GuiEventReceiverQueue* lpReceiverQueue)
    {
        mpGDMReceiverQueue = lpReceiverQueue;
    }

    // Null every shared-resource pointer; the owners install each one as its
    // subsystem comes up (mpAptAux from the Apt bring-up, the flapt/cache/queue
    // pointers from their modules).
    inline void GuiAccessPointers::Construct()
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
