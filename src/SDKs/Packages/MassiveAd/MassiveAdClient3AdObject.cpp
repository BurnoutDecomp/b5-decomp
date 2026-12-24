// MassiveAdClient3::CMassiveAdObject (vendor middleware): the ad placement's asset rotation,
// media download state machine and impression accounting, plus the media leaves' impression
// scoring (GetBestImpression).

#include "SDKs/Packages/MassiveAd/MassiveAdClient3AdObject.h"

#include <cmath>
#include <cstring>
#include <new>

#include "SDKs/Packages/MassiveAd/MassiveAdClient3Asset.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ClientCore.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectAudio.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectModel.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectTexture.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ObjectVideo.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Objects.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Record.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Subscriber.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ZoneManager.h"

namespace MassiveAdClient3
{

namespace
{

// Impression counters roll over into a fresh record past this many samples.
const unsigned short KU_MAX_IMPRESSION_SAMPLES = 40000;

// The subscriber's per-tick impression verdict (+0x54).
const int KI_IMPRESSION_NOT_SEEN  = 3;
const int KI_IMPRESSION_SEEN      = 1;
const int KI_IMPRESSION_QUALIFIED = 2;

// The diagonal of the reference screen the size thresholds are authored against.
const float KF_REFERENCE_DIAGONAL = 1280.0f;

} // anonymous namespace

// ===========================================================================
// CMassiveAdObject
// ===========================================================================

CMassiveAdObject::CMassiveAdObject(const char* pcName, unsigned int nInvElementID, int nRotationType,
                                   CMassiveZoneManager* pZone)
    : CMassiveBaseObject("CMassiveAdObject")
    , mpcAdObjectName(0)
    , mpZone(pZone)
    , mpCurrentAsset(0)
    , mpDownloadAsset(0)
    , mpMaster(0)
    , mnRotationType(nRotationType)
    , mnViewState(0)
    , mpCurrentRecord(0)
    , mbSuspended(0)
    , mbMediaDownloaded(0)
    , mnInvElementID(nInvElementID)
    , muAssetIDCount(0)
{
    if (!IsValidString(pcName))
    {
        SetLastError(-400, "");
        return;
    }

    unsigned int luLength = static_cast<unsigned int>(std::strlen(pcName)) + 1;
    mpcAdObjectName = static_cast<char*>(MassiveMalloc(luLength));
    if (mpcAdObjectName)
    {
        std::strncpy(mpcAdObjectName, pcName, luLength);
        if (!pZone)
            mpZone = CMassiveClientCore::Instance()->GetCurrentZone();
        CLog::Log(5, GetBaseObjectName(), "*ADDED MAO: %s", pcName);
    }
    else
    {
        // ARTIST 0x82BD59D8 branches over the success arm to this one at the end of the body.
        CLog::Log(2, GetBaseObjectName(), "ALLOCATION Failed in Asset() for m_pName");
        SetValid(E_STATE_INVALID);
    }
}

CMassiveAdObject::~CMassiveAdObject()
{
    CLog::Log(5, GetBaseObjectName(), "*REMOVED MAO: %s", mpcAdObjectName);
    if (mpcAdObjectName)
    {
        MassiveFree(mpcAdObjectName);
        mpcAdObjectName = 0;
    }

    mAssetIDList.GoToStart();
    while (mAssetIDList.GetCurr())
    {
        MassiveFree(mAssetIDList.GetCurrData());
        mAssetIDList.GoToNext();
    }
    mAssetIDList.RemoveAll();

    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->mpAdObject = 0;
        mSubscriberList.GoToNext();
    }
    mSubscriberList.RemoveAll();
}

void CMassiveAdObject::Initialize()
{
    BaseFindPreSubscribers(this);
}

int CMassiveAdObject::GetBestImpression(CMassiveListNode* /*pSubscriberNode*/, MAD_Impression* /*pBest*/)
{
    return 0;
}

// Hands every subscriber queued on the current zone under this placement's name to pAdObject.
void CMassiveAdObject::BaseFindPreSubscribers(CMassiveAdObject* pAdObject)
{
    if (CMassiveClientCore::Instance()->GetCurrentZone())
    {
        // ARTIST reads the name (0x82BD5B68) after the second GetCurrentZone call.
        CMassiveZoneManager* lpZone = CMassiveClientCore::Instance()->GetCurrentZone();
        lpZone->PreSubscriberAssignT(pAdObject, mpcAdObjectName);
    }
}

// Drops a delivered asset id and releases this placement's hold on the asset's media.
int CMassiveAdObject::AssetIDRemove(unsigned int uAssetID)
{
    if (!uAssetID)
    {
        SetLastError(-600, "");
        return 0;
    }

    mAssetIDList.GoToStart();
    while (mAssetIDList.GetCurr())
    {
        if (*static_cast<unsigned int*>(mAssetIDList.GetCurrData()) == uAssetID)
        {
            MassiveFree(mAssetIDList.GetCurrData());
            mAssetIDList.Remove(mAssetIDList.GetCurr(), 1);

            CMassiveAsset* lpAsset = mpZone->AssetFind(uAssetID);
            if (lpAsset)
                lpAsset->ReferenceRemove();
            return 1;
        }
        mAssetIDList.GoToNext();
    }
    return 0;
}

int CMassiveAdObject::AssetIDAdd(unsigned int uAssetID)
{
    if (!uAssetID)
    {
        SetLastError(-600, "");
        return 0;
    }

    unsigned int* lpAssetID = static_cast<unsigned int*>(MassiveMalloc(sizeof(unsigned int)));
    if (!lpAssetID)
    {
        CLog::Log(2, GetBaseObjectName(), "ALLOCATION Failed in AssetIDAdd");
        return 0;
    }
    *lpAssetID = uAssetID;

    void* lpNodeMemory = CMassiveListNode::operator new(sizeof(CMassiveListNode));
    CMassiveListNode* lpNode = lpNodeMemory ? ::new (lpNodeMemory) CMassiveListNode(lpAssetID) : 0;
    mAssetIDList.Append(lpNode);
    return 1;
}

// The asset id after the current one in delivery order (wrapping), bounded by the primary
// match list size; the first delivered id when nothing is current yet.
int CMassiveAdObject::GetNextAssetID()
{
    if (mAssetIDList.GetSize() <= 0)
    {
        SetLastError(-397, "No Assets for MAO: %s", mpcAdObjectName);
        SetValid(E_STATE_INVALID);
        return 0;
    }

    unsigned short luStep = 1;
    unsigned int luNextID = 0;
    unsigned int luCurrentID =
        mpDownloadAsset ? mpDownloadAsset->mnAssetId : (mpCurrentAsset ? mpCurrentAsset->mnAssetId : 0);

    mAssetIDList.GoToStart();
    if (mpCurrentAsset || mpDownloadAsset)
    {
        while (mAssetIDList.GetCurr())
        {
            if (luStep++ >= muAssetIDCount)
                break;

            if (*static_cast<unsigned int*>(mAssetIDList.GetCurrData()) == luCurrentID)
            {
                if (mAssetIDList.mpCurrent->mpNext)
                    mAssetIDList.GoToNext();
                else
                    mAssetIDList.GoToStart();
                luNextID = *static_cast<unsigned int*>(mAssetIDList.GetCurrData());
                break;
            }
            mAssetIDList.GoToNext();
        }

        if (!luNextID && mAssetIDList.GetSize() > 0)
        {
            mAssetIDList.GoToStart();
            luNextID = *static_cast<unsigned int*>(mAssetIDList.GetCurrData());
        }
    }
    else
    {
        if (mAssetIDList.GetSize() > 0)
            luNextID = *static_cast<unsigned int*>(mAssetIDList.GetCurrData());
    }

    CLog::Log(5, GetBaseObjectName(), "MAO: %s -> Next AssetID: %d", mpcAdObjectName, luNextID);
    return luNextID;
}

int CMassiveAdObject::StateInit()
{
    if (!mpCurrentRecord && mpZone)
    {
        CMassiveAsset* lpDefaultAsset = mpZone->AssetFind(0);
        if (lpDefaultAsset)
            mpCurrentRecord = lpDefaultAsset->RecordFind(mnInvElementID);
    }

    if ((CMassiveClientCore::Instance()->IsFlagSet(2) || mSubscriberList.GetSize() > 0) && !mpCurrentAsset &&
        !mpDownloadAsset)
    {
        SetValid(E_STATE_REQUEST_MEDIA);
    }
    return 0;
}

// Picks the asset to show next and starts its media download (or falls back to reporting on
// the default record when downloads are disabled or nothing is deliverable).
int CMassiveAdObject::StateRequestMedia()
{
    if (CMassiveClientCore::Instance()->IsFlagSetInternal(2))
    {
        SetCurrentRecord(1);
        SetValid(E_STATE_REPORTING);
        CLog::Log(4, GetBaseObjectName(), "Server Configuration: Media Download Disabled");
        return 0;
    }

    int lnAssetID = GetNextAssetID();
    if (!lnAssetID)
    {
        SetCurrentRecord(1);
        SetValid(E_STATE_REPORTING);
        CLog::Log(2, GetBaseObjectName(), "No Assets for Mao reporting on Default Crex 0: %s", mpcAdObjectName);
        return SetLastError(-397, "");
    }

    if (!mpCurrentAsset && !mpCurrentRecord)
        SetCurrentRecord(1);

    if (mpZone)
        mpDownloadAsset = mpZone->AssetFind(lnAssetID);

    if (!mpDownloadAsset)
    {
        SetValid(E_STATE_REPORTING);
        return SetLastError(-397, "No Assets with ID: %d for Mao: %s", lnAssetID, mpcAdObjectName);
    }

    E_State leNextState;
    if (!MediaDownload(mpDownloadAsset->mnAssetId))
    {
        CLog::Log(5, GetBaseObjectName(), "Asset will not download media %s, subscriber handling: %s", mpDownloadAsset->mpcUrl,
                   mpcAdObjectName);
        leNextState = E_STATE_DOWNLOAD_COMPLETE;
    }
    else
    {
        mpDownloadAsset->RequestDownloadBinary();
        leNextState = E_STATE_DOWNLOADING;
    }
    SetValid(leNextState);
    return 0;
}

int CMassiveAdObject::StateDownload()
{
    if (mpDownloadAsset)
    {
        switch (mpDownloadAsset->GetValid())
        {
        case E_STATE_DOWNLOADING:
            break;

        case E_STATE_DOWNLOAD_COMPLETE:
            SetValid(E_STATE_DOWNLOAD_COMPLETE);
            break;

        case E_STATE_DOWNLOAD_FAILED:
            if (mnRotationType == 1)
            {
                SetLastError(-396, "");
                mpDownloadAsset = 0;
                SetValid(E_STATE_DOWNLOAD_FAILED);
            }
            else
            {
                SetLastError(-396, "");
                SetValid(E_STATE_ROTATE);
            }
            break;

        default:
            CLog::Log(5, GetBaseObjectName(), "Generic StateDownload Error. State: %d", mpDownloadAsset->mnField48);
            break;
        }
    }
    else
    {
        SetValid(E_STATE_INIT);
        return SetLastError(-397, "Invalid Download Asset");
    }
    return 0;
}

// The downloaded asset becomes the one on show: subscribers get its media, the record and
// view state follow it.
int CMassiveAdObject::StateDownloadComplet()
{
    mbMediaDownloaded = 1;
    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->SetMediaDownloaded(1);
        mSubscriberList.GoToNext();
    }

    if (mnRotationType == 4 || mnRotationType == 32)
    {
        // Hold the swap while any subscriber still has the placement in view.
        mSubscriberList.GoToStart();
        while (mSubscriberList.GetCurr())
        {
            if (static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->GetImpression(0)->mbInView)
                return 0;
            mSubscriberList.GoToNext();
        }
    }

    mpCurrentAsset = mpDownloadAsset;
    mpDownloadAsset = 0;
    if (!mpCurrentAsset || !mpCurrentAsset->mpMediaBuffer)
        CLog::Log(5, GetBaseObjectName(), "Invalid Reporting Asset for MAO: %s", mpcAdObjectName);

    CMassiveOrder* lpOrder = mpCurrentAsset->GetOrder();
    if (lpOrder)
        lpOrder->ResetCurrentSum();

    if (!MediaDownloadComplete(mpCurrentAsset->GetDataBuffer(), mpCurrentAsset->GetSize(),
                               mpCurrentAsset->GetAssetType(), mpCurrentAsset->GetID()))
    {
        SetLastError(-396, "");
        CLog::Log(5, GetBaseObjectName(), "Subscriber (%s) Failed MediaDownloadComplete(), defaulting to Crex 0 URL: %s",
                  mpcAdObjectName, mpCurrentAsset ? mpCurrentAsset->GetURL() : "NULL");
        mpCurrentAsset = 0;
        mpDownloadAsset = 0;
        SetValid(E_STATE_REPORTING);
        return 0;
    }

    SetCurrentRecord(0);
    ChangeViewState(3);
    if (!CMassiveClientCore::Instance()->IsFlagSet(1))
        SetValid(E_STATE_CLEAR_BUFFER);
    else
        SetValid(E_STATE_REPORTING);
    CLog::Log(5, GetBaseObjectName(), "Media Downloaded for MAO: %s Asset: %d", mpcAdObjectName, GetCrexID());
    return 0;
}

int CMassiveAdObject::StateClearBuffer()
{
    if (mpCurrentAsset)
        mpCurrentAsset->ClearMediaBuffer(0);
    SetValid(E_STATE_REPORTING);
    return 0;
}

// Picks the record impressions are reported into: the current asset's, or the zone's
// default (asset id 0) one when there is no current asset, bDefaultAsset is set or nobody
// subscribes.
int CMassiveAdObject::SetCurrentRecord(int bDefaultAsset)
{
    if (mpCurrentAsset && !bDefaultAsset && mSubscriberList.GetSize())
    {
        mpCurrentRecord = mpCurrentAsset->RecordFind(mnInvElementID);
    }
    else
    {
        CMassiveAsset* lpAsset = mpZone->AssetFind(0);
        if (lpAsset)
            mpCurrentRecord = lpAsset->RecordFind(mnInvElementID);
        else
            return 0;
    }
    return 1;
}

int CMassiveAdObject::StateReady()
{
    return 0;
}

int CMassiveAdObject::StateRotate()
{
    if (mnRotationType == 1 || mAssetIDList.GetSize() < 2)
    {
        mAssetIDList.GoToStart();
        if (mAssetIDList.mpCurrent && mpCurrentAsset &&
            *static_cast<unsigned int*>(mAssetIDList.GetCurrData()) != mpCurrentAsset->mnAssetId)
        {
            SetValid(E_STATE_REQUEST_MEDIA);
            return 0;
        }

        CLog::Log(5, GetBaseObjectName(), "Rotate failed for MAO: %s Type: %d Assets: %d", mpcAdObjectName, mnRotationType,
                  mAssetIDList.GetSize());
        SetValid(E_STATE_REPORTING);
        return -395;
    }

    SetValid(E_STATE_REQUEST_MEDIA);
    return 0;
}

void CMassiveAdObject::StateError()
{
}

int CMassiveAdObject::GetCrexID()
{
    return mpCurrentAsset ? mpCurrentAsset->mnCrex : 0;
}

// Runs one step of the download state machine, scores impressions while the placement is
// reporting or downloading, then ticks every subscriber (handing on this placement's error).
int CMassiveAdObject::Tick()
{
    if (mbSuspended)
        return -392;

    ClearLastError();
    switch (GetValid())
    {
    case E_STATE_INIT:
        StateInit();
        break;
    case E_STATE_REQUEST_MEDIA:
        StateRequestMedia();
        break;
    case E_STATE_DOWNLOADING:
        StateDownload();
        break;
    case E_STATE_DOWNLOAD_COMPLETE:
        StateDownloadComplet();
        break;
    case E_STATE_CLEAR_BUFFER:
        StateClearBuffer();
        break;
    case E_STATE_REPORTING:
        StateReady();
        break;
    case E_STATE_DOWNLOAD_FAILED:
    case E_STATE_INVALID:
        StateError();
        break;
    case E_STATE_ROTATE:
        StateRotate();
        break;
    }

    if (GetValid() == E_STATE_REPORTING || GetValid() > E_STATE_REQUEST_MEDIA)
    {
        UpdateImpressions(0);
        CheckRotation();
    }

    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->SetLastError(0);
        static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->Tick();
        if (!static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->GetLastError() && mnLastError)
            static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->mnLastError = mnLastError;
        mSubscriberList.GoToNext();
    }
    return 0;
}

// Scores every subscriber's latest impression and records the best one; bOutOfView forces
// the "not in view" state (suspend).
int CMassiveAdObject::UpdateImpressions(int bOutOfView)
{
    if (mSubscriberList.GetSize() <= 0)
        return 0;

    unsigned long long luLastTick = CMassiveClientCore::Instance()->GetTimeTickLast();
    if (mpCurrentRecord)
    {
        // A sample stamp older than the last client tick is stale (the placement was not
        // ticked meanwhile): restart the duration count.
        CMassiveRecordImpression* lpImpression = &mpCurrentRecord->mImpression0;
        if (lpImpression && lpImpression->mnField50 > 0 && lpImpression->mnField50 != luLastTick)
            lpImpression->mnField50 = 0;

        lpImpression = &mpCurrentRecord->mImpression1;
        if (lpImpression && lpImpression->mnField50 > 0 && lpImpression->mnField50 != luLastTick)
            lpImpression->mnField50 = 0;
    }

    MAD_Impression lBest;
    std::memset(&lBest, 0, sizeof(lBest));

    int lbQualified = 0;
    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        if (!mbMediaDownloaded ||
            static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData())->HasMediaDownloaded())
        {
            if (GetBestImpression(mSubscriberList.GetCurr(), &lBest))
                lbQualified = 1;
        }
        mSubscriberList.GoToNext();
    }

    int lnViewState;
    if (!bOutOfView && (lBest.mbInView || lBest.mbAudible))
        lnViewState = lbQualified ? 2 : 1;
    else
        lnViewState = 3;

    if (lnViewState != mnViewState)
        ChangeViewState(lnViewState);
    return SaveImpressionRecord(&lBest);
}

// Decides whether the asset on show should rotate out: its order's minimum display time has
// passed, or the order's frequency cap is exhausted (which also expires the order's assets).
// Moves to the rotate state and returns 1 when so.
int CMassiveAdObject::CheckRotation()
{
    if (mnRotationType == 1 || !mpCurrentAsset || !mpCurrentRecord || !mpCurrentRecord->mImpression1.msField58)
        return 0;

    int lbRotate = 0;
    CMassiveOrder* lpOrder = mpCurrentAsset->GetOrder();
    if (GetValid() == E_STATE_REPORTING && mAssetIDList.GetSize() > 1 &&
        lpOrder->mnField1C > mpCurrentAsset->mnField4C)
    {
        CLog::Log(5, GetBaseObjectName(), "Rotate: Minimum Time Reached for Mao: %s IE: %d Crex: %d", mpcAdObjectName,
                  mnInvElementID, mpCurrentAsset->mnCrex);
        lbRotate = 1;
    }

    int lnState = GetValid();
    if ((lnState == E_STATE_REPORTING || lnState == E_STATE_DOWNLOADING || lnState == E_STATE_DOWNLOAD_COMPLETE ||
         lnState == E_STATE_CLEAR_BUFFER) &&
        (mAssetIDList.GetSize() > 1 || mnRotationType == 16) && lpOrder && lpOrder->GetFrequencyCap() &&
        lpOrder->GetSumSession() > lpOrder->GetFrequencyCap())
    {
        CLog::Log(6, GetBaseObjectName(), "Rotate: Frequency Cap Reached for Crex: %d", GetCrexID());
        mpZone->SetAssetExpiredByOrderID(lpOrder->GetID());
        if (mpMaster && mpMaster->SetAssetExpired(mpCurrentAsset->mnAssetId))
        {
            CLog::Log(5, GetBaseObjectName(), "Rotate: Frequency Cap Reached for Mao: %s IE: %d Crex: %d", mpcAdObjectName,
                      mnInvElementID, GetCrexID());
        }
        if (GetValid() == E_STATE_REPORTING)
            lbRotate = 1;
    }

    if (lbRotate)
        SetValid(E_STATE_ROTATE);
    return lbRotate;
}

// Expires a delivered asset id from the rotation, never the one currently shown or the
// placement's only asset.
int CMassiveAdObject::SetAssetExpired(unsigned int nAssetID)
{
    unsigned short luStep = 0;
    if (mAssetIDList.GetSize() == 1)
    {
        CLog::Log(6, GetBaseObjectName(), "%s - FAILED: Only Asset for MAO, NOT removing", mpcAdObjectName);
        return 0;
    }

    mAssetIDList.GoToStart();
    while (mAssetIDList.GetCurr())
    {
        if (luStep++ >= muAssetIDCount)
            break;

        unsigned int luCurrentID = mpCurrentAsset ? mpCurrentAsset->GetID() : 0;
        if (luCurrentID == nAssetID)
        {
            CLog::Log(6, GetBaseObjectName(), "Current Asset, Dont remove");
            break;
        }

        if (*static_cast<unsigned int*>(mAssetIDList.GetCurrData()) == nAssetID)
        {
            AssetIDRemove(nAssetID);
            CLog::Log(6, GetBaseObjectName(), "%s - Asset Expired: %d Inv ID: %d", mpcAdObjectName, nAssetID,
                      mnInvElementID);
            return 1;
        }
        mAssetIDList.GoToNext();
    }
    return 0;
}

// Folds one tick's best impression into the active accumulator of the current record:
// running sums of size, angle and distance, the displayed time since the last sample (also
// charged to the asset's order for an impression), and a record rollover once a counter
// passes the sample cap.
int CMassiveAdObject::SaveImpressionRecord(MAD_Impression* pImpression)
{
    if (!pImpression)
        return SetLastError(-393, "");

    if (!mpCurrentRecord || !mpCurrentRecord->mpCurrentImpression)
        return -393;

    unsigned long long luNow = CMassiveClientCore::Instance()->GetTimeTickStart();

    if (CMassiveClientCore::Instance()->IsFlagSetInternal(0x400))
    {
        mpCurrentRecord->mpCurrentImpression->mnField18 = 0;
        mpCurrentRecord->mpCurrentImpression->mfField20 = 0.0f;
        mpCurrentRecord->mpCurrentImpression->mfField28 = 0.0f;
        mpCurrentRecord->mpCurrentImpression->msField24 = 0;
        mpCurrentRecord->mpCurrentImpression->msField1C = 0;
        mpCurrentRecord->mpCurrentImpression->msField2C = 0;
        mpCurrentRecord->mpCurrentImpression->mnField30 = 0;
        mpCurrentRecord->mpCurrentImpression->mnField50 = 0;
        return 0;
    }

    mpCurrentRecord->mpCurrentImpression->mfField20 += pImpression->mfAngle;
    mpCurrentRecord->mpCurrentImpression->mnField18 += pImpression->muSize;
    mpCurrentRecord->mpCurrentImpression->mfField28 += pImpression->mfDistance;
    ++mpCurrentRecord->mpCurrentImpression->msField24;
    ++mpCurrentRecord->mpCurrentImpression->msField1C;
    ++mpCurrentRecord->mpCurrentImpression->msField2C;

    unsigned long long luDuration = 0;
    if (!mpCurrentRecord->mpCurrentImpression->mnField40)
        mpCurrentRecord->mpCurrentImpression->mnField40 = luNow;

    if (mpCurrentRecord->mpCurrentImpression->mnField50)
        luDuration = luNow - mpCurrentRecord->mpCurrentImpression->mnField50;

    mpCurrentRecord->mpCurrentImpression->mnField30 += static_cast<unsigned int>(luDuration);
    mpCurrentRecord->mpCurrentImpression->mnField34 += static_cast<unsigned int>(luDuration);
    mpCurrentRecord->mpCurrentImpression->mnField38 += static_cast<unsigned int>(luDuration);

    if (mpCurrentRecord->mpCurrentImpression->mnParentRecord == 1 && mpCurrentRecord->mpAsset->mpOrder)
        mpCurrentRecord->mpAsset->mpOrder->AddSum(static_cast<unsigned int>(luDuration));

    CLog::Log(7, GetBaseObjectName(), "Record Duration: %d", luDuration);
    mpCurrentRecord->mpCurrentImpression->mnField50 = luNow;
    mpCurrentRecord->mpCurrentImpression->mnField48 = luNow;

    // ARTIST picks the crex (0x82BD75E4..0x82BD75F8) before the record type's label (0x82BD7610).
    int lnCrexID = GetCrexID();
    CLog::Log(6, GetBaseObjectName(),
              "%s %s ID: %d Crex: %d Ang: %1.2f Size: %d Fall: %1.2f Tran: %d Dur: [C: %d T: %d S: %d] - %I64d\n",
              mpCurrentRecord->mpCurrentImpression->mnParentRecord == 1
                  ? "IMPR"
                  : (mpCurrentRecord->mpCurrentImpression->mnParentRecord == 2 ? "VIEW" : "?"),
              mpcAdObjectName, mnInvElementID, lnCrexID,
              mpCurrentRecord->mpCurrentImpression->mfField20 / mpCurrentRecord->mpCurrentImpression->msField24,
              mpCurrentRecord->mpCurrentImpression->mnField18 / mpCurrentRecord->mpCurrentImpression->msField1C,
              mpCurrentRecord->mpCurrentImpression->mfField28 / mpCurrentRecord->mpCurrentImpression->msField2C,
              mpCurrentRecord->mpCurrentImpression->msField58, mpCurrentRecord->mpCurrentImpression->mnField30,
              mpCurrentRecord->mpCurrentImpression->mnField34, mpCurrentRecord->mpCurrentImpression->mnField38,
              luDuration);

    if (mpCurrentRecord->mpCurrentImpression->msField1C > KU_MAX_IMPRESSION_SAMPLES ||
        mpCurrentRecord->mpCurrentImpression->msField24 > KU_MAX_IMPRESSION_SAMPLES ||
        mpCurrentRecord->mpCurrentImpression->msField2C > KU_MAX_IMPRESSION_SAMPLES)
    {
        if (mpCurrentAsset)
        {
            mpCurrentAsset->RecordCreate(mnInvElementID);
            ChangeViewState(mnViewState);
        }
    }
    return 0;
}

int CMassiveAdObject::ReportImpressions()
{
    ChangeViewState(3);
    return 0;
}

// Switches the record's active impression accumulator: 1 the impression one, 2 the view one,
// anything else none; each switch counts as a transition on the newly active accumulator.
int CMassiveAdObject::ChangeViewState(int nViewState)
{
    if (!mpCurrentRecord)
    {
        SetValid(E_STATE_INVALID);
        return SetLastError(-393, "No Impression Record for mao: %s", mpcAdObjectName);
    }

    mnViewState = nViewState;
    switch (nViewState)
    {
    case 1:
        mpCurrentRecord->mpCurrentImpression = &mpCurrentRecord->mImpression0;
        break;
    case 2:
        mpCurrentRecord->mpCurrentImpression = &mpCurrentRecord->mImpression1;
        break;
    default:
        mpCurrentRecord->mpCurrentImpression = 0;
        return -393;
    }
    ++mpCurrentRecord->mpCurrentImpression->msField58;
    return 0;
}

// The factor that rescales a size measured on a nScreenWidth x nScreenHeight screen to the
// reference screen (cached per width).
float CMassiveAdObject::GetScreenRatio(unsigned short nScreenWidth, unsigned short nScreenHeight)
{
    static unsigned short suCachedWidth = 0;
    static float sfCachedRatio = 0.0f;

    if (nScreenWidth <= 1 || nScreenHeight <= 1)
    {
        SetLastError(-390, "Invalid ScreenSize width: %d  height %d", nScreenWidth, nScreenHeight);
        return 0.0f;
    }

    if (nScreenWidth != suCachedWidth)
    {
        suCachedWidth = nScreenWidth;
        int lnDiagonalSquared = nScreenHeight * nScreenHeight + nScreenWidth * nScreenWidth;
        sfCachedRatio = KF_REFERENCE_DIAGONAL / static_cast<float>(std::sqrt(static_cast<double>(lnDiagonalSquared)));
    }
    return sfCachedRatio;
}

XMassiveAdClientSubscriber* CMassiveAdObject::SubscriberFind(XMassiveAdClientSubscriber* pSubscriber)
{
    if (!pSubscriber)
    {
        SetLastError(-500, "");
        return 0;
    }

    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        if (pSubscriber == mSubscriberList.GetCurrData())
            return static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData());
        mSubscriberList.GoToNext();
    }
    return 0;
}

int CMassiveAdObject::SubscriberAdd(XMassiveAdClientSubscriber* pSubscriber)
{
    if (!pSubscriber)
        return SetLastError(-500, "");
    if (SubscriberFind(pSubscriber))
        return SetLastError(-499, "Name: %s", pSubscriber->mpcName);

    void* lpNodeMemory = CMassiveListNode::operator new(sizeof(CMassiveListNode));
    CMassiveListNode* lpNode = lpNodeMemory ? ::new (lpNodeMemory) CMassiveListNode(pSubscriber) : 0;
    mSubscriberList.Append(lpNode);
    pSubscriber->mpAdObject = this;

    if (GetValid() != E_STATE_INVALID && GetValid() != E_STATE_INIT)
    {
        SetValid(E_STATE_REQUEST_MEDIA);
        CLog::Log(4, GetBaseObjectName(), "New Subscriber Added To MAO, Forcing a Media Download State Change");
    }
    return 0;
}

// Unlinks a subscriber (releasing its hold on the downloading asset); the last one leaving
// resets the placement to re-initialise.
int CMassiveAdObject::SubscriberRemove(XMassiveAdClientSubscriber* pSubscriber)
{
    if (!pSubscriber)
        return SetLastError(-500, "Subscriber %s", 0);

    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        if (pSubscriber == mSubscriberList.GetCurrData())
        {
            if (mpDownloadAsset)
                mpDownloadAsset->ReferenceRemove();

            mSubscriberList.Remove(mSubscriberList.GetCurr(), 1);
            if (mSubscriberList.GetSize() <= 0)
            {
                mpDownloadAsset = 0;
                mpCurrentAsset = 0;
                mpCurrentRecord = 0;
                mnViewState = 0;
                SetValid(E_STATE_INIT);
            }
            break;
        }
        mSubscriberList.GoToNext();
    }
    return 0;
}

// Asks every subscriber whether it wants asset nAssetID's media; 1 only when all do.
int CMassiveAdObject::MediaDownload(int nAssetID)
{
    int lbAllAccept = 1;
    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        XMassiveAdClientSubscriber* lpSubscriber =
            static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData());
        if (!lpSubscriber->MediaDownload(nAssetID))
            lbAllAccept = 0;
        mSubscriberList.GoToNext();
    }
    return lbAllAccept;
}

// Hands the downloaded media to every subscriber; 1 only when all accept it.
int CMassiveAdObject::MediaDownloadComplete(const void* pData, int nSize, unsigned int nMediaType, int nAssetID)
{
    int lbAllAccept = 1;
    mSubscriberList.GoToStart();
    while (mSubscriberList.GetCurr())
    {
        XMassiveAdClientSubscriber* lpSubscriber =
            static_cast<XMassiveAdClientSubscriber*>(mSubscriberList.GetCurrData());
        if (!lpSubscriber->MediaDownloadComplete(pData, nSize, nMediaType, nAssetID))
            lbAllAccept = 0;
        mSubscriberList.GoToNext();
    }
    return lbAllAccept;
}

// ===========================================================================
// Leaf placements: impression scoring
// ===========================================================================

// Normalises the subscriber's impression (area -> linear size, angle -> cosine) and scales its
// size to the reference screen; qualifies it against the minimum size / angle and keeps it in
// pBest when its size x facing score is at least the best seen this tick.
int CMassiveAdObjectTexture::GetBestImpression(CMassiveListNode* pSubscriberNode, MAD_Impression* pBest)
{
    unsigned short luMinSize = mpCurrentAsset ? mpCurrentAsset->GetThresholdSize() : muMinSize;
    float lfMinAngle = mpCurrentAsset ? mpCurrentAsset->GetThresholdAngle() : mfMinAngle;

    XMassiveAdClientSubscriber* lpSubscriber = static_cast<XMassiveAdClientSubscriber*>(pSubscriberNode->GetOwner());
    if (!lpSubscriber)
    {
        CLog::Log(2, GetBaseObjectName(), "Invalid Subscriber: %d", 0);
        return 0;
    }

    MAD_Impression* lpImpression = lpSubscriber->GetImpression(1);
    if (!lpImpression)
    {
        CLog::Log(2, GetBaseObjectName(), "Invalid Subscriber Impression Data: %d", lpSubscriber);
        return 0;
    }

    lpSubscriber->SetViewState(KI_IMPRESSION_NOT_SEEN);
    if (lpImpression->muSize > static_cast<unsigned int>(lpImpression->mnScreenWidth * lpImpression->mnScreenHeight))
    {
        SetLastError(-390, "Invalid Impression Data: Size: (%d) Screen Size: (%d x %d)", lpImpression->muSize,
                     lpImpression->mnScreenHeight, lpImpression->mnScreenWidth);
        return 0;
    }

    if (lpImpression->mnSizeType == 1)
    {
        lpImpression->muSize = static_cast<unsigned int>(
            static_cast<float>(1.4142135623730951 /* 0x82186748 */ * sqrt(static_cast<float>(lpImpression->muSize))));
    }

    switch (lpImpression->mnAngleType)
    {
    case 1:
        if (lpImpression->mfAngle < 0.0f || lpImpression->mfAngle > 6.2831802f /* 0x82186824 */)
        {
            SetLastError(-390, "Invalid Angle Data: Radian: %3.4f", lpImpression->mfAngle);
            return 0;
        }
        lpImpression->mfAngle = cos(lpImpression->mfAngle);
        break;

    case 2:
        if (lpImpression->mfAngle < 0.0f || lpImpression->mfAngle > 360.0f)
        {
            SetLastError(-390, "Invalid Angle Data: Degrees: %d", lpImpression->mfAngle);
            return 0;
        }
        lpImpression->mfAngle = lpImpression->mfAngle * 0.01745f /* 0x82186848 */;
        lpImpression->mfAngle = cos(lpImpression->mfAngle);
        break;

    case 0:
        if (lpImpression->mfAngle < -1.0f || lpImpression->mfAngle > 1.0f)
        {
            SetLastError(-390, "Invalid Angle Data: Dot Product: %3.2f", lpImpression->mfAngle);
            return 0;
        }
        break;
    }

    CLog::Log(7, GetBaseObjectName(), "TYPE: %d : %d  SIZE: %d  ANGLE: %f ", lpImpression->mnSizeType,
              lpImpression->mnAngleType, lpImpression->muSize, lpImpression->mfAngle);
    if (!lpImpression->mbInView)
        return 0;

    int lbQualified = 0;
    lpSubscriber->SetViewState(KI_IMPRESSION_SEEN);
    lpImpression->muSize = static_cast<unsigned int>(
        GetScreenRatio(lpImpression->mnScreenWidth, lpImpression->mnScreenHeight) * lpImpression->muSize);
    CLog::Log(7, GetBaseObjectName(), "Valid Impression State for MAO: %s %d", mpcAdObjectName, GetCrexID());

    if (lpImpression->mfAngle >= lfMinAngle && lpImpression->muSize >= luMinSize && lpImpression->mfAngle < 1.001f /* 0x820BBDCC */)
    {
        lbQualified = 1;
        lpSubscriber->SetViewState(KI_IMPRESSION_QUALIFIED);
    }

    if (lpImpression->muSize * lpImpression->mfAngle >= pBest->muSize * pBest->mfAngle)
    {
        std::memcpy(pBest, lpImpression, sizeof(MAD_Impression));
        return lbQualified;
    }
    return 0;
}

// Keeps the closest audible impression in pBest (an unset best distance counts as 1); it
// qualifies within the maximum distance.
int CMassiveAdObjectAudio::GetBestImpression(CMassiveListNode* pSubscriberNode, MAD_Impression* pBest)
{
    if (pBest->mfDistance < 0.000001f /* 0x820AD47C */)
        pBest->mfDistance = 1.0f;

    XMassiveAdClientSubscriber* lpSubscriber = static_cast<XMassiveAdClientSubscriber*>(pSubscriberNode->GetOwner());
    MAD_Impression* lpImpression = lpSubscriber->GetImpression(1);
    float lfMaxDistance = mpCurrentAsset ? mpCurrentAsset->GetThresholdFalloff() : mfMaxDistance;

    lpSubscriber->SetViewState(KI_IMPRESSION_NOT_SEEN);
    if (lpImpression->mbAudible)
    {
        if (lpImpression->mfDistance <= pBest->mfDistance && lpImpression->mfDistance > -0.000001f /* 0x8218688C */)
        {
            lpSubscriber->SetViewState(KI_IMPRESSION_SEEN);
            std::memcpy(pBest, lpImpression, sizeof(MAD_Impression));
            if (lpImpression->mfDistance <= lfMaxDistance)
            {
                lpSubscriber->SetViewState(KI_IMPRESSION_QUALIFIED);
                return 1;
            }
        }
    }
    return 0;
}

// Keeps the in-view impression with the larger size x facing score in pBest; it qualifies
// at or above the minimum angle and size.
int CMassiveAdObjectVideo::GetBestImpression(CMassiveListNode* pSubscriberNode, MAD_Impression* pBest)
{
    unsigned short luMinSize = mpCurrentAsset ? mpCurrentAsset->GetThresholdSize() : muMinSize;
    float lfMinAngle = mpCurrentAsset ? mpCurrentAsset->GetThresholdAngle() : mfMinAngle;

    XMassiveAdClientSubscriber* lpSubscriber = static_cast<XMassiveAdClientSubscriber*>(pSubscriberNode->GetOwner());
    MAD_Impression* lpImpression = lpSubscriber->GetImpression(1);
    lpSubscriber->SetViewState(KI_IMPRESSION_NOT_SEEN);
    if (lpImpression && lpImpression->mbInView)
    {
        CLog::Log(7, GetBaseObjectName(), "Valid Impression State for MAO: %s %d", mpcAdObjectName, GetCrexID());
        lpSubscriber->SetViewState(KI_IMPRESSION_SEEN);

        if (lpImpression->muSize * lpImpression->mfAngle >= pBest->muSize * pBest->mfAngle)
        {
            std::memcpy(pBest, lpImpression, sizeof(MAD_Impression));
            if (lpImpression->mfAngle >= lfMinAngle && lpImpression->muSize >= luMinSize)
            {
                lpSubscriber->SetViewState(KI_IMPRESSION_QUALIFIED);
                return 1;
            }
        }
    }
    return 0;
}

// Keeps the larger in-view impression in pBest; it qualifies at or above the minimum size.
int CMassiveAdObjectModel::GetBestImpression(CMassiveListNode* pSubscriberNode, MAD_Impression* pBest)
{
    XMassiveAdClientSubscriber* lpSubscriber = static_cast<XMassiveAdClientSubscriber*>(pSubscriberNode->GetOwner());
    MAD_Impression* lpImpression = lpSubscriber->GetImpression(1);
    unsigned int luMinSize = mpCurrentAsset ? mpCurrentAsset->GetThresholdSize() : muMinSize;

    lpSubscriber->SetViewState(KI_IMPRESSION_NOT_SEEN);
    if (lpImpression && lpImpression->mbInView)
    {
        lpSubscriber->SetViewState(KI_IMPRESSION_SEEN);
        if (lpImpression->muSize > pBest->muSize)
        {
            std::memcpy(pBest, lpImpression, sizeof(MAD_Impression));
            if (lpImpression->muSize >= luMinSize)
            {
                lpSubscriber->SetViewState(KI_IMPRESSION_QUALIFIED);
                return 1;
            }
        }
    }
    return 0;
}

void CMassiveAdObject::Suspend()
{
    if (!mbSuspended)
        UpdateImpressions(1);
    CLog::Log(5, GetBaseObjectName(), "MAO Suspend: %s", mpcAdObjectName);
    mbSuspended = 1;
    // The console leaves the logger's scratch in the return register; no caller reads it.
}

// Clears the stale "last sample" stamps of every record of every delivered asset, then
// leaves the suspended state.
void CMassiveAdObject::Resume()
{
    if (mbSuspended)
    {
        mAssetIDList.GoToStart();
        while (mAssetIDList.GetCurr())
        {
            CMassiveAsset* lpAsset = mpZone->AssetFind(*static_cast<unsigned int*>(mAssetIDList.GetCurrData()));
            if (lpAsset)
            {
                lpAsset->mRecordList.GoToStart();
                while (lpAsset->mRecordList.GetCurr())
                {
                    static_cast<CMassiveRecord*>(lpAsset->mRecordList.GetCurrData())->mImpression1.mnField50 = 0;
                    static_cast<CMassiveRecord*>(lpAsset->mRecordList.GetCurrData())->mImpression0.mnField50 = 0;
                    lpAsset->mRecordList.GoToNext();
                }
            }
            mAssetIDList.GoToNext();
        }
    }

    CLog::Log(5, GetBaseObjectName(), "MAO Resume: %s", mpcAdObjectName);
    mbSuspended = 0;
    // The console leaves the logger's scratch in the return register; no caller reads it.
}

// ===========================================================================
// Leaf placements: construction / destruction
// ===========================================================================

} // namespace MassiveAdClient3
