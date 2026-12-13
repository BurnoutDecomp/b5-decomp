#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavEnterOnlineMod.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameSource/Gui/BrnGuiCache.h"             // GuiCache::GetActiveControllerIndex
#include <xtl.h>                                    // native sign-in and notification APIs
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/X360/BrnCrashNavEnterOnlineX360.cpp"
// BrnGui::CrashNavEnterOnlineX360 -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The Xbox-360 platform flavour of the crash-nav "enter online" sign-in screen. It owns
// the system XNotify listener (created on entry, closed on leave) and drives the XDK
// sign-in UI. DWARF primary file
// GameSource/Gui/Flow/Screen/States/X360/BrnCrashNavEnterOnlineX360.cpp (the assert path
// strings in the Update body name this file).
//
// Bodied here (3 ledger functions):
//   CrashNavEnterOnlineX360::OnEnter       @ 0x82487E68
//   CrashNavEnterOnlineX360::OnLeave       @ 0x82487EA0
//   CrashNavEnterOnlineX360::ShowSignInUI  @ 0x82488010
//
// The platform Update is bodied here too: after the base pump it answers the
// "sign in now?" question from the system sign-in notification.
//
namespace BrnGui
{
    // X360 0x82487E68 -- chain to the base OnEnter, then create the system notification
    // listener (qwAreas = 1, XNOTIFY_SYSTEM) and stash the handle.
    void CrashNavEnterOnlineX360::OnEnter()
    {
        CrashNavEnterOnlineBase::OnEnter();                   // bl ...Base__OnEnter
        mhNotificationListener = XNotifyCreateListener(XNOTIFY_SYSTEM);    // li r3, 1 ; bl ; stw r3, 0x37F0(this)
    }

    // X360 0x82487EA0 -- chain to the base OnLeave, then close and clear the notification
    // listener (only if one is open).
    void CrashNavEnterOnlineX360::OnLeave()
    {
        CrashNavEnterOnlineBase::OnLeave();                   // bl ...Base__OnLeave
        if (mhNotificationListener != 0)               // lwz r3, 0x37F0(this) ; beq
        {
            CloseHandle(mhNotificationListener);             // bl CloseHandle
            mhNotificationListener = 0;                // li r11, 0 ; stw r11, 0x37F0(this)
        }
    }

    // While the "sign in now?" page is up, the system UI closes (notification parameter 0)
    // answers the question with whether the active controller is now signed in to the
    // service. An accepted invite must not arrive here: this screen is not the one that
    // handles it.
    void CrashNavEnterOnlineX360::Update()
    {
        CrashNavEnterOnlineBase::Update();

        if (meCurrentLoginQuestion != CgsGui::E_LOGIN_QUESTION_SHOW_SIGN_IN)
        {
            return;
        }

        // No DWARF entry for this function: ARTIST (0x82487F0C..0x82487F18) stores nothing to the two
        // out-parameters before XNotifyGetNext, and lays the invite arm out ahead of the system-UI arm
        // (0x82487F9C) while testing 9 first: a switch with the invite case first.
        DWORD luId;
        ULONG_PTR luParam;
        if (XNotifyGetNext(mhNotificationListener, 0, &luId, &luParam) == 0)
        {
            return;
        }

        switch (luId)
        {
        case XN_LIVE_INVITE_ACCEPTED:
            CGS_FAIL_STREAM_AT("Invite notification processed by EnterOnline screen. This could break cross game invites\n", CGS_ARTIST_FILE, 107);
            break;
        case XN_SYS_UI:
            if (luParam == 0)
            {
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 98);
                AnswerLoginQuestion(
                    XUserGetSigninState(static_cast<DWORD>(mpGuiCache->GetActiveControllerIndex()))
                    == eXUserSigninState_SignedInToLive, false);
            }
            break;
        }
    }

    // X360 0x82488010 -- trigger the Xbox sign-in UI for one pane. Ignores `this`; the asm
    // tail-calls XShowSigninUI(cPanes = 1, dwFlags = 2 == XSSUI_FLAGS_SHOWONLYONLINEENABLED).
    u32 CrashNavEnterOnlineX360::ShowSignInUI()
    {
        return XShowSigninUI(1, 2);   // li r4, 2 ; li r3, 1 ; b XShowSigninUI
    }
}
