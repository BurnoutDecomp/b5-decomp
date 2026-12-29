#pragma once

// MassiveAdClient3::CMassiveAdObjectVideoDynamic -- a dynamic (rotation type 16) video placement
// (vendor middleware): a composite that spawns one CMassiveAdObjectVideo slave per subscriber,
// hands each the next delivered asset and fans the placement operations out to the slaves.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectVideo.h"

namespace MassiveAdClient3
{

class CMassiveAdObjectVideoDynamic : public CMassiveAdObjectVideo
{
public:
    // The console passes the size / angle thresholds from the not-yet-initialised members (they
    // keep whatever the allocation held); only the distance comes from the caller.
    // __forceinline: ARTIST expands its only call (0x82BDB4E0 in ReadIEBlock) and keeps no copy, while the copies of the
    // audio and model composites' constructors stand at 0x82BDAC48 and 0x82BDAD58; a plain inline leaves a call.
    __forceinline CMassiveAdObjectVideoDynamic(const char* pcName, int nInvElementID, float fMaxDistance, int nRotationType,
                                 CMassiveZoneManager* pZone)
        : CMassiveAdObjectVideo(pcName, nInvElementID, muMinSize, mfMinAngle, fMaxDistance, nRotationType, pZone)
        , mnCurrentAssetID(0)
        , muActiveAssetCount(0)
    {
    }
    virtual ~CMassiveAdObjectVideoDynamic();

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
