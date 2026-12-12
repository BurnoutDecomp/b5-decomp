// CgsInput::InputPads -- controller updates, player/port binding, and the jolt/rumble
// force-feedback effect engine. Reconstructed from BURNOUT_X360_ARTIST.XEX (CgsInputPads.cpp,
// methods @0x828E72xx / 0x828EFxxx / 0x828DCxxx). The class layout + member offsets are pinned in
// CgsInputPads.h (offsetof static_asserts).
//
// Source path: d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\system\input\CgsInputPads.cpp
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputPads.cpp"
#include "GameShared/GameClasses/System/Input/CgsInputPads.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (BindPlayerToPort's bound asserts)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // [DIAG] CgsDev::Log::gpDebugPrint (UpdatePadRumble witness)
#include "rw/math/fpu/scalar_operation.h"                      // rw::math::fpu::Clamp (UpdatePadRumble / FillRawData)

#include <cstdlib>   // [DIAG] std::getenv (BRN_RUMBLE_DIAG)
#include <cstring>   // std::memset (Construct clears the action-down bitmap)

// The recorded assert location is ARTIST's own literal (its string reads exactly this text).
#define CGS_ARTIST_INPUTPADS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputPads.h"

namespace CgsInput
{

    // CgsInput::InputPads::GetDebugGamePad @ 0x823A5F38 (DecFIGS DWARF CgsInputPads.h:251).
    // Reconstructed from BURNOUT_X360_ARTIST.XEX. Range-asserts liPortIndex (the two asserts are
    // non-gating tripwires under the house assert substitution), then returns the address of the
    // liPortIndex-th physical pad record: `452 * liPortIndex + this + 120`, i.e. &maPads[liPortIndex].
    // Sole caller: BrnGame::BrnGameModule::HandleInputBindResult @0x823A8C38, which forwards the
    // result to CgsDev::DebugManager::SetGamePad as the active debug-controller pad.

    DeviceX360Pad* InputPads::GetDebugGamePad(s32 liPortIndex)
    {
        CGS_ASSERT_AT(liPortIndex >= 0,
            "liPortIndex >= 0", CGS_ARTIST_INPUTPADS_H_FILE, 251 /* ARTIST 0x823A5F64 */);                          // h:251
        CGS_ASSERT_AT(liPortIndex < (s32)KU_NUMBER_OF_PADS,
            "liPortIndex < (int32_t)KU_NUMBER_OF_PADS", CGS_ARTIST_INPUTPADS_H_FILE, 252 /* ARTIST 0x823A5F88 */); // h:252

        return &maPads[liPortIndex];
    }

    // ------------------------------------------------------------------------------------------------
    // DWARF CgsInputPads.cpp:901 -- GetTotalJoltEnvelopeDuration. The total wall-clock length of one
    // ADSR envelope, summed the way UpdatePadRumble's inlined copies sum it (0x828EFD28..0x828EFD48):
    // ((release + sustain) + decay) + attack.
    // ------------------------------------------------------------------------------------------------
    f32 InputPads::GetTotalJoltEnvelopeDuration(const InputIO::JoltEnvelope& lJoltEnvelope)
    {
        return ((lJoltEnvelope.mfReleaseTime + lJoltEnvelope.mfSustainTime) + lJoltEnvelope.mfDecayTime)
             + lJoltEnvelope.mfAttackTime;
    }

    // ------------------------------------------------------------------------------------------------
    // DWARF CgsInputPads.cpp:878 -- GetTotalJoltDuration (locals lfLeftJoltTime / lfRightJoltTime). The
    // longer of the two envelopes: UpdatePadRumble's `fcmpu f0,f13 ; bgt keep ; fmr f0,f13`
    // (0x828EFD60..0x828EFD68) keeps the LEFT time only when it is strictly greater.
    // ------------------------------------------------------------------------------------------------
    f32 InputPads::GetTotalJoltDuration(const InputIO::JoltEffect& lJoltEffect)
    {
        const f32 lfLeftJoltTime  = GetTotalJoltEnvelopeDuration(lJoltEffect.mLowFreqJoltData);
        const f32 lfRightJoltTime = GetTotalJoltEnvelopeDuration(lJoltEffect.mHighFreqJoltData);
        return (lfLeftJoltTime > lfRightJoltTime) ? lfLeftJoltTime : lfRightJoltTime;
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828E7238 -- InitializePads.
    // Reset the manager's device and binding state before constructing the physical pads.
    // ------------------------------------------------------------------------------------------------
    void InputPads::InitializePads()
    {
        mInputManager.Construct();

        for (u32 luPadIndex = 0; luPadIndex < KU_NUMBER_OF_PADS; ++luPadIndex)
        {
            maPads[luPadIndex].Construct();
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828EFAF0 -- Construct.
    // Seed the per-player bind table (unbound), the per-port resolved-player ids (-1), the action
    // mapping storage (0xFF), the action-down bitmap (0), the override pointers (null), the jolt/rumble
    // time/priority/id tables, and the rumble enable flags, then InitializePads().
    // ------------------------------------------------------------------------------------------------
    void InputPads::Construct()
    {
        mbPrepared = false;   // +0xCFC = 0

        for (u32 luPadIndex = 0; luPadIndex < KU_NUMBER_OF_PADS; ++luPadIndex)
        {
            // per-player bind record + per-port resolved-player id + override ptr
            maPlayers[luPadIndex].Construct();               // +1928 + 8*i
            maiPortToPlayer[luPadIndex]   = -1;             // +1960 + 4*i
            mauOverrideDeviceState[luPadIndex] = 0;          // X360 const DeviceState* (4-byte slot), null   // +3328 + 4*i

            for (u32 j = 0; j < InputIO::PadMapping::KI_NUM_ACTION_MAPPINGS; ++j)
            {
                maaMapping[luPadIndex][j].Construct();
            }
        }

        // action-down bitmap: 2 * KU_NUMBER_OF_PADS * 112 bytes cleared (0x380 == 896)
        std::memset(maaabActionsDown, 0, sizeof(maaabActionsDown));
        miCurrentSetOfStates = 0;   // +2424

        // jolt + rumble effect timing tables: times 0.0, priorities/ids -1
        for (u32 luPort = 0; luPort < KU_NUMBER_OF_PADS; ++luPort)
        {
            for (u32 luIdx = 0; luIdx < KU_MAX_NUMBER_OF_JOLT_EFFECTS; ++luIdx)
            {
                maiJoltEffectPriorities[luPort][luIdx] = -1;
                mafJoltTime[luPort][luIdx]             = 0.0f;
            }
            for (u32 luIdx = 0; luIdx < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++luIdx)
            {
                maiRumbleIds[luPort][luIdx]               = -1;
                maiRumbleEffectPriorities[luPort][luIdx]  = -1;
                mafRumbleTime[luPort][luIdx]              = 0.0f;
            }
        }

        mbRumblePaused   = false;   // +0x10D0 = 0
        mbRumbleEnabled  = true;    // +0x10D1 = 1
        mbWheelFFEnabled = true;    // +0x10D2 = 1

        InitializePads();
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828E72C0 -- Prepare.
    // Mark prepared, re-prime the jolt/rumble timing tables, then enable rumble + un-pause. Returns
    // mbPrepared. (The PS3 resource allocator is unused on X360.)
    // ------------------------------------------------------------------------------------------------
    bool InputPads::Prepare(rw::IResourceAllocator* lpInputGeneralAllocator)
    {
        (void)lpInputGeneralAllocator;

        if (!mbPrepared)
        {
            mbPrepared = true;
        }

        // The -1 stores precede the time in each row, as in the PS3 body (DecFIGS 0xCFD2B4); ARTIST
        // bases each row on its highest array (0x828E72DC addi r11,r6,0x10b0).
        for (u32 luPort = 0; luPort < KU_NUMBER_OF_PADS; ++luPort)
        {
            for (u32 luIdx = 0; luIdx < KU_MAX_NUMBER_OF_JOLT_EFFECTS; ++luIdx)
            {
                maiJoltEffectPriorities[luPort][luIdx] = -1;
                mafJoltTime[luPort][luIdx]             = 0.0f;
            }
            for (u32 luIdx = 0; luIdx < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++luIdx)
            {
                maiRumbleIds[luPort][luIdx]              = -1;
                maiRumbleEffectPriorities[luPort][luIdx] = -1;
                mafRumbleTime[luPort][luIdx]             = 0.0f;
            }
        }

        mbRumbleEnabled = true;    // +0x10D1 = 1
        mbRumblePaused  = false;   // +0x10D0 = 0
        return mbPrepared;
    }

    // DWARF CgsInputPads.cpp (`bool Release()`, local `luPadIndex` :172; PS3 body 0xCFD594: if mbPrepared it
    // takes the manager's Release result, releases every pad, and returns mbPrepared). X360: the manager's
    // Release is the constant true and the pads release nothing, which leaves ARTIST's two loads and the one
    // conditional byte store (InputModule::Release 0x828EF160..0x828EF174).
    bool InputPads::Release()
    {
        if (mbPrepared)
        {
            mbPrepared = mInputManager.Release();
        }
        for (u32 luPadIndex = 0; luPadIndex < KU_NUMBER_OF_PADS; ++luPadIndex)
        {
            maPads[luPadIndex].Release();
        }
        return mbPrepared;
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828EFBF0 -- Destruct.
    // Reset player bindings and the manager's connection records.
    // ------------------------------------------------------------------------------------------------
    void InputPads::Destruct()
    {
        // DWARF CgsInputPads.cpp:192 int32_t i. ARTIST 0x828EFBF0..0x828EFC2C stores the four entries unrolled, last entry first (0x7b4 / 0x7a0 / 0x7a4, then
        // 0x7b0 ..., then 0x7ac ..., then 0x7a8 / 0x788 / 0x78c): a downward signed count over the three arrays, with
        // maiPortToPlayer written first in each pass. The tree's former upward loop stayed rolled.
        for (s32 i = KU_NUMBER_OF_PADS - 1; i >= 0; --i)
        {
            maiPortToPlayer[i]   = -1;
            maPlayers[i].mbBound = false;
            maPlayers[i].miPort  = -1;
        }

        mInputManager.Destruct();
    }

    // X360 0x828F8690.
    void InputPads::Update(InputIO::OutputBuffer* lpOutputBuffer)
    {
        mInputManager.UpdateConnectedDevices();

        // DWARF CgsInputPads.cpp:220..:241: luPadIndex, lePortToBind (:222), leInputPort (:224), leInputDeviceType (:225).
        for (u32 luPadIndex = 0; luPadIndex < KU_NUMBER_OF_PADS; ++luPadIndex)
        {
            const Manager::EInputPort lePortToBind = static_cast<Manager::EInputPort>(luPadIndex);
            const Manager::EInputPort leInputPort = static_cast<Manager::EInputPort>(maPads[luPadIndex].GetPort());
            const Device::EType leInputDeviceType = mInputManager.GetConnectedDeviceType(lePortToBind);

            if (leInputPort != Manager::E_INPUTPORT_INVALID)
            {
                if (leInputDeviceType == maPads[luPadIndex].GetDeviceType())
                    continue;

                mInputManager.UnbindFromPort(&maPads[luPadIndex], leInputPort);
            }
            if (leInputDeviceType != Device::E_NO_DEVICE_TYPE)
                mInputManager.BindToPort(&maPads[luPadIndex], lePortToBind);
        }

        mInputManager.Update();

        const char* const lpcAssertFile =
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputPads.cpp";

        for (s32 liPortIndex = 0; liPortIndex < static_cast<s32>(KU_NUMBER_OF_PADS); ++liPortIndex)
        {
            // DWARF CgsInputPads.cpp:256 / :257: luButtonIndex, lafNewRawButtonData (34 on PS3; the X360 table is
            // KU_NUMBER_OF_CONTROLS) cleared one element per pass (ARTIST 0x828F8788..0x828F879C: a 28-pass loop of `stw`).
            f32 lafNewRawButtonData[KU_NUMBER_OF_CONTROLS];
            for (u32 luButtonIndex = 0; luButtonIndex < KU_NUMBER_OF_CONTROLS; ++luButtonIndex)
            {
                lafNewRawButtonData[luButtonIndex] = 0.0f;
            }
            InputIO::PadOutputInformation* lpPadOutInfo = lpOutputBuffer->GetPadInfo(liPortIndex);
            InputIO::ActionInfo* lpActionInfo = lpPadOutInfo->GetActionInfo();   // DWARF :265; ARTIST 0x828F87B8 `addi r27,r25,0x18`
            DeviceX360Pad& lrPad = maPads[liPortIndex];

            const s32 liPlayerIndex = maiPortToPlayer[liPortIndex];
            lpPadOutInfo->muConnectionWord = static_cast<u32>(liPlayerIndex);
            if (maiPortToPlayer[liPortIndex] != -1)
            {
                if (maiPortToPlayer[liPortIndex] != liPlayerIndex)
                {
                    CgsDev::Assert::BeginAssert();
                    CgsDev::Assert::FireAssert("maPorts[liPortIndex].GetPlayerID() == liPlayerIndex", CGS_ASSERT_LOCATION(lpcAssertFile, 274));
                    CgsDev::Assert::EndAssert();
                }
                if (!maPlayers[liPlayerIndex].mbBound)
                {
                    CgsDev::Assert::BeginAssert();
                    CgsDev::Assert::FireAssert("maPlayers[liPlayerIndex].IsConnected()", CGS_ASSERT_LOCATION(lpcAssertFile, 275));
                    CgsDev::Assert::EndAssert();
                }
                lpPadOutInfo->meControllerState = lrPad.GetDeviceType();

                if (lrPad.IsConnected())
                {
                    FillRawData(lafNewRawButtonData, lpPadOutInfo->GetAxisInfo(), liPortIndex);
                }
                else
                {
                    if (maiPortToPlayer[liPortIndex] == -1)
                    {
                        CgsDev::Assert::BeginAssert();
                        CgsDev::Assert::FireAssert("maPorts[liPortIndex].IsBound()", CGS_ASSERT_LOCATION(lpcAssertFile, 288));
                        CgsDev::Assert::EndAssert();
                    }
                    InputIO::BaseInputEvent lPadDisconnectedEvent;
                    lPadDisconnectedEvent.miPlayer = liPlayerIndex;
                    lPadDisconnectedEvent.miPort = liPortIndex;
                    lpOutputBuffer->GetPadDisconnectedQueue()->AddEvent(lPadDisconnectedEvent);
                }
            }
            else
            {
                FillRawData(lafNewRawButtonData, lpPadOutInfo->GetAxisInfo(), liPortIndex);
                lpPadOutInfo->meControllerState = Device::E_PAD_DEVICE_TYPE;
            }

            // DWARF CgsInputPads.cpp:303 / :304: luActionIndex walks an action mapping's four game-id slots, liActionId is
            // the slot's action (-1 unmapped); an action keeps the largest raw value of the controls mapped to it.
            for (u32 luButtonIndex = 0; luButtonIndex < KU_NUMBER_OF_CONTROLS; ++luButtonIndex)
            {
                for (u32 luActionIndex = 0; luActionIndex < sizeof(maaMapping[liPortIndex][luButtonIndex].maiGameIds); ++luActionIndex)
                {
                    const s32 liActionId = maaMapping[liPortIndex][luButtonIndex].maiGameIds[luActionIndex];
                    if (liActionId == -1)
                        continue;

                    if (lpActionInfo[liActionId].GetValue() < lafNewRawButtonData[luButtonIndex])
                        lpActionInfo[liActionId].SetValue(lafNewRawButtonData[luButtonIndex]);
                }
            }

            if (liPortIndex == 0 && CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile())
                gpBurnoutGame->mAutoTestManager.FillKeyBindings(lpActionInfo);

            // DWARF CgsInputPads.cpp:335 lbPadIdle. ARTIST re-reads miCurrentSetOfStates for every state access (0x828F89C4,
            // 0x828F89FC: `lwz r9,0x978(r31)`), so the two sets are indexed as `miCurrentSetOfStates` and
            // `1 - miCurrentSetOfStates` in place, with no local for the previous set; the current set is written before
            // the status bits (0x828F89E8 `stb`), the 0.1f action-down threshold is the pooled literal 0x820F78E4.
            bool lbPadIdle = true;
            for (u32 luActionIndex = 0; luActionIndex < sizeof(lpPadOutInfo->maActionInfo) / sizeof(InputIO::ActionInfo);
                 ++luActionIndex)
            {
                if (!(lpActionInfo[luActionIndex].GetValue() < 0.1f))
                {
                    maaabActionsDown[miCurrentSetOfStates][liPortIndex][luActionIndex] = true;
                    lbPadIdle = false;
                    lpActionInfo[luActionIndex].SetAsDown();
                    if (maaabActionsDown[1 - miCurrentSetOfStates][liPortIndex][luActionIndex])
                        lpActionInfo[luActionIndex].SetAsNotPressed();
                    else
                        lpActionInfo[luActionIndex].SetAsPressed();
                }
                else
                {
                    maaabActionsDown[miCurrentSetOfStates][liPortIndex][luActionIndex] = false;
                    lpActionInfo[luActionIndex].SetAsUp();
                    if (maaabActionsDown[1 - miCurrentSetOfStates][liPortIndex][luActionIndex])
                    {
                        lbPadIdle = false;
                        lpActionInfo[luActionIndex].SetAsReleased();
                    }
                    else
                    {
                        lpActionInfo[luActionIndex].SetAsNotReleased();
                    }
                }
            }

            lpPadOutInfo->mbDisconnected = lbPadIdle;
        }

        miCurrentSetOfStates = 1 - miCurrentSetOfStates;
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828E7350 -- FillRawData.
    // Keep the maximum per physical control and add each axis, clamped to [-1, 1].
    // ------------------------------------------------------------------------------------------------
    void InputPads::FillRawData(f32* lafNewRawData, InputIO::AnalogueAxisInformation* lpAxisInfo, s32 liPortIndex)
    {
        for (s32 liButtonIndex = 0; liButtonIndex < static_cast<s32>(CgsInput::KU_NUMBER_OF_CONTROLS); ++liButtonIndex)
        {
            const f32 lfButtonValue = maPads[liPortIndex].GetControlValue(static_cast<u32>(liButtonIndex));
            if (lfButtonValue > lafNewRawData[liButtonIndex])
            {
                lafNewRawData[liButtonIndex] = lfButtonValue;
            }
        }

        // DWARF CgsInputPads.cpp:411: each axis keeps its running sum, clamped through SetValue (h:329).
        for (s32 liAxisIndex = 0; liAxisIndex < static_cast<s32>(KU_NUMBER_OF_AXES); ++liAxisIndex)
        {
            lpAxisInfo->SetValue(static_cast<EPadAxis>(liAxisIndex),
                rw::math::fpu::Clamp(maPads[liPortIndex].GetAxisValue(static_cast<u32>(liAxisIndex))
                                         + lpAxisInfo->GetValue(static_cast<EPadAxis>(liAxisIndex)), -1.0f, 1.0f));
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828E7618 -- UpdateJoltEnvelope.
    // ADSR-style envelope evaluated at lfTime:
    //   t < attack                          -> peak floor level (mfPeakSpeedValue)
    //   t < attack+decay                    -> lerp peak->sustain over the decay window
    //   t < attack+decay+sustain            -> sustain level (mfSustainSpeedValue)
    //   t >= attack+decay+sustain+release   -> 0
    //   otherwise (release)                 -> lerp sustain->0 over the release window
    // ------------------------------------------------------------------------------------------------
    // The assert's `>=` is ONE condition bit on the console, `fcmpu ; bge` (bc 4,lt), which is TAKEN on
    // an unordered compare, so it is spelled `!(t < x)`: a NaN time skips the assert (0x828E7640
    // fcmpu t, 0.0 (flt_82001CC0) ; 0x828E7644 bge -> 0x828E7668). Every `<` test branches past its
    // arm with a bge (0x828E7670, 0x828E7688, 0x828E76B8, 0x828E76D8), so a NaN time ends at 0.0
    // (0x828E76F4 fmr f1, f30).
    f32 InputPads::UpdateJoltEnvelope(const InputIO::JoltEnvelope& lEnvelope, f32 lfTime)
    {
        CGS_ASSERT_AT(!(lfTime < 0.0f), "lfTime >= 0.0f", CGS_ARTIST_FILE, 843);

        // DWARF cpp:844 declares lfTimeParam, and the two ramps are rw::math::fpu::Lerp<float>
        // (a + (b - a) * t, one fmadds each: 0x828E76A0, 0x828E76EC). ARTIST reads every envelope
        // field where its test needs it (0x828E7668..0x828E76E0).
        f32 lfTimeParam;
        if (lfTime < lEnvelope.mfAttackTime)
        {
            return lEnvelope.mfPeakSpeedValue;
        }
        if (lfTime < lEnvelope.mfDecayTime + lEnvelope.mfAttackTime)
        {
            lfTimeParam = (lfTime - lEnvelope.mfAttackTime) / lEnvelope.mfDecayTime;
            return lEnvelope.mfPeakSpeedValue
                 + (lEnvelope.mfSustainSpeedValue - lEnvelope.mfPeakSpeedValue) * lfTimeParam;
        }
        if (lfTime < lEnvelope.mfSustainTime + lEnvelope.mfDecayTime + lEnvelope.mfAttackTime)
        {
            return lEnvelope.mfSustainSpeedValue;
        }
        if (lfTime < lEnvelope.mfReleaseTime + lEnvelope.mfSustainTime + lEnvelope.mfDecayTime
                     + lEnvelope.mfAttackTime)
        {
            lfTimeParam = (lfTime - (lEnvelope.mfSustainTime + lEnvelope.mfDecayTime + lEnvelope.mfAttackTime))
                        / lEnvelope.mfReleaseTime;
            return lEnvelope.mfSustainSpeedValue + (0.0f - lEnvelope.mfSustainSpeedValue) * lfTimeParam;
        }
        return 0.0f;
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828DC128 -- PlayJoltEvent.
    // Resolve the requesting player to a physical port, find a jolt slot whose priority is lower than
    // the request (or an empty one), and store the effect there.
    // ------------------------------------------------------------------------------------------------
    void InputPads::PlayJoltEvent(const InputIO::PlayJoltEffectEvent& lJoltEvent)
    {
        s32 liPort   = lJoltEvent.miPort;
        const s32 liPlayer = lJoltEvent.miPlayer;

        if (liPort == -1)
        {
            if (!maPlayers[liPlayer].mbBound)
            {
                return;
            }
            liPort = maPlayers[liPlayer].miPort;
        }

        // DWARF cpp:527 scopes luJoltIndex to the loop; ARTIST takes the first slot the new
        // priority beats and returns from inside the loop (0x828DC188 bgt -> 0x828DC1A4).
        for (u32 luJoltIndex = 0; luJoltIndex < KU_MAX_NUMBER_OF_JOLT_EFFECTS; ++luJoltIndex)
        {
            if (lJoltEvent.miRumblePriority > maiJoltEffectPriorities[liPort][luJoltIndex])
            {
                maJoltEffects[liPort][luJoltIndex]           = lJoltEvent.mJoltEffect;
                mafJoltTime[liPort][luJoltIndex]             = 0.0f;
                maiJoltEffectPriorities[liPort][luJoltIndex] = lJoltEvent.miRumblePriority;
                return;
            }
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828DC208 -- PlayRumbleEvent.
    // As PlayJoltEvent but for the rumble table, also storing the rumble id + volume.
    // ------------------------------------------------------------------------------------------------
    void InputPads::PlayRumbleEvent(const InputIO::PlayRumbleEffectEvent& lRumbleEvent)
    {
        s32 liPort   = lRumbleEvent.miPort;
        const s32 liPlayer = lRumbleEvent.miPlayer;

        if (liPort == -1)
        {
            if (!maPlayers[liPlayer].mbBound)
            {
                return;
            }
            liPort = maPlayers[liPlayer].miPort;
        }

        // DWARF cpp:570 scopes luRumbleIndex to the loop; ARTIST fills the first slot the new
        // priority beats and returns from inside the loop (0x828DC268 bgt -> 0x828DC284).
        for (u32 luRumbleIndex = 0; luRumbleIndex < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++luRumbleIndex)
        {
            if (lRumbleEvent.miRumblePriority > maiRumbleEffectPriorities[liPort][luRumbleIndex])
            {
                maRumbleEffects[liPort][luRumbleIndex]           = lRumbleEvent.mJoltEffect;
                mafRumbleTime[liPort][luRumbleIndex]             = 0.0f;
                maiRumbleEffectPriorities[liPort][luRumbleIndex] = lRumbleEvent.miRumblePriority;
                maiRumbleIds[liPort][luRumbleIndex]              = lRumbleEvent.miRumbleId;
                mafRumbleVolume[liPort][luRumbleIndex]           = lRumbleEvent.mfRumbleVolume;
                return;
            }
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828DC318 -- ChangeVolumeRumbleEvent.
    // Resolve the player to a port, find the rumble slot matching the event's id, update its volume --
    // AND replace its envelope with the event's: after the `stfsx f0` volume store (0x828DC3A4) the body
    // tail-calls memcpy(&maRumbleEffects[port][slot], &event.mJoltEffect (r4+8), 0x30) at 0x828DC398..
    // 0x828DC3B8 (`addi r4,r4,8 ; li r5,0x30 ; ... ; b memcpy`). FX-RUMBLE3 2026-09-24: the envelope copy
    // was missing, so a surface rumble whose volume changed kept playing its FIRST surface's envelope.
    // ------------------------------------------------------------------------------------------------
    void InputPads::ChangeVolumeRumbleEvent(const InputIO::ChangeVolumeRumbleEffectEvent& lChangeVolumeRumbleEvent)
    {
        s32 liPort   = lChangeVolumeRumbleEvent.miPort;
        const s32 liPlayer = lChangeVolumeRumbleEvent.miPlayer;

        if (liPort == -1)
        {
            if (!maPlayers[liPlayer].mbBound)
            {
                return;
            }
            liPort = maPlayers[liPlayer].miPort;
        }

        // DWARF cpp:617 scopes luRumbleIndex to the loop; ARTIST updates the matching slot and
        // returns from inside the loop (0x828DC364 beq -> 0x828DC37C).
        for (u32 luRumbleIndex = 0; luRumbleIndex < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++luRumbleIndex)
        {
            if (lChangeVolumeRumbleEvent.miRumbleId == maiRumbleIds[liPort][luRumbleIndex])
            {
                mafRumbleVolume[liPort][luRumbleIndex] = lChangeVolumeRumbleEvent.mfRumbleVolume;
                maRumbleEffects[liPort][luRumbleIndex] = lChangeVolumeRumbleEvent.mJoltEffect;
                return;
            }
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828DBEF0 -- BindPlayerToPort (DWARF CgsInputPads.h:88; cpp :427, two StrStream locals).
    //   player > 3 (cmplwi, unsigned): "Player out of bounds. 0 <= " << player << " < " << 4 (:432) -> 3
    //   port   > 3:                    "Port out of bounds. 0 <= "   << port   << " < " << 4 (:437) -> 4
    //   player already bound: OK when maPorts[port] already names this player, else
    //                         "Player is already bound to another port. Unbind first" (:448) -> 1
    //   port already bound (maPorts[port] != -1): "Port is already bound. Unbind first" (:453) -> 2
    //   else maPlayers[player] = {bound, port} (`stw port,4 ; stb 1,0`), maPorts[port] = player -> 0.
    // Console caller: InputModule::ProcessBindRequestQueue @0x828EF1F0 (the InputPostWorld bind chain).
    // ------------------------------------------------------------------------------------------------
    EBindResult InputPads::BindPlayerToPort(s32 liPlayer, s32 liPort)
    {
        // Both bounds asserts stream into the shared assert buffer (DWARF lStrStream at cpp:432
        // and :437; gpcMessageBuffer 0x82F32260), the bound through the u32 operator<<
        // (0x821F0EC8, the index through 0x821F0E50).
        if (liPlayer < 0 || liPlayer >= static_cast<s32>(KU_NUMBER_OF_PADS))
        {
            CGS_FAIL_STREAM_AT(
                "Player out of bounds. 0 <= " << liPlayer << " < " << KU_NUMBER_OF_PADS << "\n",
                CGS_ARTIST_FILE, 432);
            return E_BINDRESULTINVALIDPLAYER;
        }
        if (liPort < 0 || liPort >= static_cast<s32>(KU_NUMBER_OF_PADS))
        {
            CGS_FAIL_STREAM_AT(
                "Port out of bounds. 0 <= " << liPort << " < " << KU_NUMBER_OF_PADS << "\n",
                CGS_ARTIST_FILE, 437);
            return E_BINDRESULTINVALIDPORT;
        }

        if (maPlayers[liPlayer].mbBound)
        {
            if (maiPortToPlayer[liPort] == liPlayer)
            {
                return E_BINDRESULTOK;
            }
            CGS_FAIL_AT("Player is already bound to another port. Unbind first", CGS_ARTIST_FILE, 448);
            return E_BINDRESULTPLAYERALREADYBOUND;
        }
        if (maiPortToPlayer[liPort] != -1)
        {
            CGS_FAIL_AT("Port is already bound. Unbind first", CGS_ARTIST_FILE, 453);
            return E_BINDRESULTPORTALREADYBOUND;
        }

        // DWARF: InputPlayer::Bind then InputPort::Bind (the port's player slot here).
        maPlayers[liPlayer].Bind(liPort);
        maiPortToPlayer[liPort] = liPlayer;
        return E_BINDRESULTOK;
    }

    // ------------------------------------------------------------------------------------------------
    // UnBindPlayer (CgsInputPads.h).
    //   player > 3 (cmplwi, unsigned): "Player out of bounds. 0 <= " << player << " < " << 4  -> 1
    //   player not bound:              "Player is already unbound"                          -> 2
    //   else maPlayers[player] = {unbound, -1}, maiPortToPlayer[its port] = -1                   -> 0
    // Console caller: InputModule::ProcessUnbindRequestQueue (the InputPostWorld unbind chain).
    // ------------------------------------------------------------------------------------------------
    EUnbindResult InputPads::UnBindPlayer(s32 liPlayer)
    {
        // ARTIST 0x828E7544: the shared assert stream (gpcMessageBuffer) at cpp:479, the bound
        // streamed through a different operator<< from the player's (0x821F0EC8 vs 0x821F0E50),
        // so it goes in as the u32 constant.
        if (liPlayer < 0 || liPlayer >= static_cast<s32>(KU_NUMBER_OF_PADS))
        {
            CGS_FAIL_STREAM_AT(
                "Player out of bounds. 0 <= " << liPlayer << " < " << KU_NUMBER_OF_PADS << "\n",
                CGS_ARTIST_FILE, 479);
            return E_UNBINDRESULTINVALIDPLAYER;
        }

        if (!maPlayers[liPlayer].mbBound)
        {
            CGS_FAIL_AT("Player is already unbound", CGS_ARTIST_FILE, 484);
            return E_UNBINDRESULTPLAYERNOTBOUND;
        }

        // DWARF cpp:487 liPort, then InputPlayer::UnBind and InputPort::UnBind (the port record
        // is the -1 player slot here).
        const s32 liPort = maPlayers[liPlayer].GetPort();
        maPlayers[liPlayer].UnBind();
        maiPortToPlayer[liPort] = -1;
        return E_UNBINDRESULTOK;
    }

    // ------------------------------------------------------------------------------------------------
    // DWARF CgsInputPads.cpp:688 -- UpdateRumble, as InputModule::ProcessRumbleRequests @0x828FFE50
    // inlines it (0x829000C4..0x829000F0): the three flag stores in the console's order (+0x10D0 pause,
    // +0x10D2 wheel force feedback, +0x10D1 enable), then UpdatePadRumble(port, maPorts[port] (the
    // `lwz r5,0(r29)` walk from +0x7A8), lfTimeStep) for each of the four ports.
    // ------------------------------------------------------------------------------------------------
    void InputPads::UpdateRumble(f32 lfTimeStep, bool lbPauseRumble, bool lbEnableRumble, bool lbEnableWheelForceFeedback)
    {
        mbRumblePaused   = lbPauseRumble;
        mbWheelFFEnabled = lbEnableWheelForceFeedback;
        mbRumbleEnabled  = lbEnableRumble;
        for (s32 liPort = 0; liPort < static_cast<s32>(KU_NUMBER_OF_PADS); ++liPort)
        {
            UpdatePadRumble(liPort, maiPortToPlayer[liPort], lfTimeStep);
        }
    }

    void InputPads::SetWheelSpring(const CgsInput::Device::WheelFFSpring& lrSpring)
    {
        mWheelFFSpring = lrSpring;
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828DC3C0 -- StopRumbleEvent.
    // Resolve the player to a port, find the rumble slot matching the id, and clear it (time 0, volume
    // 0, priority -1, id -1).
    // ------------------------------------------------------------------------------------------------
    void InputPads::StopRumbleEvent(const InputIO::StopRumbleEffectEvent& lStopRumbleEvent)
    {
        s32 liPort   = lStopRumbleEvent.miPort;
        const s32 liPlayer = lStopRumbleEvent.miPlayer;

        if (liPort == -1)
        {
            if (!maPlayers[liPlayer].mbBound)
            {
                return;
            }
            liPort = maPlayers[liPlayer].miPort;
        }

        // DWARF cpp:661 scopes luRumbleIndex to the loop; ARTIST clears the matching slot and
        // returns from inside the loop.
        for (u32 luRumbleIndex = 0; luRumbleIndex < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++luRumbleIndex)
        {
            if (lStopRumbleEvent.miRumbleId == maiRumbleIds[liPort][luRumbleIndex])
            {
                mafRumbleTime[liPort][luRumbleIndex]             = 0.0f;
                mafRumbleVolume[liPort][luRumbleIndex]           = 0.0f;
                maiRumbleEffectPriorities[liPort][luRumbleIndex] = -1;
                maiRumbleIds[liPort][luRumbleIndex]              = -1;
                return;
            }
        }
    }

    // ------------------------------------------------------------------------------------------------
    // X360 0x828EFC58 -- UpdatePadRumble (DWARF cpp :713; locals lbStopMotors / lfLeftMotorValue /
    // lfRightMotorValue, lfJolt*MotorValue, lfRumble*MotorValue; rw::math::fpu::Clamp x4).
    // Re-read instruction by instruction 2026-09-24 (FX-RUMBLE3):
    //   0x828EFC80  mbRumblePaused -> skip both effect walks (the motors stay stopped)
    //   jolts   0x828EFC98..0x828EFD90  priority > 0 (signed): left/right = the larger of the running
    //           value and each envelope (`fcmpu ; bge skip`), time += step, then EXPIRE when the new
    //           time is strictly past the longer envelope (`fcmpu f12,f0 ; ble keep`: time 0.0,
    //           priority -1) else keep the motors running
    //   rumbles 0x828EFD94..0x828EFEB4  the same with the envelope scaled by the slot volume, the time
    //           WRAPS to 0.0 past the envelope (no expiry -- a rumble loops until it is stopped), and any
    //           active rumble keeps the motors running
    //   0x828EFEB8..0x828EFEE4  DeviceX360Pad::IsConnected() inlined (autotest byte, else +0x10) gates the
    //           rest; the wheel arm publishes the FF spring (or {1.0, 0.0}) then the motors; both arms
    //           Clamp each motor to [0,1] with the fsel pair and call SetRumble, or SetRumble(0,0).
    // liPlayer is unused (r5 is never read), as on the console.
    // ------------------------------------------------------------------------------------------------
    void InputPads::UpdatePadRumble(s32 liPort, s32 liPlayer, f32 lfTimeStep)
    {
        (void)liPlayer;

        bool lbStopMotors      = true;
        f32  lfLeftMotorValue  = 0.0f;
        f32  lfRightMotorValue = 0.0f;

        if (!mbRumblePaused)
        {
            for (u32 liJoltIndex = 0; liJoltIndex < KU_MAX_NUMBER_OF_JOLT_EFFECTS; ++liJoltIndex)
            {
                if (maiJoltEffectPriorities[liPort][liJoltIndex] > 0)
                {
                    const f32 lfJoltLeftMotorValue = UpdateJoltEnvelope(maJoltEffects[liPort][liJoltIndex].mLowFreqJoltData, mafJoltTime[liPort][liJoltIndex]);
                    if (lfLeftMotorValue < lfJoltLeftMotorValue)
                    {
                        lfLeftMotorValue = lfJoltLeftMotorValue;
                    }
                    const f32 lfJoltRightMotorValue = UpdateJoltEnvelope(maJoltEffects[liPort][liJoltIndex].mHighFreqJoltData, mafJoltTime[liPort][liJoltIndex]);
                    if (lfRightMotorValue < lfJoltRightMotorValue)
                    {
                        lfRightMotorValue = lfJoltRightMotorValue;
                    }

                    mafJoltTime[liPort][liJoltIndex] = mafJoltTime[liPort][liJoltIndex] + lfTimeStep;
                    if (mafJoltTime[liPort][liJoltIndex] > GetTotalJoltDuration(maJoltEffects[liPort][liJoltIndex]))
                    {
                        mafJoltTime[liPort][liJoltIndex]             = 0.0f;
                        maiJoltEffectPriorities[liPort][liJoltIndex] = -1;
                    }
                    else
                    {
                        lbStopMotors = false;
                    }
                }
            }

            for (u32 liRumbleIndex = 0; liRumbleIndex < KU_MAX_NUMBER_OF_RUMBLE_EFFECTS; ++liRumbleIndex)
            {
                if (maiRumbleEffectPriorities[liPort][liRumbleIndex] > 0)
                {
                    const f32 lfRumbleLeftMotorValue = mafRumbleVolume[liPort][liRumbleIndex]
                        * UpdateJoltEnvelope(maRumbleEffects[liPort][liRumbleIndex].mLowFreqJoltData, mafRumbleTime[liPort][liRumbleIndex]);
                    if (lfLeftMotorValue < lfRumbleLeftMotorValue)
                    {
                        lfLeftMotorValue = lfRumbleLeftMotorValue;
                    }
                    const f32 lfRumbleRightMotorValue = mafRumbleVolume[liPort][liRumbleIndex]
                        * UpdateJoltEnvelope(maRumbleEffects[liPort][liRumbleIndex].mHighFreqJoltData, mafRumbleTime[liPort][liRumbleIndex]);
                    if (lfRightMotorValue < lfRumbleRightMotorValue)
                    {
                        lfRightMotorValue = lfRumbleRightMotorValue;
                    }

                    mafRumbleTime[liPort][liRumbleIndex] = lfTimeStep + mafRumbleTime[liPort][liRumbleIndex];
                    if (mafRumbleTime[liPort][liRumbleIndex] > GetTotalJoltDuration(maRumbleEffects[liPort][liRumbleIndex]))
                    {
                        mafRumbleTime[liPort][liRumbleIndex] = 0.0f;
                    }
                    lbStopMotors = false;
                }
            }
        }

        if (!maPads[liPort].IsConnected())
        {
            return;
        }

        if (maPads[liPort].GetDeviceType() == Device::E_WHEEL_DEVICE_TYPE)
        {
            if (!mbRumbleEnabled || mbRumblePaused || !mbWheelFFEnabled || maiPortToPlayer[liPort] == -1)
            {
                // DWARF CgsInputPads.cpp:713 lists one Device::SetWheelFFSpring call for the function (its argument is
                // a WheelFFSpring record). ARTIST builds that record in the frame (0x828EFF58 stfs 0.0 at 0x54(r1),
                // 0x828EFF5C stfs 1.0 at 0x50(r1)) and copies it with `ld ; std` to +0x80 (0x828EFF60), so the record
                // exists as an object on X360 although the variable hints name none (PS3 folds the stores into the
                // inlined setter, CgsInputDevice.h:132): the lint's D20 warning for this name stands on that.
                Device::WheelFFSpring lWheelFFSpring;
                lWheelFFSpring.mfOffset   = 0.0f;
                lWheelFFSpring.mfStrength = 1.0f;
                maPads[liPort].SetWheelFFSpring(lWheelFFSpring);
            }
            else
            {
                maPads[liPort].SetWheelFFSpring(mWheelFFSpring);
            }

            if (!lbStopMotors && mbRumbleEnabled && mbWheelFFEnabled)
            {
                lfLeftMotorValue  = rw::math::fpu::Clamp(lfLeftMotorValue, 0.0f, 1.0f);
                lfRightMotorValue = rw::math::fpu::Clamp(lfRightMotorValue, 0.0f, 1.0f);
                maPads[liPort].SetRumble(lfLeftMotorValue, lfRightMotorValue);
            }
            else
            {
                maPads[liPort].SetRumble(0.0f, 0.0f);
            }
        }
        else
        {
            if (lbStopMotors || !mbRumbleEnabled)
            {
                maPads[liPort].SetRumble(0.0f, 0.0f);
            }
            else
            {
                lfLeftMotorValue  = rw::math::fpu::Clamp(lfLeftMotorValue, 0.0f, 1.0f);
                lfRightMotorValue = rw::math::fpu::Clamp(lfRightMotorValue, 0.0f, 1.0f);
                maPads[liPort].SetRumble(lfLeftMotorValue, lfRightMotorValue);
            }
        }
    }
}

#undef CGS_ARTIST_FILE
