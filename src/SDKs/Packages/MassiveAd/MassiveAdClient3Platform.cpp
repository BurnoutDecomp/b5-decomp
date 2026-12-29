#include "SDKs/Packages/MassiveAd/MassiveAdClient3Request.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3NetworkManager.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Objects.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestLocateService.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ClientCore.h"

#include <cstring>   // std::memset / std::memcpy / std::strstr
#include <cstdio>    // _snprintf

// xmassiveadclient.lib massiveplatform.obj, lines 63-78: empty on this big-endian build
// (ARTIST folds every copy into the bare blr at 0x82AD5078).

float htonf(float fValue)
{
    return fValue;
}

float ntohf(float fValue)
{
    return fValue;
}

unsigned long long htonll(unsigned long long nValue)
{
    return nValue;
}

unsigned long long ntohll(unsigned long long nValue)
{
    return nValue;
}

// ARTIST holds the three functions below between CRequestOpenSession and CMassiveAdObject (0x82BD5460..0x82BD5588), away from
// CNetworkManager (0x82BD0C48..0x82BD2000), and calls SetDNSPending and SetDNSFinished from DNS: they are this object's.

// ---------------------------------------------------------------------------
// MassiveSetServerPorts: global scope (ARTIST export 0x82BD5460, no namespace)
// ---------------------------------------------------------------------------
void MassiveSetServerPorts(MassiveAdClient3::CMassiveList* pPorts)
{
    using namespace MassiveAdClient3;

    pPorts->GoToStart();
    while (pPorts->GetCurr())
    {
        CPortIndexPair* lpPair = static_cast<CPortIndexPair*>(pPorts->GetCurrData());
        CNetworkManager::SetServerPort(static_cast<unsigned char>(lpPair->GetType()), lpPair->GetPort());
        pPorts->GoToNext();
    }

    pPorts->GoToStart();
    while (pPorts->GetCurr())
    {
        CMassiveBaseObject* lpPair = static_cast<CMassiveBaseObject*>(pPorts->GetCurrData());
        if (lpPair)
            delete lpPair;
        pPorts->GoToNext();
    }
    pPorts->RemoveAll();
    pPorts->~CMassiveList();
    CMassiveBaseObject::operator delete(pPorts);
}

namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// MassiveInet_ntop
// ---------------------------------------------------------------------------
char* MassiveInet_ntop(int /*nFamily*/, const void* pSrc, char* pcDst, int nSize)
{
    if (!pSrc || nSize < 16 || !pcDst)
        return 0;

    unsigned int luAddress = *static_cast<const unsigned int*>(pSrc);
    // ARTIST 0x82BD5564 calls the XDK CRT _snprintf entry at 0x82C10930.
    _snprintf(pcDst, static_cast<size_t>(nSize), "%d.%d.%d.%d", luAddress >> 24,
              (luAddress >> 16) & 0xFF, (luAddress >> 8) & 0xFF, luAddress & 0xFF);
    return pcDst;
}

// ---------------------------------------------------------------------------
// DNS @ 0x82BD5588: looks for the MASSIVE title servers and gives the chosen address to the manager.
// ---------------------------------------------------------------------------
namespace
{

// The log channel name the lookup traces under.
const char gcLspLogName[] = "X" "360 LSP";

const unsigned int KU_MASSIVE_SERVICE_ID = 22;
const unsigned int KU_MAX_TITLE_SERVERS  = 10;

} // anonymous namespace

unsigned long DNS(void* pParam)
{
    CLog::Log(5, gcLspLogName, "Starting");
    CNetworkManager::SetDNSPending();

    if (pParam)
    {
        CMassiveList* lpAddresses = static_cast<CMassiveList*>(pParam);
        lpAddresses->GoToStart();
        while (lpAddresses->GetCurr())
        {
            CMassiveBaseObject* lpPair = static_cast<CMassiveBaseObject*>(lpAddresses->GetCurrData());
            if (lpPair)
                delete lpPair;
            lpAddresses->GoToNext();
        }
        lpAddresses->RemoveAll();
        lpAddresses->~CMassiveList();
        CMassiveBaseObject::operator delete(lpAddresses);
    }

    DWORD lnServersReturned = 0;
    unsigned int lnMassiveServers = 0;
    HANDLE lhEnum = INVALID_HANDLE_VALUE;
    DWORD lnBufferSize = 0;
    XTITLE_SERVER_INFO laServers[KU_MAX_TITLE_SERVERS];
    XTITLE_SERVER_INFO laMassiveServers[KU_MAX_TITLE_SERVERS];
    XONLINE_SERVICE_INFO lServiceInfo;
    std::memset(laServers, 0, sizeof(laServers));
    std::memset(laMassiveServers, 0, sizeof(laMassiveServers));

    DWORD lnResult = XOnlineGetServiceInfo(KU_MASSIVE_SERVICE_ID, &lServiceInfo);
    if (FAILED(lnResult))
    {
        CLog::Log(2, gcLspLogName, "XOnlineGetServiceInfo failed with 0x%0x.", lnResult);
    }
    else if (FAILED(lnResult = XTitleServerCreateEnumerator(0, KU_MAX_TITLE_SERVERS, &lnBufferSize, &lhEnum)))
    {
        CLog::Log(2, gcLspLogName, "XTitleServerCreateEnumerator failed with 0x%0x.", lnResult);
    }
    else if (FAILED(lnResult = XEnumerate(lhEnum, laServers, sizeof(laServers), &lnServersReturned, 0)))
    {
        CLog::Log(2, gcLspLogName, "XEnumerate failed with 0x%0x.", lnResult);
        CloseHandle(lhEnum);
    }
    else
    {
        CloseHandle(lhEnum);
        if (!lnServersReturned)
        {
            CLog::Log(2, gcLspLogName, "No servers were returned from XTitleServerCreateEnumerator.");
        }
        else
        {
            CLog::Log(5, gcLspLogName, "Found %d servers:", lnServersReturned);
            for (unsigned int i = 0; i < lnServersReturned; ++i)
            {
                if (std::strstr(laServers[i].szServerInfo, "MASSIVE"))
                {
                    laMassiveServers[lnMassiveServers] = laServers[i];
                    ++lnMassiveServers;
                }
                CLog::Log(5, gcLspLogName, "%d:\"%hs\" located at %d.%d.%d.%d", i, laServers[i].szServerInfo,
                           laServers[i].inaServer.s_net, laServers[i].inaServer.s_host, laServers[i].inaServer.s_lh,
                           laServers[i].inaServer.s_impno);
            }

            if (!lnMassiveServers)
            {
                CLog::Log(2, gcLspLogName, "No MASSIVE SG's were returned from XTitleServerCreateEnumerator.");
            }
            else
            {
                CLog::Log(5, gcLspLogName, "Found %d Massive Servers:", lnMassiveServers);
                for (unsigned int i = 0; i < lnMassiveServers; ++i)
                {
                    XTITLE_SERVER_INFO& lServer = laMassiveServers[i];
                    CLog::Log(5, gcLspLogName, "%d:\"%hs\" located at %d.%d.%d.%d", i, lServer.szServerInfo,
                               lServer.inaServer.s_net, lServer.inaServer.s_host, lServer.inaServer.s_lh,
                               lServer.inaServer.s_impno);
                }

                unsigned int luRandom;
                XNetRandom(reinterpret_cast<unsigned char*>(&luRandom), sizeof(luRandom));
                unsigned int luSelected = luRandom % lnMassiveServers;
                CLog::Log(5, gcLspLogName, "Selected Server %d...", luSelected);
                CLog::Log(5, gcLspLogName, "Getting secure address for Server %d...", luSelected);

                IN_ADDR lSecureAddress;
                int lnError = XNetServerToInAddr(laMassiveServers[luSelected].inaServer,
                                               KU_MASSIVE_SERVICE_ID, &lSecureAddress);
                if (lnError)
                {
                    CLog::Log(2, gcLspLogName, "XNetServerToInAddr failed with %d.", lnError);
                }
                else
                {
                    for (unsigned int i = 0; i < 16; ++i)
                        CNetworkManager::SetServerAddress(i, static_cast<int>(lSecureAddress.s_addr), 0);
                }
            }
        }
    }

    CNetworkManager::SetDNSFinished();
    CLog::Log(5, gcLspLogName, "Exiting");
    return 0;
}

} // namespace MassiveAdClient3
