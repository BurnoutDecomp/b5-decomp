#pragma once

// MassiveAdClient3::CMassiveAdObjectTextureDynamic -- a dynamic (rotation type 16) texture placement
// (vendor middleware): a composite that spawns one CMassiveAdObjectTexture slave per subscriber,
// hands each the next delivered asset and fans the placement operations out to the slaves.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectTexture.h"

namespace MassiveAdClient3
{

class CMassiveAdObjectTextureDynamic : public CMassiveAdObjectTexture
{
public:
    // The console passes the leaf thresholds from the not-yet-initialised members (they keep
    // whatever the allocation held); the composite never scores impressions itself.
    // __forceinline: ARTIST expands its only call (0x82BDB438 in ReadIEBlock) and keeps no copy, while the copies of the
    // audio and model composites' constructors stand at 0x82BDAC48 and 0x82BDAD58; a plain inline leaves a call.
    __forceinline CMassiveAdObjectTextureDynamic(const char* pcName, int nInvElementID, int nRotationType,
                                   CMassiveZoneManager* pZone)
        : CMassiveAdObjectTexture(pcName, nInvElementID, muMinSize, mfMinAngle, nRotationType, pZone)
        , mnCurrentAssetID(0)
        , muActiveAssetCount(0)
    {
    }
    virtual ~CMassiveAdObjectTextureDynamic();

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
