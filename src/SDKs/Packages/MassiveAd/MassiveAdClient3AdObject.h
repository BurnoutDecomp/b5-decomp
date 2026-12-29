#pragma once

// MassiveAdClient3::CMassiveAdObject -- one in-game ad placement ("MAO", inventory element) of
// the MassiveAd client (vendor middleware): the delivered-asset rotation, the media download
// state machine and the impression bookkeeping its subscribers feed. The media-specific
// leaves (MassiveAdClient3Object{Texture,Audio,Video,Model}.h) supply GetBestImpression; the
// *Dynamic composites spawn one leaf "slave" per subscriber.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3.h"  // CMassiveBaseObject, CMassiveList

namespace MassiveAdClient3
{

class XMassiveAdClientSubscriber;
class CMassiveZoneManager;
class CMassiveAsset;
class CMassiveRecord;

// The ARTIST revision of the SDK impression record. GetImpression copies all
// 32 bytes at 0x82BCEC0C. The audio flag is a byte in the load at 0x82BD6C54.
typedef struct _MAD_Impression
{
    int           mnSizeType;     // +0x00 0 linear size, 1 on-screen area
    int           mnAngleType;    // +0x04 0 dot product, 1 radians, 2 degrees
    unsigned char mbInView;       // +0x08
    short         mnScreenWidth;  // +0x0A reference screen the size was measured on
    short         mnScreenHeight; // +0x0C
    unsigned int  muSize;         // +0x10
    float         mfAngle;        // +0x14
    unsigned char mbAudible;      // +0x18
    float         mfDistance;     // +0x1C
} MAD_Impression;
CGS_STATIC_ASSERT((sizeof(MAD_Impression) == 32), "the impression record is 32 bytes");

class CMassiveAdObject : public CMassiveBaseObject
{
    // The enter-zone parser sets the rotation bound and checks the state of the placements
    // it builds; the zone hands its placements over by stamping their zone.
    friend class CRequestEnterZone;

public:
    // Download / reporting states (the CMassiveBaseObject state word at +0x10).
    enum E_State
    {
        E_STATE_INVALID           = 0,
        E_STATE_INIT              = 1,
        E_STATE_REPORTING         = 2,
        E_STATE_REQUEST_MEDIA     = 18,
        E_STATE_DOWNLOADING       = 19,
        E_STATE_DOWNLOAD_COMPLETE = 20,
        E_STATE_CLEAR_BUFFER      = 21,
        E_STATE_DOWNLOAD_FAILED   = 23,
        E_STATE_ROTATE            = 24
    };

    // pZone 0 = the client core's current zone.
    CMassiveAdObject(const char* pcName, unsigned int nInvElementID, int nRotationType, CMassiveZoneManager* pZone);
    virtual ~CMassiveAdObject();

    virtual void Initialize();
    virtual int SetAssetExpired(unsigned int nAssetID);
    virtual int Tick();
    virtual int ReportImpressions();
    // These callbacks update placement state without producing a status.
    virtual void Suspend();
    virtual void Resume();
    virtual int SubscriberAdd(XMassiveAdClientSubscriber* pSubscriber);
    virtual int GetNextAssetID();

    // Folds the impression of the subscriber on pSubscriberNode into pBest when it beats it;
    // non-zero when the impression meets this placement's size/angle thresholds. The base
    // placement scores nothing.
    virtual int GetBestImpression(CMassiveListNode* pSubscriberNode, MAD_Impression* pBest);

    void BaseFindPreSubscribers(CMassiveAdObject* pAdObject);
    // ARTIST 0x82BD5B9C/0x82BD5BE0 and 0x82BD5C74 compare the delivered U32 IDs as unsigned.
    int AssetIDRemove(unsigned int uAssetID);
    int AssetIDAdd(unsigned int uAssetID);
    int SubscriberRemove(XMassiveAdClientSubscriber* pSubscriber);
    XMassiveAdClientSubscriber* SubscriberFind(XMassiveAdClientSubscriber* pSubscriber);
    // GetName and GetInvElementID are header-inline: names, signatures and bodies from
    // xmassiveadclient.lib's CodeView and COMDATs (massiveadobject.obj).
    const char*  GetName() { return mpcAdObjectName; }
    unsigned int GetInvElementID() { return mnInvElementID; }
    int GetCrexID();
    int ChangeViewState(int nViewState);
    float GetScreenRatio(unsigned short nScreenWidth, unsigned short nScreenHeight);

protected:
    int StateInit();
    int StateDownload();
    int StateClearBuffer();
    // StateReady returns 0 and StateError is empty in xmassiveadclient.lib (massiveadobject.obj); Tick's
    // compare tree (0x82BD793C, 0x82BD7948, 0x82BD798C) keeps the states that call them.
    int StateReady();
    int StateRotate();
    void StateError();
    int StateRequestMedia();
    int StateDownloadComplet();
    int SetCurrentRecord(int bDefaultAsset);
    int CheckRotation();
    int MediaDownload(int nAssetID);
    int MediaDownloadComplete(const void* pData, int nSize, unsigned int nMediaType, int nAssetID);
    int SaveImpressionRecord(MAD_Impression* pImpression);
    int UpdateImpressions(int bOutOfView);

public:
    // ARTIST constructor 0x82BD58F8 pins the offsets in this block.
    char* mpcAdObjectName;      // +0x14 (read by the zone manager's name lookup)

protected:
    CMassiveZoneManager* mpZone;            // +0x18
    CMassiveList         mSubscriberList;   // +0x1C
    CMassiveAsset*       mpCurrentAsset;    // +0x2C asset being reported on
    CMassiveAsset*       mpDownloadAsset;   // +0x30 asset whose media is downloading
public:
    CMassiveAdObject* mpMaster; // +0x34 spawning composite of a slave, or 0

protected:
    int                  mnRotationType;    // +0x38 1 fixed, 16 dynamic composite
    int                  mnViewState;       // +0x3C 1 impression, 2 view, 3 none
    CMassiveRecord*      mpCurrentRecord;   // +0x40
    unsigned char        mbSuspended;       // +0x44
    unsigned char        mbMediaDownloaded; // +0x45
public:
    unsigned int mnInvElementID; // +0x48 inventory-element id (unsigned in xmassiveadclient.lib)

protected:
    unsigned short       muAssetIDCount;    // +0x4C primary match list size (rotation bound)
    CMassiveList         mAssetIDList;      // +0x50 delivered unsigned 32-bit asset ids
};

CGS_STATIC_ASSERT((sizeof(CMassiveAdObject) == 0x60), "ARTIST placement base size");

} // namespace MassiveAdClient3
