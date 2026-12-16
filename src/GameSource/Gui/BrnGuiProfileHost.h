#pragma once

#include "GameSource/Gui/BrnGuiProfile.h"

namespace BrnGui
{
    class GuiModule;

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

        // DecFIGS BrnGuiModule.h:903 (header-inline): forward the choice to the embedded manager (host + 0x10).
        void HandleMessageChoice(u32 luChoice) { mProfileManager.HandleMessageChoice(luChoice); }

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
        // Preserve the module's existing const manager getter without a new host API.
        friend class GuiModule;
        void HandleProfileTaskResult() ;
        CGS_ALIGN(16) ProfileManager mProfileManager;
    };
}
