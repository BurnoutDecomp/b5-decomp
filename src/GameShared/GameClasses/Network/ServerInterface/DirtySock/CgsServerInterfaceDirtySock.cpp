#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy
#include "CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterfaceErrors.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceComponent.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePrepareParams.h"
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "lobbyapi.h"        // LobbyApiStatus / LobbyApiRequestCB / LobbyApiMsgT
#include "lobbylogin.h"      // LobbyLoginCreate / LobbyLoginDestroy / LobbyLoginAlertT
#include "gamemanager.h"     // GameManagerCreate / GameManagerDestroy / GameManagerOnline
#include "lobbytagfield.h"   // TagFieldSetNumber / TagFieldSetString / TagFieldSetFlags
#include "lobbysetting.h"    // LobbySettingCreate / LobbySettingDestroy
#include "connapi.h"         // ConnApiCreate / ConnApiDestroy / ConnApiOnline / ConnApiControl
#include "netconn.h"         // NetConnMAC
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\CgsServerInterfaceDirtySock.cpp"
#include <string.h>          // strlen / strncpy

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::ServerInterfaceDirtySock::GetMessageBuffer            @ 0x82580B48
//   CgsNetwork::ServerInterfaceDirtySock::`vector deleting destructor'@ 0x827DB3A0
//
// ---------------------------------------------------------------------------
// GetMessageBuffer @ 0x82580B48
//   lwz   r11, 0x94(this)          ; r11 = mpacMessageBuffer
//   if ( mpacMessageBuffer == 0 )  ; cmplwi/bne
//   {
//       BeginAssert();
//       FireAssert("mpacMessageBuffer",
//                  "..\\..\\..\\GameShared\\GameClasses\\Network/ServerInterface"
//                  "\\DirtySock\\CgsServerInterfaceDirtySock.h", 719);
//       EndAssert();
//   }
//   return mpacMessageBuffer;       ; lwz r3, 0x94(this)
//
// The const accessor asserts the 2 KB message buffer has been allocated, then
// returns it. Member pinned BY NAME (mpacMessageBuffer); the +0x94 X360 offset is
// not reproduced/asserted on a 64-bit host.
//
// ---------------------------------------------------------------------------
// `vector deleting destructor' @ 0x827DB3A0
//   stw  off_820CDBD0, 0(this)     ; reinstall this class's vptr as teardown
//   if ( (flag & 1) != 0 ) operator delete(this);
//   return this;
//
// MSVC's compiler-emitted deleting-destructor thunk for ServerInterfaceDirtySock:
// it reinstalls the vtable pointer (off_820CDBD0) as the dtor chain unwinds to this
// sub-object, then conditionally frees on the delete-expression path. That thunk
// half is compiler codegen, not source, and is regenerated automatically from the
// out-of-line virtual destructor declared below -- so only the (empty) destructor
// body is hand-written, matching the established deleting-destructor convention
// (see CgsServerInterfaceStructureInterface.cpp). Defining the destructor here also
// anchors the vtable emission to this TU, mirroring where the X360 build placed
// off_820CDBD0.
// ---------------------------------------------------------------------------

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\CgsServerInterfaceDirtySock.cpp".

namespace CgsNetwork
{
    ServerInterfaceDirtySock::~ServerInterfaceDirtySock()
    {
    }

    // GetMessageBuffer is header inline (CgsServerInterfaceDirtySock.h:717); its copy is
    // emitted wherever a caller does not inline it.
}

// ---------------------------------------------------------------------------
// The facade's lifecycle, memory hooks, suspend and resume selects, and component dispatch.
// ---------------------------------------------------------------------------

// DirtySDK entry points this TU drives that no vendor header declares yet (platform
// lane). Prototypes follow the call sites.
extern "C"
{
    s32 TagFieldSetToken(char* pRecord, s32 iReclen, const char* pName, s32 iToken);

    // The DirtySDK memory hooks the game provides (defined below).
    void* DirtyMemAlloc(s32 iSize, s32 iMemModule, s32 iMemGroup);
    void  DirtyMemFree(void* pMem, s32 iMemModule, s32 iMemGroup);
}

namespace CgsNetwork
{
    // The lobby select options are retained in a pointer slot read by Construct.
    const char* KPC_STANDARD_SELECT_OPTIONS =
        "MYGAME=1 GAMES=0 ROOMS=0 USERS=1 MESGS=1 MESGTYPES=100728964 STATS=500 RANKS=1 USERSETS=1";

    namespace
    {
        // The DirtySDK memory group tag the facade allocates its message buffer under.
        const s32 KI_DIRTY_MEM_GROUP_DEFAULT = 0x64666C74;   // 'dflt'


        // Two-letter lobby language codes indexed by the prepare-params language.
        const u16 KAU_LOBBY_LANGUAGE_CODES[16] =
        {
            0x656E,   // "en"
            0x656E,   // "en"
            0x6A61,   // "ja"
            0x6465,   // "de"
            0x6672,   // "fr"
            0x6573,   // "es"
            0x6974,   // "it"
            0x6B6F,   // "ko"
            0x7A68,   // "zh"
            0x7074,   // "pt"
            0x6E6C,   // "nl"
            0x7376,   // "sv"
            0x6669,   // "fi"
            0x6461,   // "da"
            0x6E66,   // "nf"
            0x6E64    // "nd"
        };

        // The lobby-login alert text overrides handed to LobbyLoginCreate:
        // { flags, title, message, action } per login alert, in alert order.
        const LobbyLoginAlertT KA_LOBBY_LOGIN_ALERT_TEXT[LOBBYLOGIN_NUMALERTS] =
        {
            { 1, "Unknown Error",
              "An unknown error occurred.",
              "Please retry again later." },
            { 1, "Error",
              "We are currently experiencing network difficulty.",
              "Please try again later." },
            { 1, "Invalid Gamertag",
              "The Gamertag you selected is not appropriate.",
              "Please enter a different Gamertag and try again." },
            { 1, "Invalid Gamertag",
              "The Gamertag you selected is invalid.",
              "Please enter a valid Gamertag and try again." },
            { 1, "Error",
              "Missing parameter(s).",
              "" },
            { 1, "Error",
              "Someone is already logged in with this Gamertag.",
              "Please try again later." },
            { 1, "Locked Account",
              "Your account has been locked by Electronic Arts.",
              "Please contact EA customer support." },
            { 1, "Account banned",
              "Your EA account was banned",
              "Please contact EA customer support." },
            { 1, "Account Disabled",
              "Your EA account was disabled",
              "Please contact EA customer support." },
            { 1, "Account Pending",
              "Your EA account is pending authentication.",
              "Please contact EA customer support." },
            { 1, "Reserved",
              "The Gamertag you selected is reserved.",
              "Please enter another Gamertag and try again." },
            { 1, "Server Error",
              "You are unable to connect to the EA server at this time.",
              "Please check your network connection or try again later." },
            { 1, "Error",
              "The EA server is currently down.",
              "" },
            { 1, "Error",
              "Your connection has been interrupted.",
              "Please check to see if you are still connected to Xbox Live or try again later." },
            { 1, "Invalid Device",
              "A cheat device has been detected on your system.",
              "You will now be disconnected from the EA server. Remove the device if you want to reconnect." },
            { 1, "Unknown Error",
              "An unknown error occurred.",
              "Please retry again later." },
            { 1, "Error",
              "Someone is already logged in with this account.",
              "Please try again later." },
            { 1, "Invalid Password",
              "Your EA Login Account password is incorrect.",
              "Please use EA Connect to change your password or have your old password E-mailed to you." },
            { 1, "Invalid reg key",
              "Your EA reg key is incorrect.",
              "Please try again or call customer service." },
            { 1, "Duplicate account ",
              "The account already exists.",
              "Please contact EA customer support." },
            { 1, "Invalid email",
              "You have entered an invalid email.",
              "Please try again later." },
            { 1, "Invalid Parental email",
              "You have entered an invalid parent or guardian email address.",
              "Please try again later." },
            { 1, "User is too young.",
              "You are too young to play.",
              "Please try again when you are older." },
            { 1, "Password sent.",
              "Email with your account details has been sent.",
              "" },
            { 1, "Error.",
              "Too many login attempts.",
              "" },
            { 1, "Error.",
              "The password does not match what the server has on file.",
              "" },
            { 1, "Account Disabled.",
              "The account assciated with this Email has been deactivated.",
              "" },
        };

        // The facade's fallback 'nfnd' mapping (ConvertError retries against it).
        const DSErrorToServerInterfaceError KA_DEFAULT_DS_ERROR_MAPPING[1] =
        {
            { 0x6E666E64, E_SERVER_INTERFACE_GAMES_ERROR_NO_GAMES_FOUND }   // 'nfnd'
        };
        const s32 KI_NUM_DEFAULT_DS_ERROR_MAPPINGS = 1;
    }

    // Class-static: the heap every DirtySock allocation is carved from.
    CgsMemory::HeapMalloc* ServerInterfaceDirtySock::mpMemoryBlock = 0;

    // Class-static: the network log stream.
    CgsDev::Log::LogChannelOutput ServerInterfaceDirtySock::mNetStreamLogChannelOutput;

    void* ServerInterfaceDirtySock::MemAlloc(s32 liSize, s32 /*liAlignment*/, s32 /*liPool*/)
    {
        CGS_ASSERT_AT(mpMemoryBlock, "mpMemoryBlock", CGS_ARTIST_FILE, 227);
        CGS_ASSERT_AT(mpMemoryBlock->GetAllocator()->ValidateHeap(
                       EA::Allocator::GeneralAllocator::kHeapValidationLevelFull),
                   "mpMemoryBlock->GetAllocator()->ValidateHeap(rw::core::GeneralAllocator::kHeapValidationLevelFull)", CGS_ARTIST_FILE, 229);

        void* lpBlock = mpMemoryBlock->Malloc(liSize, 4);

        CGS_ASSERT_AT(mpMemoryBlock->GetAllocator()->ValidateHeap(
                       EA::Allocator::GeneralAllocator::kHeapValidationLevelFull),
                   "mpMemoryBlock->GetAllocator()->ValidateHeap(rw::core::GeneralAllocator::kHeapValidationLevelFull)", CGS_ARTIST_FILE, 231);

        if (lpBlock == 0)
        {
            mpMemoryBlock->PrintAllocations();
        }
        // ARTIST 0x82875494..0x82875578 (line 236): the failed request, the largest free block and the
        // contiguous figure after clearing the cache.
        CGS_ASSERT_STREAM_AT(lpBlock != 0,
            "Trying to alloc " << liSize << " when largest free block is "
                << mpMemoryBlock->GetLargestFreeBlock(false) << ". If we cleared the cache we could alloc "
                << mpMemoryBlock->GetLargestFreeBlock(true),
            CGS_ARTIST_FILE, 236);
        return lpBlock;
    }

    void ServerInterfaceDirtySock::MemFree(void* lpBlock, s32 /*liAlignment*/, s32 /*liPool*/)
    {
        CGS_ASSERT_AT(mpMemoryBlock,
            "mpMemoryBlock", CGS_ARTIST_FILE, 256 /* ARTIST 0x828755B8 */);
        mpMemoryBlock->Free(lpBlock);
    }

    void ServerInterfaceDirtySock::SetMemoryBuffer(CgsMemory::HeapMalloc* lpHeapMalloc)
    {
        CGS_ASSERT_AT(lpHeapMalloc,
            "lpHeapMalloc",
            CGS_ARTIST_FILE, 932 /* ARTIST 0x82875C34 */);
        CGS_ASSERT_AT(mpMemoryBlock == 0,
            "mpMemoryBlock == NULL",
            CGS_ARTIST_FILE, 934 /* ARTIST 0x82875C60 */);
        mpMemoryBlock = lpHeapMalloc;
    }

    void ServerInterfaceDirtySock::ReleaseMemoryBuffer()
    {
        CGS_ASSERT_AT(mpMemoryBlock,
            "mpMemoryBlock",
            CGS_ARTIST_FILE, 950 /* ARTIST 0x82875CB0 */);
        mpMemoryBlock = 0;
    }

    void ServerInterfaceDirtySock::Construct()
    {
        mpcStandardSelectOptions = KPC_STANDARD_SELECT_OPTIONS;
        mpLobbyAPIRef     = 0;
        mpLobbyLoginRef   = 0;
        mpConnApiRef      = 0;
        mpGameManagerRef  = 0;
        mpSettingRef      = 0;
        mpacMessageBuffer = 0;
        mpMemoryBlock     = 0;
        mpcCurrentAction  = 0;
        meStatus          = E_STATUS_IDLE;
        miLastError       = 0;
        mpfConnectionStatusChangeCallback = 0;
        mpConnectionStatusChangeUserData  = 0;
        mpcVersion   = 0;
        mpcSKU       = 0;
        mpcSLUS      = 0;
        miLanguage   = 0;
        mbRecreateDirtySock  = false;
        mbWaitingToSuspend   = false;
        miSuspendUpdateFlags = 0;
        mConnApiPrepareParams.miPort       = 0;
        mConnApiPrepareParams.miMaxPlayers = 0;
        mConnApiPrepareParams.mbPeerToPeer = false;

        ClearRegisteredComponents();

        miCgsNetworkServerInterfacePM1 =
            CgsDev::PerfMonCpu::AddMonitor("Int - DirtySock Update", CgsDev::E_PMP_9, false, 5.0f, true);
        CGS_ASSERT_AT(miCgsNetworkServerInterfacePM1 >= 0,
            "miCgsNetworkServerInterfacePM1 >= 0",
            CGS_ARTIST_FILE, 311 /* ARTIST 0x828859C4 */);
    }

    bool ServerInterfaceDirtySock::Prepare(ServerInterfacePrepareParams* lpParams)
    {
        CGS_ASSERT_AT(mpMemoryBlock,
            "Set a memory buffer before preparing the lobby", CGS_ARTIST_FILE, 330 /* ARTIST 0x828980DC */);

        CGS_ASSERT_AT(mpacMessageBuffer == 0,
            "mpacMessageBuffer == NULL", CGS_ARTIST_FILE, 334 /* ARTIST 0x82898104 */);


        mpacMessageBuffer = static_cast<char*>(MemAlloc(KI_MESSAGE_BUFFER_SIZE, 0, KI_DIRTY_MEM_GROUP_DEFAULT));
        CGS_ASSERT_AT(mpacMessageBuffer,
            "mpacMessageBuffer", CGS_ARTIST_FILE, 336 /* ARTIST 0x82898140 */);

        miLanguage            = lpParams->mLobbyParams.miLanguage;
        mpcVersion            = lpParams->mLobbyParams.mpcVersion;
        mpcSKU                = lpParams->mLobbyParams.mpcSKU;
        mpcSLUS               = lpParams->mLobbyParams.mpcSLUS;
        mConnApiPrepareParams = lpParams->mConnAPIParams;

        AllocateDirtySock();

        mpcCurrentAction     = 0;
        meStatus             = E_STATUS_IDLE;
        miLastError          = 0;
        mbRecreateDirtySock  = false;
        mbWaitingToSuspend   = false;
        miSuspendUpdateFlags = 0;

        RegisterComponents(lpParams->mapComponents);
        return true;
    }

    bool ServerInterfaceDirtySock::Release()
    {
        FreeDirtySock();

        if (mpacMessageBuffer != 0)
        {
            DirtyMemFree(mpacMessageBuffer, 0, KI_DIRTY_MEM_GROUP_DEFAULT);
            mpacMessageBuffer = 0;
        }

        mpcCurrentAction     = 0;
        miLastError          = 0;
        mbRecreateDirtySock  = false;
        mbWaitingToSuspend   = false;
        miSuspendUpdateFlags = 0;
        meStatus             = E_STATUS_IDLE;

        ClearRegisteredComponents();
        return true;
    }

    void ServerInterfaceDirtySock::Destruct()
    {
        CGS_ASSERT_AT(mpMemoryBlock == 0,
            "Release the memory block before calling Destruct!",
                CGS_ARTIST_FILE, 409 /* ARTIST 0x82885A90 */);

        CGS_ASSERT_AT(mpLobbyAPIRef == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 410 /* ARTIST 0x82885ABC */);

        CGS_ASSERT_AT(mpLobbyLoginRef == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 411 /* ARTIST 0x82885AE0 */);

        CGS_ASSERT_AT(mpConnApiRef == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 412 /* ARTIST 0x82885B04 */);

        CGS_ASSERT_AT(mpGameManagerRef == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 413 /* ARTIST 0x82885B28 */);

        CGS_ASSERT_AT(mpSettingRef == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 414 /* ARTIST 0x82885B4C */);

        CGS_ASSERT_AT(mpacMessageBuffer == 0,
            "Call release before calling Destruct!",
                CGS_ARTIST_FILE, 415 /* ARTIST 0x82885B70 */);


        mpLobbyAPIRef     = 0;
        mpLobbyLoginRef   = 0;
        mpConnApiRef      = 0;
        mpGameManagerRef  = 0;
        mpSettingRef      = 0;
        mpacMessageBuffer = 0;
        mpMemoryBlock     = 0;
        mpcCurrentAction  = 0;
        meStatus          = E_STATUS_IDLE;
        miLastError       = 0;
        mpcVersion        = 0;
        mpcSKU            = 0;
        mpcSLUS           = 0;
        miLanguage        = 0;
        mbRecreateDirtySock  = false;
        mbWaitingToSuspend   = false;
        miSuspendUpdateFlags = 0;

        ClearRegisteredComponents();
    }

    void ServerInterfaceDirtySock::Update()
    {
        CGS_ASSERT_AT(GetLobbyAPIRef(),
            "Prepare the server interface before calling update!",
            CGS_ARTIST_FILE, 454 /* ARTIST 0x82898210 */);

        CgsDev::PerfMonCpu::StartMonitor(miCgsNetworkServerInterfacePM1);
        LobbyApiUpdate(mpLobbyAPIRef);
        CgsDev::PerfMonCpu::StopMonitor(miCgsNetworkServerInterfacePM1);

        if (mbRecreateDirtySock)
        {
            FreeDirtySock();
            AllocateDirtySock();
            mbRecreateDirtySock = false;
            miLastError         = 0;
            meStatus            = E_STATUS_IDLE;
            mpcCurrentAction    = 0;
        }

        if (mbWaitingToSuspend)
        {
            Suspend(miSuspendUpdateFlags);
        }
    }

    // DWARF CgsServerInterfaceDirtySock.cpp:665: the PS3 body tests lbSet (line 667) and makes the call with 1 or 0
    // in each arm (lines 669 / 673; the compiler joins the two calls).
    void ServerInterfaceDirtySock::SetSuspendFlag(char* lpcBuffer, s32 liBufferLength,
                                                  const char* lpcFlag, bool lbSet)
    {
        if (lbSet)
        {
            TagFieldSetNumber(lpcBuffer, liBufferLength, lpcFlag, 1);
        }
        else
        {
            TagFieldSetNumber(lpcBuffer, liBufferLength, lpcFlag, 0);
        }
    }

    void ServerInterfaceDirtySock::Suspend(s32 liUpdateFlags)
    {
        // DWARF CgsServerInterfaceDirtySock.cpp:687..: lpcMessageBuffer (:689), liMessageBufferLength (:690),
        // liMessageTypes (:721); the games component is read at each use (GetGameComponent, DWARF h:686).
        char* lpcMessageBuffer;
        s32   liMessageBufferLength;

        if (meStatus != E_STATUS_IDLE)
        {
            // An action is in flight: remember the request and retry from Update.
            miSuspendUpdateFlags = liUpdateFlags;
            mbWaitingToSuspend   = true;
            return;
        }

        miSuspendUpdateFlags = 0;
        mbWaitingToSuspend   = false;

        lpcMessageBuffer      = GetMessageBuffer();
        liMessageBufferLength = GetMessageBufferLength();
        lpcMessageBuffer[0] = 0;
        LobbyApiSuspend(mpLobbyAPIRef);

        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "USERS",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_USERS) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "GAMES",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_GAMES) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "MYGAME",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_MYGAME) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "ROOMS",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_ROOMS) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "MESGS",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_MESSAGES) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "ASYNC",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_ASYNC) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "USERSETS",
                       (liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_USERSETS) != 0);
        SetSuspendFlag(lpcMessageBuffer, liMessageBufferLength, "INGAME",
                       static_cast<ServerInterfaceGames*>(GetGameComponent()) != 0 &&
                       static_cast<ServerInterfaceGames*>(GetGameComponent())->IsLocalPlayerInGame());

        if ((liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_MESSAGES) == KI_SUSPENSION_UPDATE_MASK_MESSAGES)
        {
            s32 liMessageTypes = 0x10000;
            if (static_cast<ServerInterfaceGames*>(GetGameComponent()) != 0 &&
                static_cast<ServerInterfaceGames*>(GetGameComponent())->IsLocalPlayerInGame())
            {
                liMessageTypes = 0x10080;
            }
            TagFieldSetFlags(lpcMessageBuffer, liMessageBufferLength, "MESGTYPES", liMessageTypes);
        }
        else
        {
            TagFieldSetNumber(lpcMessageBuffer, liMessageBufferLength, "MESGTYPES", 0);
        }

        if ((liUpdateFlags & KI_SUSPENSION_UPDATE_MASK_STATS) == KI_SUSPENSION_UPDATE_MASK_STATS)
        {
            TagFieldSetNumber(lpcMessageBuffer, liMessageBufferLength, "STATS", 500);
        }
        else
        {
            TagFieldSetNumber(lpcMessageBuffer, liMessageBufferLength, "STATS", 0);
        }

        StartActionCore("Suspend select request");
        CGS_ASSERT_AT(LobbyApiRequestCB(mpLobbyAPIRef, 0x73656C65 /* 'sele' */, lpcMessageBuffer,
                                        &ServerInterfaceDirtySock::SuspendSelectCallback, this) >= 0,
                   "DirtySock::LobbyApiRequestCB(GetLobbyAPIRef(), 'sele', lpcMessageBuffer, SuspendSelectCallback, this) >= 0", CGS_ARTIST_FILE, 759);
    }

    void ServerInterfaceDirtySock::Resume()
    {
        LobbyApiResume(mpLobbyAPIRef);

        GetMessageBuffer()[0] = 0;

        // CgsCore::StrnCpy (CgsStringUtils.h:55; ARTIST 0x82885DD0 asserts at that line).
        CgsCore::StrnCpy(GetMessageBuffer(), GetStandardSelectOptions(), KI_MESSAGE_BUFFER_SIZE);

        StartActionCore("Resume select request");
        LobbyApiRequestCB(GetLobbyAPIRef(), 0x73656C65 /* 'sele' */, GetMessageBuffer(),
                          &ServerInterfaceDirtySock::ResumeSelectCallback, this);

    }

    bool ServerInterfaceDirtySock::IsSuspended() const
    {
        return LobbyApiStatus(mpLobbyAPIRef, 0x73757370 /* 'susp' */, 0, 0) == 1;
    }

    EServerInterfaceError ServerInterfaceDirtySock::ConvertError(int liError,
                                                                const DSErrorToServerInterfaceError* lpTable,
                                                                int liCount) const
    {
        s32 liResult = E_SERVER_INTERFACE_ERROR_UNHANDLED;
        if (liError == 0)
        {
            return E_SERVER_INTERFACE_ERROR_NONE;
        }

        const DSErrorToServerInterfaceError* lpMappings = lpTable;
        s32 liNumMappings = liCount;
        if (lpTable == 0 || liCount == 0)
        {
            liNumMappings = KI_NUM_DEFAULT_DS_ERROR_MAPPINGS;
            lpMappings    = KA_DEFAULT_DS_ERROR_MAPPING;
        }

        s32 liIndex = 0;
        for (; liIndex < liNumMappings; ++liIndex)
        {
            if (lpMappings[liIndex].miDSCode == liError)
            {
                liResult = lpMappings[liIndex].meError;
                break;
            }
        }

        // Not in the caller's table: retry against the default mapping.
        if (liIndex == liNumMappings && lpTable != KA_DEFAULT_DS_ERROR_MAPPING)
        {
            return ConvertError(liError, KA_DEFAULT_DS_ERROR_MAPPING, KI_NUM_DEFAULT_DS_ERROR_MAPPINGS);
        }
        return static_cast<EServerInterfaceError>(liResult);
    }

    // The const status queries both call this range-checked entry at 0x8286F378.
    const ServerInterfaceComponent* ServerInterfaceDirtySock::GetComponent(EComponents leComponent) const
    {
        CGS_ASSERT_AT(leComponent >= E_COMPONENTS_START && leComponent < E_COMPONENTS_COUNT,
                      "leComponent >= E_COMPONENTS_START && leComponent < E_COMPONENTS_COUNT",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/ServerInterface\\DirtySock\\CgsServerInterfaceDirtySock.h", 746);
        return maComponents[leComponent].mpComponent;
    }

    ServerInterfaceDirtySock::EStatus ServerInterfaceDirtySock::GetStatus(EComponents leComponent) const
    {
        if (leComponent == E_COMPONENTS_COUNT)
        {
            return meStatus;
        }
        CGS_ASSERT_AT(GetComponent(leComponent),
            "GetComponent( leComponent )",
            CGS_ARTIST_FILE, 1044 /* ARTIST 0x82875EC8 */);
        return static_cast<EStatus>(GetComponent(leComponent)->GetStatus());
    }

    s32 ServerInterfaceDirtySock::GetLastError(EComponents leComponent) const
    {
        if (leComponent == E_COMPONENTS_COUNT)
        {
            return miLastError;
        }
        CGS_ASSERT_AT(GetComponent(leComponent),
            "GetComponent( leComponent )",
            CGS_ARTIST_FILE, 1067 /* ARTIST 0x82885EA0 */);
        return GetComponent(leComponent)->GetLastError();
    }

    void ServerInterfaceDirtySock::ClearLastError(EComponents leComponent)
    {
        if (leComponent == E_COMPONENTS_COUNT)
        {
            miLastError      = 0;
            meStatus         = E_STATUS_IDLE;
            mpcCurrentAction = 0;
            return;
        }
        CGS_ASSERT_AT(GetComponent(leComponent),
            "GetComponent( leComponent )",
            CGS_ARTIST_FILE, 1092 /* ARTIST 0x82885F38 */);
        GetComponent(leComponent)->ClearLastError();
    }

    s32 ServerInterfaceDirtySock::GetAndClearLastError(EComponents leComponent)
    {
        if (leComponent == E_COMPONENTS_COUNT)
        {
            const s32 liError = GetLastError(E_COMPONENTS_COUNT);
            ClearLastError(E_COMPONENTS_COUNT);
            return liError;
        }
        CGS_ASSERT_AT(GetComponent(leComponent), "GetComponent( leComponent )", CGS_ARTIST_FILE, 1120);
        return GetComponent(leComponent)->GetAndClearLastError();
    }

    // ARTIST expands this completion path in the select callbacks and disconnect dispatch.
    __forceinline void ServerInterfaceDirtySock::FinishActionSuccessfully()
    {
        mNetStreamLogChannelOutput << "Finish Action: " << mpcCurrentAction << " successfully\n";
        mpcCurrentAction = 0;
        meStatus = E_STATUS_IDLE;
        miLastError = 0;
    }

    void ServerInterfaceDirtySock::OnEvent(EServerInterfaceEvent leEvent, void* lpData)
    {
        switch (leEvent)
        {
        case E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED:
            // Lost the lobby: fail every busy component's action, finish our own, and
            // rebuild the DirtySock objects on the next Update.
            for (EComponents le = E_COMPONENTS_START; le < E_COMPONENTS_COUNT; le++)
            {
                ServerInterfaceComponent* lpComponent = GetComponent(le);
                if (lpComponent != 0 && lpComponent->GetStatus() == E_STATUS_BUSY)
                {
                    lpComponent->EndActionCore(0);
                }
            }

            if (meStatus == E_STATUS_BUSY)
            {
                FinishActionSuccessfully();
            }
            mbRecreateDirtySock = true;
            break;

        case E_SERVER_INTERFACE_CONNECTION_EVENT_CONNECTED:
        {
            // Bring the peer and game managers online with the lobby partition and the
            // local user's name / machine address (the 'self' user record).
            char lacPartition[64];
            LobbyApiUserT lSelf;
            LobbyApiStatus(mpLobbyAPIRef, 0x70617274 /* 'part' */, lacPartition, sizeof(lacPartition));
            LobbyApiStatus(mpLobbyAPIRef, 0x73656C66 /* 'self' */, &lSelf, sizeof(lSelf));
            ConnApiOnline(mpConnApiRef, lacPartition, lSelf.name, &lSelf.MachineAddr);
            GameManagerOnline(mpGameManagerRef, lSelf.name);
            break;
        }
        default:
            break;
        }

        for (EComponents le = E_COMPONENTS_START; le < E_COMPONENTS_COUNT; le++)
        {
            ServerInterfaceComponent* lpComponent = GetComponent(le);
            if (lpComponent != 0)
            {
                lpComponent->OnEvent(leEvent, lpData);
            }
        }
    }

    void ServerInterfaceDirtySock::AllocateDirtySock()
    {
        CreateLobbyApi();

        mpLobbyLoginRef = LobbyLoginCreate(mpLobbyAPIRef, KA_LOBBY_LOGIN_ALERT_TEXT);
        CGS_ASSERT_AT(mpLobbyLoginRef,
            "Lobby Login reference creation failed!", CGS_ARTIST_FILE, 491 /* ARTIST 0x82890D40 */);


        CreateConnApi();

        mpGameManagerRef = GameManagerCreate(mpLobbyAPIRef, mpConnApiRef);
        CGS_ASSERT_AT(mpGameManagerRef,
            "Failed to allocate GameManager", CGS_ARTIST_FILE, 587 /* ARTIST 0x82890D7C */);


        mpSettingRef = LobbySettingCreate(mpLobbyAPIRef);
        CGS_ASSERT_AT(mpSettingRef,
            "Failed to allocate SettingRef", CGS_ARTIST_FILE, 602 /* ARTIST 0x82890DAC */);


        OnEvent(E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_CREATED, 0);
    }

    void ServerInterfaceDirtySock::FreeDirtySock()
    {
        OnEvent(E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_DESTROYING, 0);

        if (mpSettingRef != 0)
        {
            LobbySettingDestroy(mpSettingRef);
            mpSettingRef = 0;
        }
        if (mpGameManagerRef != 0)
        {
            GameManagerDestroy(mpGameManagerRef);
            mpGameManagerRef = 0;
        }
        if (mpConnApiRef != 0)
        {
            mpfConnectionStatusChangeCallback = 0;
            ConnApiDestroy(mpConnApiRef);
            mpConnApiRef = 0;
        }
        if (mpLobbyLoginRef != 0)
        {
            LobbyLoginDestroy(mpLobbyLoginRef);
            mpLobbyLoginRef = 0;
        }
        if (mpLobbyAPIRef != 0)
        {
            LobbyApiDestroy(mpLobbyAPIRef);
            mpLobbyAPIRef = 0;
        }
    }

    void ServerInterfaceDirtySock::CreateLobbyApi()
    {
        CGS_ASSERT_AT(mpcVersion, "mpcVersion", CGS_ARTIST_FILE, 516);
        CGS_ASSERT_AT(mpcSKU, "mpcSKU", CGS_ARTIST_FILE, 517);
        CGS_ASSERT_AT(mpcSLUS, "mpcSLUS", CGS_ARTIST_FILE, 518);

        // Build the "LOC" token: the lower-cased two-letter language code, country "ZZ".
        const u16 luLanguage = KAU_LOBBY_LANGUAGE_CODES[miLanguage];
        u32 luHigh;
        if (static_cast<u8>(luLanguage >> 8) >= 'A' && static_cast<u8>(luLanguage >> 8) <= 'Z')
        {
            luHigh = static_cast<u8>(luLanguage >> 8) | 0x20;
        }
        else
        {
            luHigh = (luLanguage >> 8) & 0xFF;
        }
        u32 luLow;
        if (static_cast<u8>(luLanguage) >= 'A' && static_cast<u8>(luLanguage) <= 'Z')
        {
            luLow = static_cast<u8>(luLanguage) | 0x20;
        }
        else
        {
            luLow = luLanguage & 0xFF;
        }
        const s32 liLocality = static_cast<s32>((((luHigh << 8) + luLow) << 16) + 0x5A5A);

        GetMessageBuffer()[0] = 0;
        TagFieldSetString(GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "VERS", mpcVersion);
        TagFieldSetString(GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "SKU", mpcSKU);
        TagFieldSetString(GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "SLUS", mpcSLUS);
        TagFieldSetToken(GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "LOC", liLocality);
        char* lpcBuffer = GetMessageBuffer();
        TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "MID", NetConnMAC());

        mpLobbyAPIRef = LobbyApiCreate(GetMessageBuffer(), 0, 0, 0);
        LobbyApiControl(mpLobbyAPIRef, 0x7274696D /* 'rtim' */, 30000);
        CGS_ASSERT_AT(mpLobbyAPIRef, "Lobby API reference creation failed!", CGS_ARTIST_FILE, 543);
    }

    void ServerInterfaceDirtySock::CreateConnApi()
    {
        mpConnApiRef = ConnApiCreate(mConnApiPrepareParams.miPort, mConnApiPrepareParams.miMaxPlayers,
                                     &ServerInterfaceDirtySock::ConnApiCallback, this);
        CGS_ASSERT_AT(mpConnApiRef,
            "Failed to allocate ConnAPI", CGS_ARTIST_FILE, 563 /* ARTIST 0x82885C20 */);


        ConnApiControl(mpConnApiRef, 0x70656572 /* 'peer' */, mConnApiPrepareParams.mbPeerToPeer, 0, 0);
        ConnApiControl(mpConnApiRef, 0x6D776964 /* 'mwid' */, 1000, 0, 0);
    }

    void ServerInterfaceDirtySock::StartActionCore(const char* lpcAction)
    {
        mNetStreamLogChannelOutput << "StartAction: " << lpcAction << "\n";
        CGS_ASSERT_STREAM_AT(meStatus != E_STATUS_BUSY,
                             "Trying to start " << lpcAction << " when still doing " << mpcCurrentAction << "\n",
                             CGS_ARTIST_FILE, 986);

        mpcCurrentAction = lpcAction;
        meStatus         = E_STATUS_BUSY;
        miLastError      = 0;
    }

    void ServerInterfaceDirtySock::ClearRegisteredComponents()
    {
        for (EComponents le = E_COMPONENTS_START; le < E_COMPONENTS_COUNT; le++)
        {
            maComponents[le].mpComponent     = 0;
            maComponents[le].mConnApiCallback = 0;
        }
    }

    void ServerInterfaceDirtySock::RegisterComponents(ServerInterfaceComponent* const* lapComponents)
    {
        for (EComponents le = E_COMPONENTS_START; le < E_COMPONENTS_COUNT; le++)
        {
            maComponents[le].mpComponent = lapComponents[le];
            maComponents[le].mConnApiCallback = 0;
        }
    }

    void ServerInterfaceDirtySock::ResumeSelectCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* /*lpMsg*/,
                                                        void* lpUserData)
    {
        ServerInterfaceDirtySock* lpServerInterface = static_cast<ServerInterfaceDirtySock*>(lpUserData);
        lpServerInterface->FinishActionSuccessfully();
    }

    void ServerInterfaceDirtySock::SuspendSelectCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                         void* lpUserData)
    {
        ServerInterfaceDirtySock* lpServerInterface = static_cast<ServerInterfaceDirtySock*>(lpUserData);
        if (lpMsg->code == 0)
        {
            lpServerInterface->FinishActionSuccessfully();
            return;
        }
        CGS_FAIL_STREAM_AT("Suspending returned error code " << lpMsg->code << " and hence failed.\n",
                             CGS_ARTIST_FILE, 1310);
    }

    void ServerInterfaceDirtySock::ConnApiCallback(DirtySock::ConnApiRefT* lpConnApi,
                                                   DirtySock::ConnApiCbInfoT* lpCbInfo, void* lpUserData)
    {
        ServerInterfaceDirtySock* lpServerInterface = static_cast<ServerInterfaceDirtySock*>(lpUserData);

        // Fan the ConnApi status change out to every registered component that asked for it.
        for (EComponents le = E_COMPONENTS_START; le < E_COMPONENTS_COUNT; le++)
        {
            ServerInterfaceComponent* lpComponent = lpServerInterface->GetComponent(le);
            if (lpComponent != 0)
            {
                ServerInterfaceComponentData::ServerInterfaceConnApiCallback lpfnCallback =
                    lpServerInterface->GetConnApiComponentCallback(le);
                if (lpfnCallback != 0)
                {
                    lpfnCallback(lpCbInfo, lpComponent);
                }
            }
        }

        if (lpServerInterface->mpfConnectionStatusChangeCallback != 0)
        {
            lpServerInterface->mpfConnectionStatusChangeCallback(
                lpConnApi, lpCbInfo, lpServerInterface->mpConnectionStatusChangeUserData);
        }
    }
}

// The DirtySDK memory hooks: every SDK allocation is routed through the facade's heap.
extern "C" void* DirtyMemAlloc(s32 iSize, s32 iMemModule, s32 iMemGroup)
{
    return CgsNetwork::ServerInterfaceDirtySock::MemAlloc(iSize, iMemModule, iMemGroup);
}

extern "C" void DirtyMemFree(void* pMem, s32 iMemModule, s32 iMemGroup)
{
    CgsNetwork::ServerInterfaceDirtySock::MemFree(pMem, iMemModule, iMemGroup);
}

#undef CGS_ARTIST_FILE
