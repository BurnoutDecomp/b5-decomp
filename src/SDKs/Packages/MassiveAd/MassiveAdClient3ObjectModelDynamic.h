#pragma once

// MassiveAdClient3::CMassiveAdObjectModelDynamic -- a dynamic (rotation type 16) 3D-model
// placement (vendor middleware): a composite that spawns one CMassiveAdObjectModel slave per
// subscriber, hands each the next delivered asset and fans the placement operations out to
// the slaves.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectModel.h"  // CMassiveAdObjectModel

namespace MassiveAdClient3
{

class XMassiveAdClientSubscriber;

class CMassiveAdObjectModelDynamic : public CMassiveAdObjectModel
{
public:
    // uMinSize is not used: the console passes the leaf threshold from the not-yet-initialised
    // member (it keeps whatever the allocation held).
    CMassiveAdObjectModelDynamic(const char* pcName, int nInvElementID, unsigned short /*uMinSize*/,
                                 int nRotationType, CMassiveZoneManager* pZone)
        : CMassiveAdObjectModel(pcName, nInvElementID, static_cast<unsigned short>(muMinSize), nRotationType, pZone)
        , mnCurrentAssetID(0)
        , muActiveAssetCount(0)
    {
    }
    virtual ~CMassiveAdObjectModelDynamic();

    int Tick() ;
    void Resume();
    void Suspend();
    int SetAssetExpired(unsigned int nAssetId) ;
    int ReportImpressions() ;
    int SubscriberAdd(XMassiveAdClientSubscriber* pSubscriber) ;
    int GetNextAssetID() ;
    void Initialize() ;

    CMassiveAdObject* CreateSlaveMAO(XMassiveAdClientSubscriber* pSubscriber);

private:
    unsigned int   mnCurrentAssetID;   // +0x64 asset id handed to the newest slave
    unsigned short muActiveAssetCount; // +0x68 rotation steps since the last wrap
    CMassiveList   mSlaveList;         // +0x6C spawned slave placements
};

} // namespace MassiveAdClient3
