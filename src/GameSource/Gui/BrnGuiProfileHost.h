#pragma once

#include "GameSource/Gui/BrnGuiProfile.h"

namespace BrnGui
{
    // DecFIGS BrnGuiModule.h:133/187; ARTIST host vtable820D03DC and manager+10.
    // ARTIST constructs the manager at +0x10 within its host (827E5CE8..827E5D08).
    struct ProfileHost : public ProfileTaskResultHandler
    {
    public:
        // Original inline accessor (DecFIGS h:861), no offset arithmetic or shadow pointer.
        ProfileManager& GetProfileManager() { return mProfileManager; }

        // DecFIGS BrnGuiModule.h:839 (header-inline; DWARF lists it among HandleControllerPressed's calls). The
        // host's task is live while the manager's completion handler is the host itself (ARTIST 0x824F1084 compares
        // the manager's handler with the host address).
        bool TaskIsRunning() { return mProfileManager.GetTaskResultHandler() == this; }

        // DecFIGS BrnGuiModule.h:794 (header-inline: no ARTIST symbol; GuiModule::Prepare 0x82518D68 carries it inline):
        // hand the embedded manager (host + 0x10) the heap and the mugshot linear allocator.
        bool Prepare(CgsMemory::HeapMalloc* lpHeapMalloc, CgsMemory::LinearMalloc* lpLinearMalloc)
        {
            return mProfileManager.Prepare(lpHeapMalloc, lpLinearMalloc);
        }

        // DecFIGS BrnGuiModule.h:903 (header-inline): forward the choice to the embedded manager (host + 0x10).
        // The running test is this body's own (PS3 line h:905 inside HandleControllerPressed's two arms; ARTIST
        // 0x824F1080..0x824F10B8 keeps the host address for both the compare and the manager).
        void HandleMessageChoice(u32 luChoice)
        {
            if (TaskIsRunning())
            {
                mProfileManager.HandleMessageChoice(luChoice);
            }
        }

        // DecFIGS BrnGuiModule.h:755 (header-inline in GuiModule::Destruct, ARTIST 0x825077C8..0x825077E0).
        void Destruct() { mProfileManager.Destruct(); }

        // DWARF lists these header inlines among GuiModule::Update's calls; each forwards to the embedded manager
        // (ARTIST 0x825290A8..0x825290B8 passes the host and host + 0x10).
        void SetLiveRevengeProfile(BrnNetwork::LiveRevengeProfile* lpLiveRevengeProfile)
        {
            mProfileManager.SetLiveRevengeProfile(lpLiveRevengeProfile);
        }
        void LoadImageFiles(const CgsGui::ImageFileInfo* lpaImageFileInfo)
        {
            mProfileManager.LoadImageFiles(this, lpaImageFileInfo);
        }
        void Update() { mProfileManager.Update(); }
        CgsGui::GuiEventQueueSmall& GetOutEventQueue() { return mProfileManager.GetOutEventQueue(); }

        // Original byte-result Release and void task commands.
        bool Release();
        void Bootup();
        // DecFIGS BrnGuiModule.h:929. ARTIST 0x8251A5C4–0x8251A5EC uses
        // the embedded manager and passes the host as its result handler.
        void Autosave(const CgsGui::ImageFileInfo* lpImageFileInfo)
        {
            if (lpImageFileInfo != 0)
                mProfileManager.Autosave(this, 1, lpImageFileInfo);
            else
                mProfileManager.Autosave(this, 0, 0);
        }
        void Save();
        void Load();

    private:
        void HandleProfileTaskResult() ;
        CGS_ALIGN(16) ProfileManager mProfileManager;
    };
}
