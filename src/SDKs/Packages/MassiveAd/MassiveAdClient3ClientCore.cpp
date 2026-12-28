// MassiveAdClient3::CMassiveClientCore -- the MassiveAd client root (vendor middleware), plus the
// SDK's heap-hook pointers and its compiled-out log sink.

#include "SDKs/Packages/MassiveAd/MassiveAdClient3ClientCore.h"

#include <new>      // placement new over the heap-hook allocation
#include <cstdarg>  // va_list
#include "types.hpp"  // std::uintptr_t
#include <cstdio>   // vsnprintf, vsprintf_s
#include <cstdlib>  // std::malloc, std::free
#include <cstring>  // std::memset, std::strlen, std::strncpy

#include "SDKs/Packages/MassiveAd/MassiveAdClient3.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Objects.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Request.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestManager.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3NetworkManager.h"        // spNetworkManager
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ZoneManager.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestCloseSession.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestLocateService.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestOpenSession.h"

// Free vendor helpers (no namespace): case-insensitive compare (0 = equal) and the
// LocateService port table install (consumes and frees the list).
extern unsigned int CompareStrings(const char* pcA, const char* pcB);
extern void MassiveSetServerPorts(MassiveAdClient3::CMassiveList* pPortPairs);

// The well-known locate server the address table is seeded with. A file-static
// `const char*` (not a const pointer): ARTIST's Initialize loads the pointer from .data
// (0x82F91A70, holding 0x82183C20 = "locate.madserver.net"; `lwz r4,0x1a70(r11)` at 0x82BCD7AC).
// Name and type: the XDK's xmassiveadclient.lib CodeView (massiveclientcore.obj, local
// `szLocateServer`, type `const char *`).
static const char* szLocateServer = "locate.madserver.net";

// The log file name the constructor hands to CLog::Initialize with the init block: ARTIST loads the
// pointer from .data (0x82F91A60, holding 0x82183C74 = "game:\\AdClientLog.txt"; `lwz r4,0x1a60(r11)` at
// 0x82BCD524). The library's CodeView names it DEFAULT_LOG_NAME (a file-local `const char*`, the first of
// four: DEFAULT_CSV_NAME, DEFAULT_SAVE_PATH and DEFAULT_MEMORY_LOG_NAME follow it in .data and are not
// referenced by this unit's code).
static const char* DEFAULT_LOG_NAME = "game:\\AdClientLog.txt";

namespace MassiveAdClient3
{

namespace
{
    void* CrtMassiveMalloc(unsigned int nSize) { return std::malloc(nSize); }
    void  CrtMassiveFree(void* pBlock)          { std::free(pBlock); }
}

void* (*MassiveMalloc)(unsigned int nSize) = &CrtMassiveMalloc;
void  (*MassiveFree)(void* pBlock)         = &CrtMassiveFree;


CMassiveClientCore* CMassiveClientCore::spInstance       = 0;
CMassiveThread*     CMassiveClientCore::spShutdownThread = 0;

CMassiveClientCore* CMassiveClientCore::Instance()
{
    return spInstance;
}


// ---------------------------------------------------------------------------
// Construction / teardown
// ---------------------------------------------------------------------------

CMassiveClientCore::CMassiveClientCore(const SMassiveClientInit* pInit)
    : CRequestBuilder("CMassiveClientCore")
    , mBenchmark()
    , mCriticalSection("CMassiveClientCore")
    , mTime()
    , mInternalFlags()
    , mFlags()
    , mnImpressionFlushInterval(0)
    , mnTimeLastFlush(0)
    , mnTimeTickLast(0)
    , mnTimeTickStart(0)
    , mpcSkuName(0)
    , mpcSkuVersion(0)
    , mnField100(0)
    , mZoneNameList()
    , mZoneManagerList()
    , mpCurrentZone(0)
{
    spInstance = this;
    mInternalFlags.ResetFlags();
    mFlags.ResetFlags();

    // The console hands it the init block and "game:\\AdClientLog.txt"; it reads neither.
    CLog::Initialize(pInit, DEFAULT_LOG_NAME);

    if (!IsInitStructValid(pInit))
    {
        SetValid(0);
        return;
    }

    mFlags.SetFlag(pInit->mnFlags);
    mpcSkuName = pInit->mpcSkuName;
    mpcSkuVersion = pInit->mpcSkuVersion;
    mnImpressionFlushInterval = pInit->mnImpressionFlushInterval;
    if (pInit->mnImpressionFlushInterval == 0)
        CLog::Log(4, GetBaseObjectName(), "Automatic Impression Flush Disabled");

    CRequestObject::SetThirdPartyID(pInit->mpcThirdPartyID);
    CRequestObject::SetThirdPartyService(pInit->mpcThirdPartyService);
    CRequestObject::SetPublicKey(pInit->mpPublicKey);

    mTime.mnStartTime = 0;
    mTime.mnPauseBase = mTime.GetTimeLocal();
    SetValid(5);
}

CMassiveClientCore::~CMassiveClientCore()
{
    mpCurrentZone = 0;

    mZoneManagerList.GoToStart();
    while (mZoneManagerList.GetCurr())
        ZoneManagerRemove(static_cast<CMassiveZoneManager*>(mZoneManagerList.GetCurrData()));

    mZoneNameList.GoToStart();
    while (mZoneNameList.GetCurr())
        ZoneNameRemove(static_cast<char*>(mZoneNameList.GetCurrData()));
}

// Builds the core, then the system / request / network singletons; the network manager is
// seeded with a one-entry address list holding the locate server.
CMassiveClientCore* CMassiveClientCore::Initialize(const SMassiveClientInit* pInit)
{
    if (spInstance)
    {
        spInstance->SetLastError(-199, "");
        return spInstance;
    }

    CMassiveSystem::Initialize();
    void* lpMemory = CMassiveListNode::operator new(sizeof(CMassiveClientCore));
    spInstance = lpMemory ? ::new (lpMemory) CMassiveClientCore(pInit) : 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::Initialize"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::Initialize");
        return spInstance;
    }

    if (!spInstance)
    {
        CLog::Log(2, "CMassiveClientCore", "ALLOCATION Failed for CMassiveClientCore");
    }
    else if (spInstance->GetValid() == 0)
    {
        CLog::Log(2, spInstance->GetBaseObjectName(), "CMassiveClientCore Failed Initialization");
    }
    else
    {
        void* lpPairMemory = CMassiveListNode::operator new(sizeof(CAddressIndexPair));
        CAddressIndexPair* lpLocatePair =
            lpPairMemory ? ::new (lpPairMemory) CAddressIndexPair(szLocateServer, 1) : 0;
        if (!lpLocatePair)
        {
            CLog::Log(2, spInstance->GetBaseObjectName(), "ALLOCATION Failed for CAddressIndexPair");
            spInstance->SetValid(0);
        }
        else
        {
            void* lpListMemory = CMassiveListNode::operator new(sizeof(CMassiveList));
            CMassiveList* lpAddressList = lpListMemory ? ::new (lpListMemory) CMassiveList() : 0;
            if (!lpAddressList)
            {
                CLog::Log(2, spInstance->GetBaseObjectName(), "ALLOCATION Failed for CAddressIndexPair List");
                spInstance->SetValid(0);
            }
            else
            {
                void* lpNodeMemory = CMassiveListNode::operator new(sizeof(CMassiveListNode));
                lpAddressList->Append(lpNodeMemory ? ::new (lpNodeMemory) CMassiveListNode(lpLocatePair) : 0);

                if (!CRequestManager::Initialize())
                {
                    CLog::Log(2, spInstance->GetBaseObjectName(), "ALLOCATION Failed CRequestManager");
                    spInstance->SetValid(0);
                }
                else if (!CNetworkManager::Initialize(&spInstance->mFlags, lpAddressList))
                {
                    CLog::Log(2, spInstance->GetBaseObjectName(), "ALLOCATION Failed for CNetworkManager");
                    spInstance->SetValid(0);
                }
            }
        }
    }

    spInstance->mCriticalSection.Exit("CMassiveClientCore::Initialize");
    return spInstance;
}

} // namespace MassiveAdClient3

// Ticks the shutting-down client until its session closes, it leaves the shutdown state, the
// server orders an abort (internal option 0x800) or the timeout passes (nTimeoutMs when set,
// 10 s at most), then completes the shutdown.
unsigned long ShutdownTick(void* pTimeoutMs)
{
    using namespace MassiveAdClient3;

    const unsigned int lnTimeoutMs = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(pTimeoutMs));
    CMassiveClientCore* lpCore = CMassiveClientCore::spInstance;
    if (!lpCore)
        return 0;

    lpCore->mCriticalSection.Enter("CMassiveClientCore::Initialize");
    const unsigned int lnStartTime = static_cast<unsigned int>(lpCore->mTime.GetTime());
    while (CRequestObject::GetMassiveSessionID())
    {
        if (!CMassiveClientCore::Tick(0))
        {
            CLog::Log(2, lpCore->GetBaseObjectName(), "Shutdown Tick failed. Aborting.");
            break;
        }
        if (lpCore->GetValid() != 4 || lpCore->IsFlagSetInternal(0x800))
        {
            CLog::Log(4, lpCore->GetBaseObjectName(), "Shutdown Tick Aborted");
            break;
        }

        Sleep(10);

        const unsigned int lnElapsed = static_cast<unsigned int>(lpCore->mTime.GetTime()) - lnStartTime;
        if ((lnTimeoutMs && lnElapsed > lnTimeoutMs) || lnElapsed > 10000)
        {
            lpCore->SetLastError(-186, "Shutdown Time out at: %d ms", lnElapsed);
            break;
        }
    }
    lpCore->mCriticalSection.Exit("CMassiveClientCore::Initialize");
    return lpCore->ShutdownComplete();
}

namespace MassiveAdClient3
{

// Starts the shutdown: unless the server ordered an immediate stop (internal option bit 0) it
// flushes and closes the session first, then either runs the shutdown tick loop here (bWait)
// or hands it to a CMassiveThread.
int CMassiveClientCore::Shutdown(int bWait, unsigned int nTimeoutMs)
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::Shutdown"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::Shutdown");
        return 0;
    }

    if (spInstance->GetValid() == 4)
    {
        spInstance->SetLastError(-200, "Shutdown allready in progress");
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Shutdown");
        return 0;
    }

    CNetworkManager::KillAndWaitForDNS(30);
    const int lbServerShutdown = spInstance->mInternalFlags.mnFlags & 1;
    CLog::Log(4, spInstance->GetBaseObjectName(), "Shutdown AdClient Library Begin.  Wait: %d Timeout: %d",
               bWait, nTimeoutMs);
    spInstance->SetValid(4);

    if (!lbServerShutdown)
    {
        FlushImpressions();
        spInstance->mnLastError = spInstance->RequestSessionClose();
        if (spInstance->mnLastError)
            spInstance->SetLastError(spInstance->mnLastError, "");
    }

    if (CRequestManager::Instance())
        CRequestManager::Instance()->PrepareForShutdown();
    if (spNetworkManager)
        spNetworkManager->PrepareForShutdown();

    if (lbServerShutdown)
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Shutdown");
        return spInstance->ShutdownComplete();
    }

    void* lpTimeoutParam = reinterpret_cast<void*>(static_cast<uintptr_t>(nTimeoutMs));
    if (bWait)
    {
        ShutdownTick(lpTimeoutParam);
    }
    else
    {
        void* lpMemory = CMassiveListNode::operator new(sizeof(CMassiveThread));
        spShutdownThread = lpMemory ? ::new (lpMemory) CMassiveThread() : 0;
        if (!spShutdownThread)
        {
            CMassiveClientCore* lpCore = spInstance;
            CLog::Log(2, lpCore->GetBaseObjectName(), "ALLOCATION Failed for CMassiveThread Shutdown");
            lpCore->SetLastError(-99, "");
            spInstance->mCriticalSection.Exit("CMassiveClientCore::Shutdown");
            return 0;
        }
        spShutdownThread->Create(&ShutdownTick, lpTimeoutParam);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Shutdown");
    }
    return 1;
}

int CMassiveClientCore::ShutdownComplete()
{
    if (!spInstance)
        return 0;

    CNetworkManager::Shutdown();
    CRequestManager::Shutdown();
    const int lnResult = CMassiveSystem::Shutdown();

    if (spShutdownThread)
    {
        delete spShutdownThread;
        spShutdownThread = 0;
    }
    if (spInstance)
    {
        delete spInstance;
        spInstance = 0;
    }
    return lnResult;
}

void CMassiveClientCore::Log(int /*nLevel*/, const char* /*pcName*/, const char* pcFormat, ...)
{
    if (spInstance && spInstance->mCriticalSection.TryEnter("CMassiveClientCore::Log"))
    {
        char lacLine[512];
        va_list lArgs;
        va_start(lArgs, pcFormat);
        vsnprintf(lacLine, sizeof(lacLine), pcFormat, lArgs);
        va_end(lArgs);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Log");
    }
}

int CMassiveClientCore::SuspendAll()
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::SuspendAll"))
        return 0;

    if (spInstance->GetValid() != 2)
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::SuspendAll");
        return 0;
    }

    if (spInstance->mpCurrentZone)
    {
        if (!spInstance->mpCurrentZone->Suspend())
        {
            spInstance->mCriticalSection.Exit("CMassiveClientCore::SuspendAll");
            return 0;
        }
    }

    if (CRequestManager::Instance()->SuspendAll())
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::SuspendAll");
        return 0;
    }

    spInstance->SetValid(3);
    spInstance->mCriticalSection.Exit("CMassiveClientCore::SuspendAll");
    return 1;
}

int CMassiveClientCore::ResumeAll()
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::ResumeAll"))
        return 0;

    if (spInstance->GetValid() != 3)
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::ResumeAll");
        return 0;
    }

    if (spInstance->mpCurrentZone && !spInstance->mpCurrentZone->Resume())
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::ResumeAll");
        return 0;
    }

    if (CRequestManager::Instance()->ResumeAll())
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::ResumeAll");
        return 0;
    }

    spInstance->SetValid(2);
    spInstance->mCriticalSection.Exit("CMassiveClientCore::ResumeAll");
    return 1;
}

int CMassiveClientCore::IsInitStructValid(const SMassiveClientInit* pInit)
{
    int lnError;
    if (!pInit)
    {
        lnError = SetLastError(-198, "InitStruct: NULL\n");
    }
    else if (!pInit->mpcSkuName || !IsValidString(pInit->mpcSkuName) ||
             std::strlen(pInit->mpcSkuName) > 0x100)
    {
        lnError = SetLastError(-197, "InitStruct: Invalid SKU\n");
    }
    else if (!pInit->mpcSkuVersion || !IsValidString(pInit->mpcSkuVersion) ||
             std::strlen(pInit->mpcSkuVersion) > 0x100)
    {
        lnError = SetLastError(-196, "InitStruct: Invalid SKU Version\n");
    }
    else
    {
        return 1;
    }
    return lnError == 0;
}

unsigned long CMassiveClientCore::HandleState()
{
    unsigned long lnResult = 0;
    char lacMessage[64];
    std::memset(lacMessage, 0, sizeof(lacMessage));

    switch (GetValid())
    {
        case 6:
            Shutdown(0, 0);
            return -200;

        case 5:
        case 8:
            lnResult = RequestLocateService();
            SetValid(7);
            if (lnResult)
                _snprintf(lacMessage, sizeof(lacMessage), "Failed to Locate Service: %d", lnResult);
            break;

        case 10:
            lnResult = RequestSessionOpen();
            SetValid(9);
            if (lnResult)
                _snprintf(lacMessage, sizeof(lacMessage), "Open Session Failed: %d", lnResult);
            break;

        case 14:
            SetValid(2);
            break;
    }

    if (lnResult)
    {
        SetLastError(lnResult, "");
        CLog::Log(2, GetBaseObjectName(), lacMessage);
        SetValid(0);
    }
    return lnResult;
}

// ---------------------------------------------------------------------------
// Per-frame tick and the session state machine
// ---------------------------------------------------------------------------

int CMassiveClientCore::Tick(int bForce)
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::Tick"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::Tick");
        return 0;
    }

    spInstance->ClearLastError();
    if (spInstance->GetValid() == 0)
    {
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Tick");
        return 0;
    }

    if (spInstance->HandleState())
    {
        // HandleState may have shut the client down underneath us.
        if (spInstance)
            spInstance->mCriticalSection.Exit("CMassiveClientCore::Tick");
        return 0;
    }

    spInstance->mnTimeTickStart = spInstance->mTime.GetTime();
    unsigned long long luElapsed = spInstance->mnTimeTickStart - spInstance->mnTimeTickLast;

    spInstance->mInternalFlags.ClearFlag(0x400);
    if (luElapsed > 1000)
    {
        spInstance->mInternalFlags.SetFlag(0x400);
        CLog::Log(3, spInstance->GetBaseObjectName(), "MAX Time between Ticks");
    }

    if (!bForce && luElapsed <= 1)
    {
        CLog::Log(3, spInstance->GetBaseObjectName(), "Minimum Time between Ticks not reached: %d", luElapsed);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::Tick");
        return 0;
    }

    int lbNetworkTicked = 1;
    spNetworkManager->Tick();
    if (spNetworkManager->mnLastError)
    {
        spInstance->SetLastError(spNetworkManager->mnLastError, "");
        lbNetworkTicked = 0;
    }

    int lbZoneTicked = 1;
    if (spInstance->mpCurrentZone)
    {
        if (spInstance->mpCurrentZone->mbIsValid == 0)
        {
            spInstance->SetLastError(spInstance->mpCurrentZone->mnLastError, "");
            spInstance->mpCurrentZone = 0;
            lbZoneTicked = 0;
            if (!CRequestObject::GetMassiveSessionID())
                spInstance->SetValid(0);
            else
                spInstance->SetValid(13);
        }
        else
        {
            lbZoneTicked = spInstance->mpCurrentZone->Tick();
        }
    }

    if (spInstance->mnImpressionFlushInterval > 0 &&
        spInstance->mTime.GetTime() - spInstance->mnTimeLastFlush > spInstance->mnImpressionFlushInterval &&
        spInstance->GetValid() != 4)
    {
        if (!FlushImpressions())
            CLog::Log(7, spInstance->GetBaseObjectName(), "Flush Impressions Failed");
        spInstance->mnTimeLastFlush = spInstance->mTime.GetTime();
    }

    spInstance->mnTimeTickLast = spInstance->mnTimeTickStart;
    spInstance->mnTimeTickStart = 0;
    spInstance->mCriticalSection.Exit("CMassiveClientCore::Tick");

    return lbNetworkTicked && lbZoneTicked;
}

// ---------------------------------------------------------------------------
// Zones
// ---------------------------------------------------------------------------

int CMassiveClientCore::EnterZone(const char* pcZoneName)
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::EnterZone"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::EnterZone");
        return 0;
    }

    if (!spInstance->IsValidString(pcZoneName))
    {
        spInstance->SetLastError(-300, "");
        spInstance->SetValid(0);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::EnterZone");
        return 0;
    }

    if (spInstance->mZoneNameList.GetSize() > 0 && !spInstance->ZoneNameFind(pcZoneName))
    {
        spInstance->SetLastError(-300, "Cannot Find Zone in List: %s", pcZoneName);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::EnterZone");
        return 0;
    }

    CMassiveZoneManager* lpZone = spInstance->ZoneManagerFind(pcZoneName);
    if (lpZone && lpZone->mbIsValid != 16)
    {
        spInstance->mpCurrentZone = lpZone;
        lpZone->Resume();
        spInstance->mCriticalSection.Exit("CMassiveClientCore::EnterZone");
        return 1;
    }

    spInstance->ZoneManagerAdd(pcZoneName);
    if (spInstance->GetValid() == 5)
        spInstance->SetValid(8);

    if (!CRequestObject::GetMassiveSessionID())
    {
        if (spInstance->GetValid() == 13)
            spInstance->SetValid(10);
    }
    spInstance->mCriticalSection.Exit("CMassiveClientCore::EnterZone");
    return 1;
}

int CMassiveClientCore::ExitZone(const char* pcZoneName)
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::ExitZone"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::ExitZone");
        return 0;
    }

    if (!spInstance->IsValidString(pcZoneName))
    {
        spInstance->SetLastError(-300, "");
        spInstance->mCriticalSection.Exit("CMassiveClientCore::ExitZone");
        return 0;
    }

    FlushImpressions();

    CMassiveZoneManager* lpZone = spInstance->ZoneManagerFind(pcZoneName);
    if (lpZone)
    {
        if (lpZone->mbIsValid == 0)
        {
            CLog::Log(2, spInstance->GetBaseObjectName(), "Exit Zone Failed, Zone is in an Error State");
            spInstance->SetLastError(-297, "");
            spInstance->mCriticalSection.Exit("CMassiveClientCore::ExitZone");
            return 0;
        }

        lpZone->mbIsValid = 17;
        int lbExited = lpZone->Tick();
        spInstance->mBenchmark.Reset();
        spInstance->mCriticalSection.Exit("CMassiveClientCore::ExitZone");
        return lbExited;
    }

    spInstance->SetLastError(-297, "");
    spInstance->mCriticalSection.Exit("CMassiveClientCore::ExitZone");
    return 0;
}

CMassiveZoneManager* CMassiveClientCore::ZoneManagerFind(const char* pcZoneName)
{
    if (!IsValidString(pcZoneName))
    {
        SetLastError(-300, "");
        return 0;
    }

    std::strlen(pcZoneName);  // result unused
    mZoneManagerList.GoToStart();
    while (mZoneManagerList.GetCurr())
    {
        CMassiveZoneManager* lpZone = static_cast<CMassiveZoneManager*>(mZoneManagerList.GetCurrData());
        if (CompareStrings(pcZoneName, lpZone->mpcZoneName) == 0)
            return static_cast<CMassiveZoneManager*>(mZoneManagerList.GetCurrData());
        mZoneManagerList.GoToNext();
    }
    return 0;
}

int CMassiveClientCore::ZoneManagerAdd(const char* pcZoneName)
{
    if (!IsValidString(pcZoneName))
    {
        SetLastError(-300, "");
        return -300;
    }

    void* lpMemory = CMassiveListNode::operator new(sizeof(CMassiveZoneManager));
    CMassiveZoneManager* lpZone = lpMemory ? ::new (lpMemory) CMassiveZoneManager(pcZoneName) : 0;
    if (!lpZone)
    {
        CLog::Log(2, spInstance->GetBaseObjectName(), "ALLOCATION Failed for CMassiveZoneManager.  Zone: %s", pcZoneName);
        spInstance->SetValid(0);
        return -99;
    }

    void* lpNodeMemory = CMassiveListNode::operator new(sizeof(CMassiveListNode));
    mZoneManagerList.Append(lpNodeMemory ? ::new (lpNodeMemory) CMassiveListNode(lpZone) : 0);
    mpCurrentZone = lpZone;
    return 0;
}

int CMassiveClientCore::ZoneManagerRemove(CMassiveZoneManager* pZoneManager)
{
    if (pZoneManager)
    {
        if (pZoneManager == mpCurrentZone)
            mpCurrentZone = 0;

        mZoneManagerList.GoToStart();
        while (mZoneManagerList.GetCurr())
        {
            if (mZoneManagerList.GetCurrData() == pZoneManager)
            {
                mZoneManagerList.Remove(mZoneManagerList.Find(mZoneManagerList.GetCurrData()), 1);
                delete pZoneManager;
                return 0;
            }
            mZoneManagerList.GoToNext();
        }
    }
    return SetLastError(-300, "");
}

// ---------------------------------------------------------------------------
// Accessors
// ---------------------------------------------------------------------------

int CMassiveClientCore::IsFlagSet(unsigned short nFlag)
{
    return (mFlags.mnFlags & nFlag) != 0;
}

int CMassiveClientCore::IsFlagSetInternal(unsigned short nFlag)
{
    return (mInternalFlags.mnFlags & nFlag) != 0;
}

long long CMassiveClientCore::GetTime()
{
    return mTime.GetTime();
}

long long CMassiveClientCore::GetTimeTickLast()
{
    return mnTimeTickLast;
}

long long CMassiveClientCore::GetTimeTickStart()
{
    return mnTimeTickStart;
}

CMassiveZoneManager* CMassiveClientCore::GetCurrentZone()
{
    return mpCurrentZone;
}

void CMassiveClientCore::AddBenchmarkData(unsigned int uDataLength, unsigned int uBenchmarkTime)
{
    mBenchmark.AddData(uDataLength, uBenchmarkTime);
}

char* CMassiveClientCore::ZoneNameFind(const char* pcZoneName)
{
    if (!pcZoneName)
        return 0;

    std::strlen(pcZoneName);  // result unused
    mZoneNameList.GoToStart();
    while (mZoneNameList.GetCurr())
    {
        if (CompareStrings(pcZoneName, static_cast<char*>(mZoneNameList.GetCurrData())) == 0)
            return static_cast<char*>(mZoneNameList.GetCurrData());
        mZoneNameList.GoToNext();
    }
    return 0;
}

int CMassiveClientCore::ZoneNameAdd(const char* pcZoneName)
{
    if (ZoneNameFind(pcZoneName))
        return 0;

    const unsigned int luSize = static_cast<unsigned int>(std::strlen(pcZoneName)) + 1;
    char* lpcName = static_cast<char*>(MassiveMalloc(luSize));
    if (!lpcName)
    {
        CLog::Log(2, 0, "ALLOCATION Failed for pName");
        SetLastError(-99, "");
        SetValid(0);
        return 0;
    }
    std::strncpy(lpcName, pcZoneName, luSize);

    void* lpNodeMemory = CMassiveListNode::operator new(sizeof(CMassiveListNode));
    mZoneNameList.Append(lpNodeMemory ? ::new (lpNodeMemory) CMassiveListNode(lpcName) : 0);
    return 1;
}

int CMassiveClientCore::ZoneNameRemove(const char* pcZoneName)
{
    std::strlen(pcZoneName);  // result unused
    mZoneNameList.GoToStart();
    while (mZoneNameList.GetCurr())
    {
        if (CompareStrings(pcZoneName, static_cast<char*>(mZoneNameList.GetCurrData())) == 0)
        {
            MassiveFree(mZoneNameList.GetCurrData());
            mZoneNameList.Remove(mZoneNameList.mpCurrent, 1);
            return 1;
        }
        mZoneNameList.GoToNext();
    }
    return 0;
}

int CMassiveClientCore::FlushImpressions()
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::FlushImpressions"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::FlushImpressions");
        return 0;
    }

    if (spInstance->mInternalFlags.IsFlag(4))
    {
        CLog::Log(4, spInstance->GetBaseObjectName(), "Server Configuration: Impressions Disabled");
        spInstance->mCriticalSection.Exit("CMassiveClientCore::FlushImpressions");
        return 0;
    }

    if (spInstance->GetValid() != 2 && spInstance->GetValid() != 4)
    {
        CLog::Log(3, spInstance->GetBaseObjectName(), "Failed Impression Flush: Invalid Client State: %d",
                  spInstance->GetValid());
        spInstance->mCriticalSection.Exit("CMassiveClientCore::FlushImpressions");
        return 0;
    }

    if (!spInstance->mpCurrentZone)
    {
        CLog::Log(2, spInstance->GetBaseObjectName(), "Failed Impression Flush: Invalid Zone");
        spInstance->mCriticalSection.Exit("CMassiveClientCore::FlushImpressions");
        return 0;
    }

    if (spInstance->mpCurrentZone->mbIsValid != 2)
    {
        CLog::Log(2, spInstance->GetBaseObjectName(), "Failed Impression Flush: Invalid Zone State: %d",
                  spInstance->mpCurrentZone->mbIsValid);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::FlushImpressions");
        return 0;
    }

    CLog::Log(4, spInstance->GetBaseObjectName(), "Flushing Impressions");
    spInstance->mpCurrentZone->ReportImpressions();
    spInstance->mCriticalSection.Exit("CMassiveClientCore::FlushImpressions");
    return 1;
}

// ---------------------------------------------------------------------------
// Multiplayer sessions
// ---------------------------------------------------------------------------

char* CMassiveClientCore::MPSessionCreate()
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::MPSessionCreate"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::MPSessionCreate");
        return 0;
    }

    if (!CMassiveSystem::Instance()->mpcGuid)
        CMassiveSystem::Instance()->CreateMassiveGuid();

    if (CRequestObject::GetMassiveSessionID())
    {
        int lnCloseResult = spInstance->RequestSessionClose();
        if (lnCloseResult)
        {
            spInstance->SetLastError(lnCloseResult, "");
            spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionCreate");
            return 0;
        }
        spInstance->SetValid(11);
    }
    else
    {
        switch (GetState())
        {
        case 5:
            spInstance->SetValid(8);
            break;
        case 7:
        case 8:
            break;
        default:
            spInstance->SetValid(10);
            break;
        }
    }

    spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionCreate");
    if (CMassiveSystem::Instance())
        return CMassiveSystem::Instance()->mpcGuid;
    return 0;
}

int CMassiveClientCore::MPSessionJoin(const char* pcGuid)
{
    if (!spInstance)
        return 0;

    if (!spInstance->mCriticalSection.TryEnter("CMassiveClientCore::MPSessionJoin"))
    {
        CLog::Log(5, "CMassiveClientCore", "Can not obtain lock to CMassiveClientCore::MPSessionJoin");
        return 0;
    }

    if (!spInstance->IsValidString(pcGuid))
    {
        spInstance->SetLastError(-194, "");
        spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionJoin");
        return 0;
    }

    CMassiveSystem::Instance()->SetGuid(pcGuid);

    if (CRequestObject::GetMassiveSessionID())
    {
        int lnCloseResult = spInstance->RequestSessionClose();
        if (lnCloseResult)
        {
            spInstance->SetLastError(lnCloseResult, "");
            spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionJoin");
            return 0;
        }
        spInstance->SetValid(12);
        spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionJoin");
        return 1;
    }

    switch (GetState())
    {
    case 5:
        spInstance->SetValid(8);
        break;
    case 7:
    case 8:
        break;
    default:
        spInstance->SetValid(10);
        break;
    }
    spInstance->mCriticalSection.Exit("CMassiveClientCore::MPSessionJoin");
    return 1;
}

int CMassiveClientCore::RequestSessionOpen()
{
    if (CRequestObject::GetMassiveSessionID())
    {
        const int lnCloseResult = RequestSessionClose();
        if (lnCloseResult)
            return SetLastError(lnCloseResult, "");
    }

    int lnSessionType = 1;
    if (CMassiveSystem::Instance()->mpcGuid)
    {
        CLog::Log(4, spInstance->mpcName, "MP Create Session: %s", CMassiveSystem::Instance()->mpcGuid);
        lnSessionType = 2;
    }

    void* lpMemory = CMassiveListNode::operator new(sizeof(CRequestOpenSession));
    CRequestOpenSession* lpRequest = lpMemory ? ::new (lpMemory) CRequestOpenSession() : 0;
    if (!lpRequest)
    {
        CMassiveClientCore* lpCore = spInstance;
        CLog::Log(2, lpCore->GetBaseObjectName(), "ALLOCATION Failed for CRequestOpenSession");
        lpCore->SetValid(0);
        return spInstance->SetLastError(-99, "");
    }

    int lnResult = lpRequest->CreateRequest(this, mpcSkuName, mpcSkuVersion, lnSessionType,
                                            CMassiveSystem::Instance()->mpcGuid, 1);
    if (lnResult)
        return SetLastError(lnResult, "Failed To Create OpenSession Request: %d", lnResult);

    lnResult = lpRequest->Submit();
    if (lnResult)
        return SetLastError(lnResult, "Failed To Submit OpenSession Request: %d", lnResult);

    return 0;
}

int CMassiveClientCore::RequestSessionClose()
{
    if (!CRequestObject::GetMassiveSessionID())
        return spInstance->SetLastError(-188, "No Session to Close");

    void* lpMemory = CMassiveListNode::operator new(sizeof(CRequestCloseSession));
    CRequestCloseSession* lpRequest = lpMemory ? ::new (lpMemory) CRequestCloseSession() : 0;
    if (!lpRequest)
    {
        CMassiveClientCore* lpCore = spInstance;
        CLog::Log(2, lpCore->GetBaseObjectName(), "ALLOCATION Failed for CRequestCloseSession");
        lpCore->SetValid(0);
        return spInstance->SetLastError(-99, "");
    }

    int lnResult = lpRequest->CreateRequest(this);
    if (lnResult)
        return SetLastError(lnResult, "Failed To Create CloseSession Request: %d", lnResult);

    lnResult = lpRequest->Submit();
    if (lnResult)
        return SetLastError(lnResult, "Failed To Submit CloseSession Request: %d", lnResult);

    return 0;
}

// ---------------------------------------------------------------------------
// Session requests and their completions
// ---------------------------------------------------------------------------

int CMassiveClientCore::RequestLocateService()
{
    void* lpMemory = CMassiveListNode::operator new(sizeof(CRequestLocateService));
    CRequestLocateService* lpRequest = lpMemory ? ::new (lpMemory) CRequestLocateService() : 0;
    if (!lpRequest)
    {
        CMassiveClientCore* lpCore = spInstance;
        CLog::Log(2, lpCore->GetBaseObjectName(), "ALLOCATION Failed for CRequestLocateService");
        lpCore->SetValid(0);
        return spInstance->SetLastError(-99, "");
    }

    int lnResult = lpRequest->CreateRequest(this, mpcSkuName, mpcSkuVersion);
    if (lnResult)
        return SetLastError(lnResult, "Failed To Create LocateService Request: %d", lnResult);

    lnResult = lpRequest->Submit();
    if (lnResult)
        return SetLastError(lnResult, "Failed To Submit LocateService Request: %d", lnResult);

    SetValid(8);
    return 0;
}

void CMassiveClientCore::HandleError(CRequestObject* pRequest, int /*nErrorCode*/)
{
    int lnError;
    switch (pRequest->GetServerType())
    {
        case 17:
            CLog::Log(2, GetBaseObjectName(), "Failed To Locate Service with Server!");
            lnError = -190;
            break;
        case 35:
            CLog::Log(2, GetBaseObjectName(), "Failed To Open Session with Server!");
            lnError = -189;
            break;
        case 115:
            CLog::Log(2, GetBaseObjectName(), "Failed To Close Session with Server!");
            lnError = -188;
            break;
        default:
            RemoveFromRequestCollect(pRequest);
            return;
    }
    SetLastError(lnError, "");
    SetValid(0);
    RemoveFromRequestCollect(pRequest);
}

// Request types: 17 LocateService, 35 OpenSession, 115 CloseSession.
void CMassiveClientCore::HandleResponse(CRequestObject* pRequest)
{
    const int lnType = pRequest->GetServerType();

    if (lnType == 17)
    {
        CRequestLocateService* lpLocate = static_cast<CRequestLocateService*>(pRequest);
        const char* lpcFailure = 0;

        void* lpMemory = CMassiveListNode::operator new(sizeof(CMassiveList));
        CMassiveList* lpAddressPairs = lpMemory ? ::new (lpMemory) CMassiveList() : 0;
        if (!lpAddressPairs)
        {
            RemoveFromRequestCollect(pRequest);
            lpcFailure = "ALLOCATION Failed for CAddressIndexPair List";
        }
        else
        {
            lpLocate->GetResponseAddressIndexPairs(lpAddressPairs);

            lpMemory = CMassiveListNode::operator new(sizeof(CMassiveList));
            CMassiveList* lpPortPairs = lpMemory ? ::new (lpMemory) CMassiveList() : 0;
            if (!lpPortPairs)
            {
                RemoveFromRequestCollect(pRequest);
                lpcFailure = "ALLOCATION Failed for CPortIndexPair List";
            }
            else
            {
                lpLocate->GetResponsePortIndexPairs(lpPortPairs);
                MassiveSetServerPorts(lpPortPairs);

                // The address pairs are released unused.
                lpAddressPairs->GoToStart();
                while (lpAddressPairs->GetCurr())
                {
                    CAddressIndexPair* lpPair = static_cast<CAddressIndexPair*>(lpAddressPairs->GetCurrData());
                    if (lpPair)
                        delete lpPair;
                    lpAddressPairs->GoToNext();
                }
                lpAddressPairs->RemoveAll();
                lpAddressPairs->~CMassiveList();
                CMassiveBaseObject::operator delete(lpAddressPairs);
            }
        }

        if (lpcFailure)
        {
            CMassiveClientCore* lpCore = spInstance;
            CLog::Log(2, lpCore->GetName(), lpcFailure);
            lpCore->SetValid(0);
            spInstance->SetLastError(-99, "");
            return;
        }

        if (lpLocate->mbHasHeartbeatPeriod)
            spNetworkManager->mnHeartbeatInterval = lpLocate->mbHeartbeatPeriod * 60000;

        mTime.mnStartTime = lpLocate->mnServerTime;
        mTime.mnPauseBase = mTime.GetTimeLocal();
        mnTimeLastFlush = mTime.GetTime();
        mnTimeTickLast = mnTimeLastFlush;

        if (lpLocate->mbHasAutoReportingTime)
        {
            mnImpressionFlushInterval = lpLocate->mbAutoReportingTime * 60000;
            CLog::Log(4, spInstance->GetBaseObjectName(), "Server Configuration: Impression Flush: %I64d",
                       mnImpressionFlushInterval);
        }

        mInternalFlags.mnFlags |= lpLocate->mnServerConfigOptions;
        if (mInternalFlags.mnFlags & 1)
        {
            CLog::Log(4, GetBaseObjectName(), "Server Configuration: Shutdown Client");
            SetValid(6);
            return;
        }
        if (mInternalFlags.mnFlags & 4)
            spInstance->mnImpressionFlushInterval = 0;
        SetValid(10);
    }
    else if (lnType == 35)
    {
        CRequestOpenSession* lpOpen = static_cast<CRequestOpenSession*>(pRequest);
        CRequestObject::SetMassivePlayerID(lpOpen->mnMassivePlayerID);
        CRequestObject::SetMassiveSessionID(lpOpen->mnMassiveSessionID);
        SetValid(13);
        CLog::Log(4, GetBaseObjectName(), "Connected to Server %s",
                   CMassiveSystem::Instance()->mpcGuid ? "Multiplayer" : "Singleplayer");
    }
    else if (lnType == 115)
    {
        CRequestObject::ClearMassiveSessionID();
        if (GetValid() == 11)
            MPSessionCreate();
        else if (GetValid() == 12)
            MPSessionJoin(CMassiveSystem::Instance()->mpcGuid);
    }

    RemoveFromRequestCollect(pRequest);
}

void CMassiveClientCore::SetCustomMemoryFunctions(TMassiveMallocFn pfnMalloc, TMassiveFreeFn pfnFree)
{
    MassiveMalloc = pfnMalloc;
    MassiveFree = pfnFree;
}

} // namespace MassiveAdClient3
