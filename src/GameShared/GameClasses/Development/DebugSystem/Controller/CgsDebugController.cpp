#include "GameShared/GameClasses/Development/DebugSystem/Controller/CgsDebugController.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <math.h>
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#define CGS_ARTIST_CGSDEBUGCONTROLLER_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Controller/CgsDebugController.cpp"
namespace CgsDev
{
    // DecFIGS CgsDebugController.cpp:120-151. ARTIST loads the writable maps
    // independently at 0x82816E1C and 0x82816E3C.
    enum AxisDirections
    {
        E_AXIS_UP,
        E_AXIS_DOWN,
        E_AXIS_LEFT,
        E_AXIS_RIGHT,
        E_AXIS_COUNT
    };

    namespace
    {
        const DebugUI::InputEvent KAE_BUTTON_MAP_TABLE[DebugController::KI_MAX_BUTTONS] =
        {
            DebugUI::E_INPUTEVENT_SELECT,
            DebugUI::E_INPUTEVENT_BACK,
            DebugUI::E_INPUTEVENT_TOGGLEPIN,
            DebugUI::E_INPUTEVENT_TOGGLECONSOLE,
            DebugUI::E_INPUTEVENT_NEXTWINDOW,
            DebugUI::E_INPUTEVENT_PREVWINDOW,
            DebugUI::E_INPUTEVENT_MAINMENU,
            DebugUI::E_INPUTEVENT_TOGGLEUI,
        };

        const u32 KA_BUTTON_MAP[DebugController::KI_MAX_BUTTONS] = { 8, 9, 10, 11, 12, 13, 4, 5 };
    }

    DebugUI::InputEvent KAE_AXIS_MAP_TABLE[E_AXIS_COUNT] =
    {
        DebugUI::E_INPUTEVENT_CURSORUP,
        DebugUI::E_INPUTEVENT_CURSORDOWN,
        DebugUI::E_INPUTEVENT_CURSORLEFT,
        DebugUI::E_INPUTEVENT_CURSORRIGHT,
    };
    DebugUI::InputEvent KAE_AXIS_MAP_TABLE_CTRL[E_AXIS_COUNT] =
    {
        DebugUI::E_INPUTEVENT_DOCKTOP,
        DebugUI::E_INPUTEVENT_DOCKBOTTOM,
        DebugUI::E_INPUTEVENT_DOCKLEFT,
        DebugUI::E_INPUTEVENT_DOCKRIGHT,
    };

    // ARTIST 0x820DBFE8 and its negation at 0x820BBDD0.
    static const f32 KF_CONTROLLER_DEAD_ZONE = 0.001f;

    const f32 DebugController::KF_KEY_REPEAT_TIME = 1.0f;

    void DebugController::Construct(const DebugUI::Metrics* lpMetrics)
    {
        // ARTIST 0x82823B54–0x82823B64 initializes the repeat timer, pad and keyboard before the assert.
        mfKeyRepeatDelay = KF_KEY_REPEAT_TIME;
        mpDebugManagerPad = 0;
        mbKeyboardPresent = InitKeyboard();
        mpMetrics = lpMetrics;
        CGS_ASSERT_AT(mpMetrics, "mpMetrics", CGS_ARTIST_CGSDEBUGCONTROLLER_FILE, 182);
        ClearPad();
        ClearKeyboard();
        ClearEvent();
        mbKeyboardLocked = false;
    }

    void DebugController::Destruct() {}

    void DebugController::Update(f32 lfTimeStep)
    {
        UpdatePad();
        UpdateKeyboard(lfTimeStep);
        if (!mbKeyboardLocked)
            CopyKeyboardToPad();
        UpdateEvent(lfTimeStep);
    }

    void DebugController::ClearPad()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_BUTTONS; ++liIndex)
            mabButtons[liIndex] = false;
        // The four axes are cleared in declaration order (DWARF CgsDebugController.h:58..:67). The XDK schedules the
        // stores as ARTIST 0x828181E8-0x828181F4 (UpdatePad's inlined copy) and 0x82823BD4-0x82823BE8 (Construct's).
        mfX = 0.0f;
        mfY = 0.0f;
        mfX2 = 0.0f;
        mfY2 = 0.0f;
    }

    void DebugController::UpdatePad()
    {
        if (!mpDebugManagerPad)
        {
            ClearPad();
            return;
        }

        if (!mpDebugManagerPad->IsConnected())
        {
            ClearPad();
            return;
        }

        mfX = mpDebugManagerPad->GetAxisValue(0);
        mfY = -mpDebugManagerPad->GetAxisValue(1);
        mfX2 = mpDebugManagerPad->GetAxisValue(2);
        mfY2 = -mpDebugManagerPad->GetAxisValue(3);
        for (s32 liIndex = 0; liIndex < KI_MAX_BUTTONS; ++liIndex)
            mabButtons[liIndex] = mpDebugManagerPad->IsButtonPressed(KA_BUTTON_MAP[liIndex]);

        if (mpDebugManagerPad->IsButtonPressed(0))
            mfY = -1.0f;
        else if (mpDebugManagerPad->IsButtonPressed(1))
            mfY = 1.0f;
        else if (mpDebugManagerPad->IsButtonPressed(2))
            mfX = -1.0f;
        else if (mpDebugManagerPad->IsButtonPressed(3))
            mfX = 1.0f;
    }

    f32 DebugController::TranslateAxis(s32 liAxisValue)
    {
        return liAxisValue < 0 ? -1.0f : (liAxisValue > 0 ? 1.0f : 0.0f);
    }

    bool DebugController::InitKeyboard()
    {
        return true;
    }

    void DebugController::ClearKeyboard()
    {
        mcKeyPress = 0;
        meSpecialKeyPress = E_KEY_NONE;
        mbShiftPressed = false;
        mbAltPressed = false;
        mbCtrlPressed = false;
    }

    void DebugController::UpdateKeyboard(f32 lfTimeStep)
    {
        ClearKeyboard();
        if (!mbKeyboardPresent)
            return;
        ReadKey(lfTimeStep);
    }

    void DebugController::ReadKey(f32 /*lfTimeStep*/)
    {
    }

    char DebugController::SimpleLocaliseKey(char lcKey) { return lcKey; }

    void DebugController::CopyKeyboardToPad()
    {
        switch (mcKeyPress)
        {
        case 8:   mabButtons[1] = true; return;
        case 9:   mabButtons[mbShiftPressed ? 5 : 4] = true; return;
        case 10:  mabButtons[0] = true; return;
        case 27:  mabButtons[7] = true; return;
        case 32:  mabButtons[6] = true; return;
        case '/': mabButtons[2] = true; return;
        case '`': mabButtons[3] = true; return;
        default: break;
        }

        if (mbShiftPressed)
        {
            if (meSpecialKeyPress == E_KEY_LEFT) mfX2 = -1.0f;
            else if (meSpecialKeyPress == E_KEY_RIGHT) mfX2 = 1.0f;
            else if (meSpecialKeyPress == E_KEY_UP) mfY2 = -1.0f;
            else if (meSpecialKeyPress == E_KEY_DOWN) mfY2 = 1.0f;
        }
        else
        {
            if (meSpecialKeyPress == E_KEY_LEFT) mfX = -1.0f;
            else if (meSpecialKeyPress == E_KEY_RIGHT) mfX = 1.0f;
            else if (meSpecialKeyPress == E_KEY_UP) mfY = -1.0f;
            else if (meSpecialKeyPress == E_KEY_DOWN) mfY = 1.0f;
        }
    }

    DebugUI::InputEvent DebugController::GetAxisEvent() const
    {
        AxisDirections leAxis;
        if (rw::math::vpu::Abs(mfX) > rw::math::vpu::Abs(mfY))
        {
            if (mfX < -KF_CONTROLLER_DEAD_ZONE) leAxis = E_AXIS_LEFT;
            else if (mfX > KF_CONTROLLER_DEAD_ZONE) leAxis = E_AXIS_RIGHT;
            else return DebugUI::E_INPUTEVENT_NONE;
        }
        else
        {
            if (mfY < -KF_CONTROLLER_DEAD_ZONE) leAxis = E_AXIS_UP;
            else if (mfY > KF_CONTROLLER_DEAD_ZONE) leAxis = E_AXIS_DOWN;
            else return DebugUI::E_INPUTEVENT_NONE;
        }

        if (mbCtrlPressed)
            return KAE_AXIS_MAP_TABLE_CTRL[leAxis];
        if (!mbShiftPressed)
            return KAE_AXIS_MAP_TABLE[leAxis];
        return DebugUI::E_INPUTEVENT_NONE;
    }

    DebugUI::InputEvent DebugController::TranslateControllerInputEvent() const
    {
        DebugUI::InputEvent leInputEvent = GetAxisEvent();
        for (s32 liIndex = 0; liIndex < KI_MAX_BUTTONS; ++liIndex)
            if (IsButtonPressed(liIndex))
                return KAE_BUTTON_MAP_TABLE[liIndex];
        return leInputEvent;
    }

    DebugUI::InputEvent DebugController::GetInputEvent(f32 lfTimeStep)
    {
        DebugUI::InputEvent leInputEvent = TranslateControllerInputEvent();
        if (leInputEvent != meLastInputEvent)
        {
            meLastInputEvent = leInputEvent;
            mfEventRepeatDelay = mpMetrics->mfAutoRepeatDelay;
            mfEventRepeatDelayMax = mpMetrics->mfAutoRepeatRate;
        }
        else
        {
            // ARTIST 0x8282A468 tests the decremented delay against zero.
            mfEventRepeatDelay -= lfTimeStep;
            if (mfEventRepeatDelay > 0.0f)
                leInputEvent = DebugUI::E_INPUTEVENT_NONE;
            else
            {
                mfEventRepeatDelay = mfEventRepeatDelayMax;
                mfEventRepeatDelayMax -= mpMetrics->mfAutoRepeatAcceleration * lfTimeStep;
                if (mfEventRepeatDelayMax < 0.0f)
                    mfEventRepeatDelayMax = 0.0f;
            }
        }
        return leInputEvent;
    }

    void DebugController::ClearEvent()
    {
        meInputEvent = DebugUI::E_INPUTEVENT_NONE;
        meLastInputEvent = DebugUI::E_INPUTEVENT_NONE;
        mfEventRepeatDelay = 0.0f;
        mfEventRepeatDelayMax = 0.0f;
    }

    void DebugController::UpdateEvent(f32 lfTimeStep)
    {
        meInputEvent = GetInputEvent(lfTimeStep);
    }

    void DebugController::LockKeyboard()
    {
        CGS_ASSERT_AT(!mbKeyboardLocked, "!mbKeyboardLocked", CGS_ARTIST_CGSDEBUGCONTROLLER_FILE, 798);
        // ARTIST 0x82823C54-0x82823C70 clears the key, special-key and modifier
        // fields as focus transfers to the command window.  Besides preserving
        // the original focus contract, this prevents the grave accent which
        // opened the console from immediately being consumed again as the
        // command-window close key in the same DebugUI::Update. The lock is set first: ARTIST
        // stores +0x39 between the cleared fields (0x82823C60), as the inlined Clear follows it.
        mbKeyboardLocked = true;
        ClearKeyboard();
    }

    void DebugController::UnlockKeyboard()
    {
        CGS_ASSERT_AT(mbKeyboardLocked, "mbKeyboardLocked", CGS_ARTIST_CGSDEBUGCONTROLLER_FILE, 815);
        mbKeyboardLocked = false;
        ClearKeyboard();
    }
}
