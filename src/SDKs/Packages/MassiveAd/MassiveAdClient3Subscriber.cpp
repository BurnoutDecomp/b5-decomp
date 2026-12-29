#include "SDKs/Packages/MassiveAd/MassiveAdClient3Subscriber.h"

#include <cstddef>  // std::size_t
#include <cstdio>   // _snprintf
#include <cstring>  // strlen, strncpy, memset, memcpy

#include "SDKs/Packages/MassiveAd/MassiveAdClient3.h"           // MassiveMalloc, MassiveLog, file hooks
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ClientCore.h" // CMassiveClientCore, CMassiveZoneManager
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ZoneManager.h"// CMassiveZoneManager::MAOFind / PreSubscriberAdd
#include "SDKs/Packages/MassiveAd/MassiveAdClient3AdObject.h"   // CMassiveAdObject::SubscriberAdd / GetCrexID / mnInvElementID

// ===========================================================================
// MassiveAdClient3::XMassiveAdClientSubscriber definition home.
//
// SHAPE and BODIES are both reconstructed from BURNOUT_X360_ARTIST.XEX (no reference
// source / DecFIGS). Stores/branches are reproduced against the X360 disassembly;
// see MassiveAdClient3Subscriber.h for the per-offset layout map. The class
// installs its own vftable (the three download callbacks) over the object; the
// compiler emits that store, so none is written by hand.
// ===========================================================================

namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// XMassiveAdClientSubscriber::XMassiveAdClientSubscriber @ 0x82BCE968
//
// Store order (all over the fresh object, after the compiler's vftable store):
//   mpAdObject = 0; mnField10 = 0; mnField54 = 0; mpcName = 0; mnLastError = 0.
// Then the guarded attach path, each early-out recording a negative error code:
//   no client core            -> -200
//   null / < 2-char name      -> -500
//   name allocation failure   -> -99  (+ "ALLOCATION Failed..." log)
//   no current zone           -> -191
// On success it copies the name, clears the live impression, finds the ad object
// in the current zone and attaches (SubscriberAdd) or queues (PreSubscriberAdd),
// then logs "*ADDED MAO SUB: <name>". mnLastError stays 0.
// ---------------------------------------------------------------------------
XMassiveAdClientSubscriber::XMassiveAdClientSubscriber(const char* pcName)
    : mpcName(0)        // a1[1]  = 0  (+0x04)
    , mpAdObject(0)     // a1[2]  = 0  (+0x08)
    , mnLastError(0)    // a1[3]  = 0  (+0x0C)
    , mnField10(0)      // a1[4]  = 0  (+0x10)
    , mnField54(0)      // a1[21] = 0  (+0x54)
{
    if (!CMassiveClientCore::Instance())
    {
        mnLastError = -200;
        return;
    }

    if (!pcName || std::strlen(pcName) < 2)
    {
        mnLastError = -500;
        return;
    }

    std::size_t luNameSize = std::strlen(pcName) + 1;
    mpcName = static_cast<char*>(MassiveMalloc(luNameSize));  // stored before the null-check
    if (mpcName)
    {
        std::strncpy(mpcName, pcName, luNameSize);
    }
    else
    {
        mnLastError = -99;
        // The name goes along although the text has no place for it: r6 is set for both reports at 0x82BCEA8C.
        CLog::Log(2, "CMassiveAdObjectSubscriber", "ALLOCATION Failed for Subscriber name.", pcName);
        return;
    }

    std::memset(&m_CurrentImpression, 0, sizeof(m_CurrentImpression));

    CMassiveZoneManager* lpCurrentZone = CMassiveClientCore::Instance()->GetCurrentZone();
    if (!lpCurrentZone)
    {
        mnLastError = -191;
        return;
    }

    CMassiveAdObject* lpAdObject = lpCurrentZone->MAOFind(pcName);
    if (lpAdObject)
        lpAdObject->SubscriberAdd(this);
    else
        CMassiveClientCore::Instance()->GetCurrentZone()->PreSubscriberAdd(this);

    CLog::Log(5, "CMassiveAdObjectSubscriber", "*ADDED MAO SUB: %s", pcName);
}

// ---------------------------------------------------------------------------
// XMassiveAdClientSubscriber::~XMassiveAdClientSubscriber
//
// Detach from the attached ad object, or -- when none is attached and a zone is
// current -- from that zone's pre-subscriber queue, then free the name copy.
// ---------------------------------------------------------------------------
XMassiveAdClientSubscriber::~XMassiveAdClientSubscriber()
{
    CLog::Log(5, "CMassiveAdObjectSubscriber", "*REMOVED MAO SUB: %s", mpcName);

    if (mpAdObject)
    {
        CLog::Log(5, "CMassiveAdObjectSubscriber", "Removing From MAO");
        mpAdObject->SubscriberRemove(this);
    }
    else if (CMassiveClientCore::Instance() && CMassiveClientCore::Instance()->GetCurrentZone())
    {
        CLog::Log(5, "CMassiveAdObjectSubscriber", "Removing From ZoneManager (presub)");
        CMassiveClientCore::Instance()->GetCurrentZone()->PreSubscriberRemove(this);
    }

    if (mpcName)
    {
        MassiveFree(mpcName);
        mpcName = 0;
    }
}

// MediaDownload / Tick / SetImpression / GetImpression / GetInvElementID: in
// MassiveAdClient3Subscriber_wS34_00.cpp.

// ---------------------------------------------------------------------------
// XMassiveAdClientSubscriber::GetCrexID @ 0x82BCEC58
//
// asm: r3 = this->mpAdObject (+0x08); if (r3) tail-call CMassiveAdObject::GetCrexID();
//      else return 0;
// ---------------------------------------------------------------------------
unsigned int XMassiveAdClientSubscriber::GetCrexID()
{
    if (mpAdObject)
        return mpAdObject->GetCrexID();
    return 0;
}

// ARTIST .data 0x82F91A7C -> 0x82183C58; the SDK library's DEFAULT_SAVE_PATH, in an unnamed namespace there.
static const char* gpcDefaultSavePath = "game:\\";

// ---------------------------------------------------------------------------
// XMassiveAdClientSubscriber::MediaDownloadComplete @ 0x82BCEC70
//
// A null data buffer is a no-op returning 1. Otherwise the media-type code
// selects the asset's file extension, the cache path "game:\<advertId>_<name><ext>"
// is formatted (capped at 256 bytes) through _snprintf, and -- when the
// file opens -- the nSize-byte buffer is written, flushed, and the file closed.
// Always returns 1.
//
// The nMediaType -> extension map is the exact X360 switch (unsigned compares):
//   0 -> (none)   1 -> .jpg   2 -> .gif   3 -> .png   4 -> .bmp   5 -> .tga
//   6,7 -> .dds   0x15..0x17 -> .bmp   0x801 -> .wav  0x1002 -> .3ds
//   everything else (incl. 0x08..0x14, 0x18+) -> .bin
// ---------------------------------------------------------------------------
int XMassiveAdClientSubscriber::MediaDownloadComplete(const void* pData, int nSize,
                                                      unsigned int nMediaType, int nAdvertId)
{
    if (!pData)
        return 1;

    const char* lpcExtension = 0;
    switch (nMediaType)
    {
    case 0:
        break;
    case 1:
        lpcExtension = ".jpg";
        break;
    case 3:
        lpcExtension = ".png";
        break;
    case 4:
    case 0x15:
    case 0x16:
    case 0x17:
        lpcExtension = ".bmp";
        break;
    case 6:
        lpcExtension = ".dds";
        break;
    case 7:
        lpcExtension = ".dds";
        break;
    case 5:
        lpcExtension = ".tga";
        break;
    case 2:
        lpcExtension = ".gif";
        break;
    case 0x1002:
        lpcExtension = ".3ds";
        break;
    case 0x801:
        lpcExtension = ".wav";
        break;
    default:
        lpcExtension = ".bin";
        break;
    }

    char lacPath[256];   // SDK library: char szFileName[256]
    _snprintf(lacPath, sizeof(lacPath), "%s%d_%s%s", gpcDefaultSavePath, nAdvertId, mpcName, lpcExtension);

    void* lpFile = MassiveFileOpen(lacPath, "wb");
    if (lpFile)
    {
        MassiveFileWrite(pData, 1, nSize, lpFile);
        MassiveFileFlush(lpFile);
        MassiveFileClose(lpFile);
    }

    return 1;
}

} // namespace MassiveAdClient3

// FOLDED FROM MassiveAdClient3Subscriber_wS34_00.cpp
// MassiveAdClient3::XMassiveAdClientSubscriber -- the closure-free members (base callbacks, impression
// record, inventory-element id); the constructor/destructor/GetCrexID/MediaDownloadComplete stay in the parent.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3Subscriber.h"

#include <cstring>  // memset, memcpy

namespace MassiveAdClient3
{

// Base download callbacks: MediaDownload accepts (returns 1), Tick does nothing.
int XMassiveAdClientSubscriber::MediaDownload(int /*nAdvertId*/)
{
    return 1;
}

void XMassiveAdClientSubscriber::Tick()
{
}

void XMassiveAdClientSubscriber::SetImpression(MAD_Impression* pImpression)
{
    if (pImpression)
    {
        std::memset(&m_CurrentImpression, 0, sizeof(m_CurrentImpression));
        std::memcpy(&m_CurrentImpression, pImpression, sizeof(m_CurrentImpression));
    }
}

// Snapshot the live record and, when bClear is set, clear it; returns the snapshot.
MAD_Impression* XMassiveAdClientSubscriber::GetImpression(int bClear)
{
    std::memcpy(&m_CopyImpression, &m_CurrentImpression, sizeof(m_CopyImpression));
    if (bClear)
        std::memset(&m_CurrentImpression, 0, sizeof(m_CurrentImpression));
    return &m_CopyImpression;
}

// The delivered ad's inventory-element id, or 0 when no ad object is attached.
unsigned int XMassiveAdClientSubscriber::GetInvElementID()
{
    if (mpAdObject)
        return mpAdObject->mnInvElementID;
    return 0;
}

} // namespace MassiveAdClient3
