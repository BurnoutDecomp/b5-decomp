#include "GameShared/GameClasses/Gui/CgsGuideIntegration.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (the streamed asserts)
#include <xtl.h>
#include <xonline.h>
#include <cstring>   // memcpy / strcmp (UpdateUserName)

// The historical path every assert of this unit's .cpp loads (ARTIST 0x820E2998).
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuideIntegration.cpp"
// The header's own path as ARTIST spells it for Attach/DetachListener's asserts (0x8206FA70, header lines 241 / 261;
// note the "GUi" directory spelling).
#define CGS_ARTIST_CGSGUIDEINTEGRATION_H_FILE "..\\..\\..\\GameShared\\GameClasses\\GUi/CgsGuideIntegration.h"

// CgsGui::SystemUserProfile -- the X360 XNotify/XUserGetName system-user watcher.
// Use the XDK's native imports and pointer-bearing profile records.

namespace CgsGui
{
    // DecFIGS CgsGuideIntegration.h:472; ARTIST GuiModule::Construct82518798/A0/A8.
    void SystemUserProfile::Construct()
    {
        mpListener = 0;
        mhNotifyListener = 0;
        miUserIndex = KU_USERINDEX_NONE;
    }

    // X360 0x8284CCF8. One-time setup: no user selected (miUserIndex=4), not ready (miState=0),
    // and create the Xbox notification listener for the system areas (qwAreas=1, XNOTIFY_SYSTEM).
    // Returns true.
    bool SystemUserProfile::Prepare()
    {
        miState     = 0;                             // stw r11(0),4(this)
        miUserIndex = KU_USERINDEX_NONE;             // stw r10(4),0(this)
        mhNotifyListener = XNotifyCreateListener(1); // li r3,1 ; bl ... ; stw r3,0x18(this)
        return true;
    }

    // X360 0x8284CD48. Tear down: close the notification listener. Returns true. (No store-back
    // of mhNotifyListener afterwards, matching the asm.)
    bool SystemUserProfile::Release()
    {
        CloseHandle(mhNotifyListener);   // lwz r3,0x18(this) ; bl CloseHandle
        return true;
    }

    // X360 0x828561B8. Drain the Xbox notification queue and react to sign-in / storage /
    // profile-setting / invite notifications.
    void SystemUserProfile::Update()
    {
        if (mhNotifyListener == 0)
            return;

        // Neither slot is initialised: ARTIST stores nothing into the two before the XNotifyGetNext calls
        // (0x828561D4..0x828561E0). No DWARF locals are listed (the PS3 build has no XNotify queue).
        unsigned long luId;      // 0x54(r1) (pdwId)
        unsigned long luParam;   // 0x50(r1) (pParam)
        while (XNotifyGetNext(mhNotifyListener, 0, &luId, &luParam))
        {
            // ARTIST 0x82856228..0x82856244 tests 9, 0xA, 0xE in turn, then the invite id (0x2000002, held in r21),
            // and lays the invite block out first (0x82856248), then 0xE / 0xA / 9: a three-case switch whose
            // default arm holds the invite test. The four-case switch compiled to a binary tree (46.5).
            switch (luId)
            {
            case 0xE: // XN_SYS_PROFILESETTINGCHANGED
                if (miUserIndex != KU_USERINDEX_NONE)
                {
                    UpdateUserSigninState();
                    if (((1u << miUserIndex) & luParam) != 0)
                        UpdateProfileSettings();
                }
                break;
            case 0xA: // XN_SYS_STORAGEDEVICESCHANGED
                UpdateUserSigninState();
                break;
            case 9: // XN_SYS_SIGNINCHANGED
            {
                bool lbSignedIn = (luParam == 1);
                mbSignedIn = lbSignedIn;            // stb r11,0x1C(this)
                if (!lbSignedIn)
                {
                    UpdateUserSigninState();
                    if (mpListener != 0)
                        mpListener->UIClosed();     // vtable +12
                }
                break;
            }
            default:
                if (luId == 0x2000002) // XN_LIVE_INVITE_ACCEPTED
                {
                    CGS_FAIL_STREAM_AT("Invite notification processed by Gui Integration class. This could break cross game invites\n", CGS_ARTIST_FILE, 156);
                }
                break;
            }
        }
    }

    // X360 0x824F7720. Bind lrListener as the profile listener; asserts if one is already
    // attached. When the profile is already live (miState==1) the new listener is immediately
    // primed (sign-in state, current user name, current profile settings).
    void SystemUserProfile::AttachListener(Listener& lListener)
    {
        CGS_ASSERT_STREAM_AT(mpListener == 0, "SystemUserProfile::AttachListener: listener already attached", CGS_ARTIST_CGSGUIDEINTEGRATION_H_FILE, 241);

        mpListener = &lListener;            // stw r27,0x20(this)
        if (miState == E_USERSIGNINSTATE_SIGNEDIN)
        {
            lListener.SigninStateChanged(E_USERSIGNINSTATE_SIGNEDIN); // vtable +8
            mpListener->UserNameChanged(macUserName);                 // vtable +0
            UpdateProfileSettings();
        }
    }

    // X360 0x824EAC10. Unbind lrListener. If it does not match the attached listener this is
    // asserted, but the field is cleared either way (both asm branches store 0 to mpListener).
    void SystemUserProfile::DetachListener(Listener& lListener)
    {
        if (mpListener != &lListener)
        {
            CGS_FAIL_STREAM_AT("SystemUserProfile::AttachListener: listener not already attached", CGS_ARTIST_CGSGUIDEINTEGRATION_H_FILE, 261);
        }
        mpListener = 0;
    }

    // ARTIST8284CE90: read camera then vibration for the selected signed-in
    // user, and publish the same derived settings through the real Listener.
    void SystemUserProfile::UpdateProfileSettings()
    {
        const u32 luUserIndex = miUserIndex;
        if (luUserIndex == KU_USERINDEX_NONE || miState != 1 || mpListener == 0)
            return;

        const DWORD laSettingIds[2] = {
            XPROFILE_GAMER_RACE_CAMERA_LOCATION,
            XPROFILE_OPTION_CONTROLLER_VIBRATION,
        };
        // ARTIST8284CEF4 advertises a 128-byte SDK output buffer. The SDK
        // returns its settings pointer in the result header at buffer +4.
        enum { KU_READ_CAPACITY = 128 };
        union ReadBuffer
        {
            XUSER_READ_PROFILE_SETTING_RESULT mResults;
            u8 maStorage[KU_READ_CAPACITY];
        } lReadBuffer;
        CGS_STATIC_ASSERT((sizeof(ReadBuffer) == KU_READ_CAPACITY), "original profile-read capacity");
        CGS_STATIC_ASSERT((sizeof(XUSER_PROFILE_SETTING) == 40), "ARTIST profile-setting stride");
        DWORD lcbResults = sizeof(lReadBuffer);

        if (XUserReadProfileSettings(0, luUserIndex, 2, laSettingIds,
                                     &lcbResults, &lReadBuffer.mResults, 0))
        {
            CGS_FAIL_STREAM_AT(" problem reading user settings - check buffer length", CGS_ARTIST_FILE, 289);
        }
        if (lcbResults > sizeof(lReadBuffer))
        {
            CGS_FAIL_STREAM_AT(" data returned is too large ", CGS_ARTIST_FILE, 290);
        }

        const XUSER_PROFILE_SETTING* lpSettings = lReadBuffer.mResults.pSettings;
        ProfileSettings lSettings;
        lSettings.mbExternalCamera =
            (static_cast<u32>(lpSettings[0].data.nData) - 1u) > 1u;
        lSettings.miRumble = static_cast<u32>(lpSettings[1].data.nData);
        mpListener->ProfileSettingsChanged(lSettings);
    }

    // X360 0x82852440. Re-derive the current user's sign-in state (XUserGetSigninState) and,
    // when signed in, a fresh copy of the user name; if either the state or the name changed,
    // latch the new state, notify the listener (SigninStateChanged, vtable +8) and refresh the
    // name + profile settings. (This function was missing from the batch export set; recovered
    // with a one-off IDA dump of 0x82852440 -- the assert cites CgsGuideIntegration.cpp:231.)
    void SystemUserProfile::UpdateUserSigninState()
    {
        // Snapshot the cached name; a signed-in user's fresh name is read over the snapshot.
        char lacUserName[16];
        memcpy(lacUserName, macUserName, sizeof(lacUserName));

        // New state: 0 with no user selected, else XUserGetSigninState(index) != 0
        // (cntlzw/extrwi/xori == the != 0 test). Signed: ARTIST compares it with cmpwi / cmpw (0x82852494,
        // 0x828524F8), like miState.
        s32 liSignedIn;
        if (miUserIndex == KU_USERINDEX_NONE)
        {
            liSignedIn = 0;
        }
        else
        {
            liSignedIn = (XUserGetSigninState(miUserIndex) != 0) ? 1 : 0;
        }

        // A real signed-in user: re-read the name into the snapshot buffer.
        if (miUserIndex != KU_USERINDEX_NONE && liSignedIn == 1)
        {
            const u32 luErr = XUserGetName(miUserIndex, lacUserName, 0x10);
            CGS_ASSERT_STREAM_AT(luErr == 0, "XUserGetName failed", CGS_ARTIST_FILE, 231);
        }

        // Changed when the sign-in state differs, or (state unchanged) the cached name and the freshly read
        // snapshot differ (the XDK's inline strcmp, ARTIST 0x82852508..0x82852528).
        if (miState != liSignedIn || strcmp(macUserName, lacUserName) != 0)
        {
            Listener* lpListener = mpListener;   // read before the state store, as the X360 does
            miState = liSignedIn;                // stw r28, 4(this)
            if (lpListener != 0)
            {
                lpListener->SigninStateChanged(static_cast<EUserSigninState>(liSignedIn)); // vtable +8
            }
            UpdateUserName();
            UpdateProfileSettings();
        }
    }

    // X360 0x8284CD70. Re-read the console signed-in user name; if it changed from the cached copy,
    // latch the new name and notify the attached listener (Listener::UserNameChanged, vtable 0).
    void SystemUserProfile::UpdateUserName()
    {
        // ARTIST 0x8284CD84..0x8284CD9C: `stb 0` for the first byte, then memset of the other 15 (the XDK's
        // expansion of a zero initialiser).
        char lacUserName[16] = { 0 };

        // Only query the SDK for a real, signed-in user (index 4 == no-user sentinel).
        if (miUserIndex != KU_USERINDEX_NONE && miState == E_USERSIGNINSTATE_SIGNEDIN)
        {
            const u32 luErr = XUserGetName(miUserIndex, lacUserName, 0x10);
            CGS_ASSERT_STREAM_AT(luErr == 0, "XUserGetName failed", CGS_ARTIST_FILE, 182);
        }

        // Name changed -> latch it and fire the listener callback (vtable slot 0). The compare is the
        // XDK's inline strcmp (ARTIST 0x8284CE1C..0x8284CE3C).
        if (strcmp(macUserName, lacUserName) != 0)
        {
            memcpy(macUserName, lacUserName, sizeof(macUserName));
            // No DWARF entry covers this private member (the dumps list only the public ones), so the local
            // is not checkable against it. ARTIST 0x8284CE58..0x8284CE64 loads the listener into r3 once
            // and uses that register for both the test and the vtable read; a direct `mpListener->` call
            // here reloads it through a zero-extension (`slwi r3,r11,0`, 89.7).
            Listener* lpListener = mpListener;
            if (lpListener != 0)
                lpListener->UserNameChanged(macUserName);
        }
    }
}
