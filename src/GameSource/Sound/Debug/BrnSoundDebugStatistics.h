#pragma once

#include "types.hpp"
#include "rw/core/base/detail/hosttype.h"   // rw::RGBA
#include "GameShared/GameClasses/Sound/Playback/CgsVoiceProfilingData.h"

namespace CgsSound { namespace Playback { namespace Module { class Module; } } }
namespace BrnSound { namespace Module { struct SoundLogicModule; } }
namespace CgsDev { struct Debug2DImmediateRender; }

namespace BrnSound
{
namespace Debug
{
    // DecFIGS BrnSoundStatistics.h:55. The target counters are u32, including
    // their maxima. They count bytes/objects, independently of host size_t width.
    template<class T> struct Stat
    {
        Stat() : mMax(0), mCurrent(0) {}
        void Set(unsigned int luValue)
        {
            mCurrent = luValue;
            if (mMax < mCurrent)
                mMax = mCurrent;
        }
        T GetCurrent() const { return mCurrent; }
        T GetMax() const { return mMax; }
    private:
        T mMax;
        T mCurrent;
    };

    // ARTIST 0x827DF720 clears seven counters, a 128-entry history, four
    // 16-entry histories and five named voice histories. Construct's stores at
    // 0x826A1250..1290 identify the first two words as module pointers and each
    // final voice-history word as a label pointer, not padding.
    class Statistics
    {
    public:
        // Statistics() is implicit: ARTIST emits it (0x827DF720) among the compiler-made members.
        void Construct(CgsSound::Playback::Module::Module* lpPlaybackModule,
                       BrnSound::Module::SoundLogicModule* lpLogicModule);
        void Update();
        void RenderHUD(CgsDev::Debug2DImmediateRender* lpRender, bool lbDrawDacGraph);

    private:
        void RenderLine(CgsDev::Debug2DImmediateRender* lpRender, bool lbRedAlert,
                        const char* lpFormat, ...);
        void DrawGraph(CgsDev::Debug2DImmediateRender* lpRender,
                       CgsSound::Playback::VoiceProfilingData<128>* lpVoiceProfilingData,
                       rw::RGBA lColour);   // DWARF BrnSoundStatistics.h:113

        struct NamedVoiceProfilingData
        {
            CgsSound::Playback::VoiceProfilingData<16> mData;
            const char* mpcName;
        };

        CgsSound::Playback::Module::Module* mpPlaybackModule; // target +0x00
        BrnSound::Module::SoundLogicModule* mpLogicModule;    // +0x04
        f32 mfX; // +0x08
        f32 mfY; // +0x0C
        Stat<size_t> mRwacAlloc;       // +0x10
        Stat<size_t> mCsisAlloc;       // +0x18
        Stat<size_t> mPlaybackAlloc;   // +0x20
        Stat<size_t> mLogicAlloc;      // +0x28
        Stat<size_t> mVoiceCount;      // +0x30
        Stat<size_t> mContentCount;    // +0x38
        Stat<size_t> mCommandFillLevel;// +0x40
        CgsSound::Playback::VoiceProfilingData<128> mMixerProfile; // +0x48
        // Four members, not an array: the constructor and the reset in Update expand each one's loop (0x827DF78C..0x827DF828,
        // 0x826A1890..0x826A193C). X360-only (no DWARF); named after RenderHUD's rows.
        CgsSound::Playback::VoiceProfilingData<16> mPpuOverheadProfile; // +0x258
        CgsSound::Playback::VoiceProfilingData<16> mPpuCommandProfile;  // +0x2A8
        CgsSound::Playback::VoiceProfilingData<16> mPpuTimerProfile;    // +0x2F8
        CgsSound::Playback::VoiceProfilingData<16> mPpuBalanceProfile;  // +0x348
        NamedVoiceProfilingData mVoiceProfiles[5];               // +0x398
    };
}
}
