#include "GameSource/Sound/Debug/BrnSoundDebugStatistics.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Sound/CgsTestBedAllocator.h"
#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "rw/audio/core/PlugIn.h"

#include <cstdarg>
#include <cstdio>
#include <cmath>

// ARTIST compiled this file as BrnSoundStatistics.cpp through the GameSource unity (0x820AFF28).
#define BRN_SOUNDSTATISTICS_CPP_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/BrnSoundStatistics.cpp"

// BrnRootSoundModule.cpp owns the four real allocator wrappers (DecFIGS :57..60).
extern CgsSound::TestBed::Allocator gRwacTestBedAlloc;
extern CgsSound::TestBed::Allocator gCsisTestBedAlloc;
extern CgsSound::TestBed::Allocator gPlaybackTestBedAlloc;
extern CgsSound::TestBed::Allocator gLogicTestBedAlloc;

// DWARF BrnSoundStatistics.cpp:22, ARTIST 0x820AA7AC. RenderHUD loads the threshold again for every row, as the named constant does
// here; ARTIST's loads go to a second 99.0 (0x820AFF04), so nothing there reads the word, and an unread word stays in the block only
// when the constant is external.
extern const f32 KF_RED_ALERT_THRESHOLD = 99.0f;

namespace BrnSound
{
namespace Debug
{
// BrnDebugComponent.cpp:48; ARTIST byte_82FFB93E.
extern bool gbResetStatistics;

// Inlined by DebugComponent::Construct, ARTIST 0x826A1250..0x826A1290.
void Statistics::Construct(CgsSound::Playback::Module::Module* lpPlaybackModule,
                           BrnSound::Module::SoundLogicModule* lpLogicModule)
{
    mpPlaybackModule = lpPlaybackModule;
    mpLogicModule = lpLogicModule;
    mVoiceProfiles[0].mpcName = "AEMS Voices";    // 0x820AD404
    mVoiceProfiles[1].mpcName = "Splicer Voices"; // 0x820AD3F4
    mVoiceProfiles[2].mpcName = "Master Voices";  // 0x820AD3E4
    mVoiceProfiles[3].mpcName = "Submix Voices";  // 0x820AD3D4
    mVoiceProfiles[4].mpcName = "Player Voices";  // 0x820AD3C4
}

// ARTIST 0x826A15E0. Reset is a held menu toggle: sample it once, clear each
// voice history before its new sample, and clear the mixer/PPU histories after.
// The allocation/object high-water marks survive that reset.
void Statistics::Update()
{
    mRwacAlloc.Set(gRwacTestBedAlloc.GetBytesAllocated());
    mCsisAlloc.Set(gCsisTestBedAlloc.GetBytesAllocated());
    mPlaybackAlloc.Set(gPlaybackTestBedAlloc.GetBytesAllocated());
    mLogicAlloc.Set(gLogicTestBedAlloc.GetBytesAllocated());
    mVoiceCount.Set(mpPlaybackModule->GetEnvironment().GetNumberOfActiveVoices());
    mContentCount.Set(mpPlaybackModule->GetEnvironment().GetNumberOfActiveContent());

    const bool lbReset = gbResetStatistics;
    for (u32 luType = 0; luType < CgsSound::Playback::Voice::E_VOICETYPE_COUNT; ++luType)
    {
        if (lbReset)
            mVoiceProfiles[luType].mData.Reset();
        const f32 lfTicks = mpPlaybackModule->GetEnvironment().GetVoiceTypeTickTotal(
            static_cast<CgsSound::Playback::Voice::EProfileVoiceType>(luType));
        mVoiceProfiles[luType].mData.SubmitNewTime(lfTicks, 0.000375f); // flt_820AE1F0
    }
    if (lbReset)
    {
        mMixerProfile.Reset();
        mPpuOverheadProfile.Reset();
        mPpuCommandProfile.Reset();
        mPpuTimerProfile.Reset();
        mPpuBalanceProfile.Reset();
    }

    // The target stores zero to current (+0x44); there is no queue query here.
    mCommandFillLevel.Set(0);
}

// ARTIST 0x82689528. r3=this, r4=renderer, r5=alert, r6=format, r7..=varargs.
// Inline, as the PS3 build shows: it stands there among the templates and thunks (0x8EB734), away from the file's ordinary functions
// (RenderHUD 0x841DE4). ARTIST agrees: RenderHUD's frame (0xb0 bytes, 0x826A196C) lacks the second argument area that the
// compiler reserves for a variadic callee whose body it has already compiled.
inline void Statistics::RenderLine(CgsDev::Debug2DImmediateRender* lpRender, bool lbRedAlert,
                            const char* lpFormat, ...)
{
    char lacBuffer[256];
    va_list lList;
    va_start(lList, lpFormat);
    ::vsnprintf(lacBuffer, sizeof(lacBuffer), lpFormat, lList);
    va_end(lList);

    // ARTIST 0x82689574: white first, overwritten for a red alert (DWARF lColour, cpp:70).
    CgsDev::RGBA lColour = rw::RGBA(255, 255, 255, 255);
    if (lbRedAlert)
        lColour = rw::RGBA(255, 0, 0, 255);
    lpRender->DrawTextWithBackground(lacBuffer, mfX, mfY, 20.0f,
                                     lColour, rw::RGBA(0, 0, 0, 128), 0.0f);
    mfY += 16.0f;
}

// ARTIST 0x826A1470. r4=renderer, r5=history, r6=packed RGBA; Vector2 values
// reach DrawLine in vector registers. The oldest sample starts at (120,y),
// then all 128 samples are drawn left-to-right, ending at x=1000.
void Statistics::DrawGraph(CgsDev::Debug2DImmediateRender* lpRender,
                           CgsSound::Playback::VoiceProfilingData<128>* lpVoiceProfilingData,
                           rw::RGBA lColour)
{
    // ARTIST 0x826A14B0: BrnSoundStatistics.cpp:87 on the unity path (string 0x820AFF28); DWARF
    // locals lfX :89, luHistoryIndex :92, lv2LineStart :94, then lfTime :99 / lv2LineEnd :101.
    CGS_ASSERT_AT(lpVoiceProfilingData, "lpVoiceProfilingData", BRN_SOUNDSTATISTICS_CPP_FILE, 87);
    f32 lfX = 126.875f;
    u32 luHistoryIndex;
    Vector2 lv2LineStart(120.0f,
        700.0f - lpVoiceProfilingData->GetTimeByIndex(127) * 6.0f);
    for (luHistoryIndex = 128; luHistoryIndex != 0; --luHistoryIndex)
    {
        const f32 lfTime = lpVoiceProfilingData->GetTimeByIndex(luHistoryIndex - 1);
        const Vector2 lv2LineEnd(lfX, 700.0f - lfTime * 6.0f);
        // Two calls, one per colour: ARTIST sets r3 / v1 / v2 before the `blt` (0x826A158C) and only
        // r4 per arm, the red arm first; a ternary colour argument selects before the vectors.
        // The 99.0 is a pooled literal (__real@42c60000, .rdata 0x820AFF04 between 6.875 and 126.875)
        // although DWARF declares the file-scope const KF_RED_ALERT_THRESHOLD (BrnSoundStatistics.cpp:22,
        // _compile/BrnSoundUnity.cpp [66,198,0,0]): the XDK loads a named const from its own symbol
        // (tried: 71.4), so the tests keep the literal.
        if (lfTime >= 99.0f)
        {
            lpRender->DrawLine(lv2LineStart, lv2LineEnd, rw::RGBA(255, 0, 0, 255));
        }
        else
        {
            lpRender->DrawLine(lv2LineStart, lv2LineEnd, lColour);
        }
        lv2LineStart = lv2LineEnd;
        lfX += 6.875f;
    }
}

// ARTIST 0x826A1960. RWAC samples are submitted while rendering, under the
// system lock, independently of Update's per-voice samples.
void Statistics::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender, bool lbDrawDacGraph)
{
    mfX = 60.0f;
    mfY = 180.0f;
    RenderLine(lpRender, false, "Memory:");
    RenderLine(lpRender, false, "* RWAC: %u \t(%u) bytes", mRwacAlloc.GetCurrent(), mRwacAlloc.GetMax());
    RenderLine(lpRender, false, "* Csis: %u \t(%u) bytes", mCsisAlloc.GetCurrent(), mCsisAlloc.GetMax());
    RenderLine(lpRender, false, "* Playback: %u \t(%u) bytes", mPlaybackAlloc.GetCurrent(), mPlaybackAlloc.GetMax());
    RenderLine(lpRender, false, "* Logic: %u \t(%u) bytes", mLogicAlloc.GetCurrent(), mLogicAlloc.GetMax());
    RenderLine(lpRender, false, "Objects:");
    RenderLine(lpRender, false, "* Voice count: %u \t(%u)", mVoiceCount.GetCurrent(), mVoiceCount.GetMax());
    RenderLine(lpRender, false, "* Content count: %u \t(%u)", mContentCount.GetCurrent(), mContentCount.GetMax());
    RenderLine(lpRender, false, "Buffers:");
    RenderLine(lpRender, false, "* Command buffer usage (percent): %u \t(%u)",
               mCommandFillLevel.GetCurrent(), mCommandFillLevel.GetMax());

    // DWARF BrnSoundStatistics.cpp:182: the guard takes the default system (no argument test survives, 0x826A1AB4..0x826A1AE8);
    // every row reads the singleton again (0x826A1AF8, 0x826A1B0C, 0x826A1B40 ..).
    CgsSound::Playback::RwacLock lRwacLock(0);
    RenderLine(lpRender, false, "* RWAC Command Buffer Usage(%u)", rw::audio::core::System::GetInstance()->muDeferredRingHighWater);
    mMixerProfile.SubmitNewTime(0.000375f /* 0x820AE1F0 */, static_cast<f32>(rw::audio::core::System::GetInstance()->muMixerCpuTicks));
    mPpuOverheadProfile.SubmitNewTime(0.000375f, static_cast<f32>(
        rw::audio::core::System::GetInstance()->muExpelVoicesCpuTicks + rw::audio::core::System::GetInstance()->muBalanceCycles +
        rw::audio::core::System::GetInstance()->muTimerExecutionCpuTicks + rw::audio::core::System::GetInstance()->muCommandExecutionCpuTicks));
    mPpuCommandProfile.SubmitNewTime(0.000375f, static_cast<f32>(rw::audio::core::System::GetInstance()->muCommandExecutionCpuTicks));
    mPpuTimerProfile.SubmitNewTime(0.000375f, static_cast<f32>(rw::audio::core::System::GetInstance()->muTimerExecutionCpuTicks));
    mPpuBalanceProfile.SubmitNewTime(0.000375f, static_cast<f32>(rw::audio::core::System::GetInstance()->muBalanceCycles));

    if (lbDrawDacGraph)
        DrawGraph(lpRender, &mMixerProfile, rw::RGBA(255, 255, 255, 255));
    RenderLine(lpRender, false, "");
    RenderLine(lpRender, false, "SPU Costs:");
    RenderLine(lpRender, mMixerProfile.GetMostRecentTime() < KF_RED_ALERT_THRESHOLD ? false : true,
               "* Mixer:        %7.3f %7.3f %7.3f", mMixerProfile.GetMostRecentTime(),
               mMixerProfile.GetAverageTime(), mMixerProfile.GetMaximumTime());
    for (u32 luType = 0; luType < 5; ++luType)
    {
        RenderLine(lpRender, mVoiceProfiles[luType].mData.GetMostRecentTime() < KF_RED_ALERT_THRESHOLD ? false : true,
                   "        * %s:   %7.3f %7.3f %7.3f", mVoiceProfiles[luType].mpcName,
                   mVoiceProfiles[luType].mData.GetMostRecentTime(), mVoiceProfiles[luType].mData.GetAverageTime(),
                   mVoiceProfiles[luType].mData.GetMaximumTime());
    }

    // All PPU rows intentionally share the total-overhead alert condition.
    // The time is read once (0x826A1CFC) and compared again for each row.
    const f32 lfOverheadTime = mPpuOverheadProfile.GetMostRecentTime();
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "");
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "PPU Costs:");
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "* Overhead:%7.3f %7.3f %7.3f",
               mPpuOverheadProfile.GetMostRecentTime(), mPpuOverheadProfile.GetAverageTime(), mPpuOverheadProfile.GetMaximumTime());
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "* Command:%7.3f %7.3f %7.3f",
               mPpuCommandProfile.GetMostRecentTime(), mPpuCommandProfile.GetAverageTime(), mPpuCommandProfile.GetMaximumTime());
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "* Timer:      %7.3f %7.3f %7.3f",
               mPpuTimerProfile.GetMostRecentTime(), mPpuTimerProfile.GetAverageTime(), mPpuTimerProfile.GetMaximumTime());
    RenderLine(lpRender, lfOverheadTime < KF_RED_ALERT_THRESHOLD ? false : true, "* Profile:   %7.3f %7.3f %7.3f",
               mPpuBalanceProfile.GetMostRecentTime(), mPpuBalanceProfile.GetAverageTime(), mPpuBalanceProfile.GetMaximumTime());
}
}
}
