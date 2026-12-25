// Snd9::System::Init (ARTIST 0x82B85E88), the first function behind the SND-API bulk object's range
// (0x82B72E70-0x82B85E80). The X360 audio PDB lists the class; locals follow ARTIST.
#include "SDKs/EATech/include/snd/snd9_system.h"
#include "SDKs/EATech/include/snd/snd9_player.h"        // Snd9::SndErrToResult
#include "SDKs/EATech/include/snd/snd_panning_x360.h"   // SNDSYSI_init
#include "SDKs/EATech/include/snd/sndsys.h"             // sndgs, SNDSYS_getopts, SNDSYS_setopts
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Send.h"
#include "rw/audio/core/Snd9Service.h"
#include "rw/audio/core/Voice.h"

// The voice that carries the Snd9 mixer into the RWAC graph (0x83277C98; PROVISIONAL NAME, no build names it).
static rw::audio::core::Voice* gpSnd9Voice;

namespace Snd9
{

Result System::Init(rw::audio::core::PlugIn* pSubMix)
{
    rw::audio::core::System* pSystem = rw::audio::core::System::GetInstance();
    if (sndgs.installed == 1)
        return RESULT_OK;

    // Let every command queued so far run before the mixer comes up.
    pSystem->Lock();
    const u32 commandId = pSystem->muFrameCounter;
    pSystem->Unlock();
    bool complete;
    do
    {
        pSystem->Lock();
        complete = rw::audio::core::System::IsCommandComplete(pSystem, commandId);
        pSystem->Unlock();
    } while (!complete);

    SNDSYSOPTS options;
    const Result result = SndErrToResult(SNDSYS_getopts(&options));
    if (result < 0)
        return SndErrToResult(result);
    SNDSYS_setopts(&options);
    SNDSYSI_init();

    pSystem->Lock();
    rw::audio::core::PlugInRegistry* pRegistry = rw::audio::core::System::GetPlugInRegistry(pSystem);
    rw::audio::core::PlugInRegistry::PlugInHandle pSendHandle =
        pRegistry->RegisterPlugInRunTime(reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(rw::audio::core::Send::GetPlugInDescRunTime()));
    rw::audio::core::PlugInRegistry::PlugInHandle pServiceHandle =
        pRegistry->RegisterPlugInRunTime(rw::audio::core::Snd9Service::GetPlugInDescRunTime());
    if (!pSubMix)
        pSubMix = pSystem->GetMasteringSubMix();

    rw::audio::core::PlugInConfig config[2];
    config[0].pConstructorParams = 0;
    config[0].plugInHandle = pServiceHandle;
    config[0].outputChannels = 6;
    config[1].pConstructorParams = 0;
    config[1].plugInHandle = pSendHandle;
    config[1].outputChannels = 6;
    rw::audio::core::PlugIn** pPlugIns;
    gpSnd9Voice = rw::audio::core::Voice::CreateInstance(0, 2, config, &pPlugIns, rw::audio::core::System::GetInstance());
    gpSnd9Voice->mpName = "Snd9 Service";

    rw::audio::core::Send::ConnectByPointerParams connectParams;
    connectParams.pSubMix = pSubMix;
    pPlugIns[1]->Event(rw::audio::core::Send::EVENT_CONNECTBYPOINTER, &connectParams);
    pSystem->Unlock();
    return RESULT_OK;
}

} // namespace Snd9
