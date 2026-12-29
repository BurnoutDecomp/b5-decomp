#pragma once

// MassiveAdClient3::CMassiveAdObjectAudioDynamic -- a dynamic (rotation type 16) audio placement
// (vendor middleware): a composite that spawns one CMassiveAdObjectAudio slave per subscriber,
// hands each the next delivered asset and fans the placement operations out to the slaves.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectAudio.h"

namespace MassiveAdClient3
{

class CMassiveAdObjectAudioDynamic : public CMassiveAdObjectAudio
{
public:
    // fMaxDistance is not used: the console passes the leaf threshold from the not-yet-initialised
    // member (it keeps whatever the allocation held).
    CMassiveAdObjectAudioDynamic(const char* pcName, int nInvElementID, float /*fMaxDistance*/, int nRotationType,
                                 CMassiveZoneManager* pZone)
        : CMassiveAdObjectAudio(pcName, nInvElementID, mfMaxDistance, nRotationType, pZone)
        , mnCurrentAssetID(0)
        , muActiveAssetCount(0)
    {
    }
    virtual ~CMassiveAdObjectAudioDynamic();

    void Initialize() ;
    int SetAssetExpired(unsigned int nAssetID) ;
    int Tick() ;
    int ReportImpressions() ;
    void Suspend();
    void Resume();
    int SubscriberAdd(XMassiveAdClientSubscriber* pSubscriber) ;
    int GetNextAssetID() ;

    CMassiveAdObject* CreateSlaveMAO(XMassiveAdClientSubscriber* pSubscriber);

private:
    unsigned int   mnCurrentAssetID;   // asset id handed to the newest slave
    unsigned short muActiveAssetCount; // rotation steps since the last wrap
    CMassiveList   mSlaveList;         // spawned slave placements
};

} // namespace MassiveAdClient3
