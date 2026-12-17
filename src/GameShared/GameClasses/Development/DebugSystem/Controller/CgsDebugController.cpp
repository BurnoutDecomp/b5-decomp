#include "GameShared/GameClasses/Development/DebugSystem/Controller/CgsDebugController.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <math.h>
#include <xtl.h>   // XInputGetKeystroke / XINPUT_KEYSTROKE (XDK xbox.h) for ReadKey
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

    // ARTIST has no out-of-line UpdateKeyboard: DebugManager::Update 0x82833EC8 calls ReadKey (0x82833F18) straight
    // after UpdatePad, and PS3's UpdateKeyboard (0xB19394) is a tail branch to ReadKey.
    void DebugController::UpdateKeyboard(f32 lfTimeStep)
    {
        ReadKey(lfTimeStep);
    }

    // ARTIST 0x82818378 (1,216 B). The PS3 body reads the Cell keyboard; the X360 build reads XInputGetKeystroke
    // (0x82928C20, device XUSER_INDEX_ANY, flags XINPUT_FLAG_KEYBOARD) into a stack XINPUT_KEYSTROKE at r1+0x50.
    // DWARF's local for the keystroke record is lKeyData (CgsDebugController.cpp:549).
    void DebugController::ReadKey(f32 lfTimeStep)
    {
        XINPUT_KEYSTROKE lKeyData;

        mfKeyRepeatDelay -= lfTimeStep;
        mcKeyPress = 0;
        meSpecialKeyPress = E_KEY_NONE;
        if (XInputGetKeystroke(XUSER_INDEX_ANY, XINPUT_FLAG_KEYBOARD, &lKeyData) != ERROR_SUCCESS)
            return;

        if (lKeyData.Flags & XINPUT_KEYSTROKE_KEYDOWN)
        {
            mfKeyRepeatDelay = KF_KEY_REPEAT_TIME;
        }
        else
        {
            if ((lKeyData.Flags & XINPUT_KEYSTROKE_REPEAT) && mfKeyRepeatDelay > 0.0f)
                return;
            if (lKeyData.Flags & XINPUT_KEYSTROKE_KEYUP)
                return;
        }

        mbShiftPressed = (lKeyData.Flags & XINPUT_KEYSTROKE_SHIFT) != 0;
        mbAltPressed = (lKeyData.Flags & XINPUT_KEYSTROKE_ALT) != 0;
        mbCtrlPressed = (lKeyData.Flags & XINPUT_KEYSTROKE_CTRL) != 0;

        if (lKeyData.Unicode != 0)
        {
            mcKeyPress = SimpleLocaliseKey(static_cast<char>(lKeyData.Unicode));
        }
        else
        {
            // The case bodies sit in this order in ARTIST (0x8281865C..0x8281881C), as in the PS3 body.
            switch (lKeyData.VirtualKey)
            {
            case VK_LEFT:  meSpecialKeyPress = E_KEY_LEFT; break;
            case VK_RIGHT: meSpecialKeyPress = E_KEY_RIGHT; break;
            case VK_UP:    meSpecialKeyPress = E_KEY_UP; break;
            case VK_DOWN:  meSpecialKeyPress = E_KEY_DOWN; break;
            case VK_F1:    meSpecialKeyPress = E_KEY_F1; break;
            case VK_F2:    meSpecialKeyPress = E_KEY_F2; break;
            case VK_F3:    meSpecialKeyPress = E_KEY_F3; break;
            case VK_F4:    meSpecialKeyPress = E_KEY_F4; break;
            case VK_F5:    meSpecialKeyPress = E_KEY_F5; break;
            case VK_F6:    meSpecialKeyPress = E_KEY_F6; break;
            case VK_F7:    meSpecialKeyPress = E_KEY_F7; break;
            case VK_F8:    meSpecialKeyPress = E_KEY_F8; break;
            case VK_F9:    meSpecialKeyPress = E_KEY_F9; break;
            case VK_F10:   meSpecialKeyPress = E_KEY_F10; break;
            case VK_F11:   meSpecialKeyPress = E_KEY_F11; break;
            case VK_F12:   meSpecialKeyPress = E_KEY_F12; break;
            case VK_TAB:   mcKeyPress = 9; break;
            default: break;
            }
        }
    }

    // ARTIST inlines this into ReadKey (0x82818440..0x82818464): the quote and at-sign swap
    // (0x22 <-> 0x40), where the PS3 body (0xB190A4) returns its argument.
    char DebugController::SimpleLocaliseKey(char lcKey)
    {
        switch (lcKey)
        {
        case '"': return '@';
        case '@': return '"';
        default:  return lcKey;
        }
    }

    // ARTIST 0x82816AA0 (384 B); the PS3 body (0xB18D1C, lines :692..:776) has the same shape: a key press selects a
    // button through a switch (cases in source order 10, 8, '/', '`', 9, ' ', 27: ARTIST 0x82816C38..0x82816C94),
    // and with no key press the arrow special key sets the left or right stick axis, shifted or not. The four
    // axis values are -1.0f (0x820037C8) and 1.0f (0x82001C98).
    void DebugController::CopyKeyboardToPad()
    {
        if (mcKeyPress != 0)
        {
            switch (mcKeyPress)
            {
            case 10:  mabButtons[0] = true; break;
            case 8:   mabButtons[1] = true; break;
            case '/': mabButtons[2] = true; break;
            case '`': mabButtons[3] = true; break;
            case 9:
                if (mbShiftPressed)
                    mabButtons[5] = true;
                else
                    mabButtons[4] = true;
                break;
            case ' ': mabButtons[6] = true; break;
            case 27:  mabButtons[7] = true; break;
            }
        }
        else if (mbShiftPressed)
        {
            switch (meSpecialKeyPress)
            {
            case E_KEY_LEFT:  mfX2 = -1.0f; break;
            case E_KEY_RIGHT: mfX2 = 1.0f; break;
            case E_KEY_UP:    mfY2 = -1.0f; break;
            case E_KEY_DOWN:  mfY2 = 1.0f; break;
            }
        }
        else
        {
            switch (meSpecialKeyPress)
            {
            case E_KEY_LEFT:  mfX = -1.0f; break;
            case E_KEY_RIGHT: mfX = 1.0f; break;
            case E_KEY_UP:    mfY = -1.0f; break;
            case E_KEY_DOWN:  mfY = 1.0f; break;
            }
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
        {
            if (IsButtonPressed(liIndex))
            {
                leInputEvent = KAE_BUTTON_MAP_TABLE[liIndex];
                break;
            }
        }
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
