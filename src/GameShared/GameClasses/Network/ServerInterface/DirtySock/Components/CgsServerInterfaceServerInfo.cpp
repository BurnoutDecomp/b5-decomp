#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceServerInfo.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/System/CgsHardwareSku.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"   // full ServerInterfaceDirtySock (GetLobbyAPIRef)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h"   // DSErrorToServerInterfaceError
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf
#include "lobbyapi.h"                                   // DirtySDK LobbyApiInfo/Status + LobbyApiRefT
#include "lobbytagfield.h"                              // DirtySDK TagFieldFind/GetString/GetEpoch

#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceServerInfo.cpp"

#include <string.h>   // _strnicmp

// Case-insensitive bounded compare (console strnicmp -> MSVC _strnicmp).
#if defined(_MSC_VER)
#  define strnicmp _strnicmp
#endif

// The component reads the lobby's tagfield "config" / "self" / "pred" records via
// LobbyApiInfo/Status and pulls named fields out of them. URLs are formatted with the
// current hardware language code substituted in.

namespace CgsNetwork
{
    // Per-language packed 2-char language code, indexed by HardwareSku::FindLanguage.
    const s32 KI_NUM_LANGUAGE_STRINGS = 24;
    u32 KAU_LANGUAGE_STRINGS[KI_NUM_LANGUAGE_STRINGS] =
    {
        0x656E, 0x656E, 0x656E, 0x656E, 0x656E, 0x656E, 0x656E, 0x656E,   // "en" x8
        0x656E, 0x656E, 0x6672, 0x6465, 0x656E, 0x656E, 0x656E, 0x6974,   // "en" "en" "fr" "de" "en" "en" "en" "it"
        0x6A61, 0x656E, 0x656E, 0x656E, 0x656E, 0x656E, 0x6573, 0x656E,   // "ja" "en" x5 "es" "en"
    };

    namespace
    {
        // LobbyApiInfo / LobbyApiStatus selector fourccs (big-endian packed, as the
        // X360 immediates show).
        // ('self' / 'conf': written as four-character codes at the calls; DWARF lists
        // no such constants for this file)
        const s32 KI_SELECT_PRED = 0x70657264;   // 'perd'

        // DWARF CgsServerInterfaceServerInfo.cpp:4 / :7 / :10 (list order); ARTIST 0x820E9320 / 0x820E91BC / 0x820E9328.
        const char KAC_TOSAC_URL[8] = "TOS_URL";
        const char KAC_NEWS_URL[9]  = "NEWS_URL";
        const DSErrorToServerInterfaceError KA_DOWNLOAD_NEWS_SERVER_INTERFACE_ERROR_MAPPING[2] =
        {
            { 0,      E_SERVER_INTERFACE_ERROR_NONE },
            { 'nfnd', E_SERVER_INTERFACE_SERVER_INFO_ERROR_ITEM_NOT_FOUND },
        };
    }

    // The game-news request, as ServerInterfaceDownloadableConfig's: ARTIST 0x820E925C, 0x820E9338.
    const int ServerInterfaceServerInfo::KAI_ACTION_CODE_MAPPING[E_ACTION_COUNT] = { 'news' };
    const DSErrorToServerInterfaceErrorTable ServerInterfaceServerInfo::KA_DS_ERROR_TABLE_LOOKUP[E_ACTION_COUNT] =
    {
        { KA_DOWNLOAD_NEWS_SERVER_INTERFACE_ERROR_MAPPING, 2 },
    };
}

namespace CgsNetwork
{

// Server info reacts to no server-interface event.
void ServerInterfaceServerInfo::OnEvent(EServerInterfaceEvent /*leEvent*/, void* /*lpData*/)
{
}

void ServerInterfaceServerInfo::Construct()
{
    miLastError          = 0;                              // +0x0C
    mpcCurrentAction     = "";                             // +0x04
    meStatus             = 2;                              // +0x08
    mpServerInterface    = 0;                              // +0x10
    meCurrentAction      = E_ACTION_COUNT;                 // +0x1C
}

void ServerInterfaceServerInfo::Destruct()
{
    mpServerInterface = 0;                                 // +0x10
    meCurrentAction   = E_ACTION_COUNT;                    // +0x1C (= 1)
}

bool ServerInterfaceServerInfo::Prepare(ServerInterfaceDirtySock* lpServerInterface)
{
    mpServerInterface    = lpServerInterface;              // +0x10
    mpGameNewsCallback   = 0;                              // +0x14
    meCurrentAction      = E_ACTION_COUNT;                 // +0x1C
    mpGameNewsData       = 0;                              // +0x18
    miRequestedNewsIndex = 0;                              // +0x20
    return true;
}

bool ServerInterfaceServerInfo::Release()
{
    mpServerInterface    = 0;                              // +0x10
    meCurrentAction      = E_ACTION_COUNT;                 // +0x1C
    mpGameNewsCallback   = 0;                              // +0x14
    mpGameNewsData       = 0;                              // +0x18
    miRequestedNewsIndex = 0;                              // +0x20
    return true;
}

void ServerInterfaceServerInfo::Update()
{
}

void ServerInterfaceServerInfo::Suspend()
{
}

void ServerInterfaceServerInfo::Resume()
{
}

void ServerInterfaceServerInfo::FindUrl(const char* lpcUrlKey, char* lpcOut, s32 liOutLen)
{
    CGS_ASSERT_AT(NULL != mpServerInterface->GetLobbyAPIRef(),
                  "NULL != mpServerInterface->GetLobbyAPIRef()", CGS_ARTIST_FILE, 363);

    // Pull the 'self' status record and the 'conf' info record, then read the named
    // URL template out of the config record (defaulting to the empty error string).
    LobbyApiUserT lPlayerInfo;
    LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), 'self',
                   &lPlayerInfo, sizeof(lPlayerInfo));

    const char* lpcConf = static_cast<const char*>(
        LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), 'conf'));
    const char* lpcField = TagFieldFind(lpcConf, lpcUrlKey);

    char lacUrlTemplate[KI_URL_LENGTH];
    TagFieldGetString(lpcField, lacUrlTemplate, KI_URL_LENGTH,
                      "");

    // Map the hardware sku/language to the language-string index, then build a
    // null-terminated 2-char big-endian language code to substitute into the template.
    const s32 liLanguage = CgsSystem::HardwareSku::FindLanguage();
    const u32 luLangCode = KAU_LANGUAGE_STRINGS[liLanguage];

    char lacLangCode[8];
    lacLangCode[0] = static_cast<char>(luLangCode >> 8);
    lacLangCode[1] = static_cast<char>(luLangCode);
    lacLangCode[2] = 0;

    // The lobby user's locality supplies the second two-character substitution.
    const u32 luRegionWord = lPlayerInfo.uLocality;
    char lacRegionCode[8];
    lacRegionCode[0] = static_cast<char>(luRegionWord >> 8);
    lacRegionCode[1] = static_cast<char>(luRegionWord);
    lacRegionCode[2] = 0;

    CgsCore::SPrintf(lpcOut, static_cast<u32>(liOutLen), lacUrlTemplate,
                     lacLangCode, lacRegionCode);
}

void ServerInterfaceServerInfo::GetTosUrl(char* lpcOut, s32 liOutLen)
{
    FindUrl(KAC_TOSAC_URL, lpcOut, liOutLen);
}

void ServerInterfaceServerInfo::GetNewsUrl(char* lpcOut, s32 liOutLen)
{
    FindUrl(KAC_NEWS_URL, lpcOut, liOutLen);
}

void ServerInterfaceServerInfo::GetTelemetryAuthString(char* lpcOut, s32 liOutLen)
{
    CGS_ASSERT_AT(NULL != mpServerInterface->GetLobbyAPIRef(),
                  "NULL != mpServerInterface->GetLobbyAPIRef()", CGS_ARTIST_FILE, 524);

    const char* lpcPred = static_cast<const char*>(
        LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_PRED));
    TagFieldGetString(TagFieldFind(lpcPred, "EX-Telemetry"), lpcOut, liOutLen, "");
}

void ServerInterfaceServerInfo::GetStringFromClientConfig(const char* lpcKey,
                                                          char* lpcOut, s32 liOutLen)
{
    CGS_ASSERT_AT(NULL != mpServerInterface->GetLobbyAPIRef(),
                  "NULL != mpServerInterface->GetLobbyAPIRef()", CGS_ARTIST_FILE, 572);

    const char* lpcConf = static_cast<const char*>(
        LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), 'conf'));
    TagFieldGetString(TagFieldFind(lpcConf, lpcKey), lpcOut, liOutLen, "");
}

bool ServerInterfaceServerInfo::IsNewsUpdated() const
{
    const char* lpcConf = static_cast<const char*>(
        LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), 'conf'));
    const char* lpcPred = static_cast<const char*>(
        LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_PRED));

    const u32 luNewsDate = TagFieldGetEpoch(TagFieldFind(lpcConf, "NEWS_DATE"), 1);
    const u32 luLast     = TagFieldGetEpoch(TagFieldFind(lpcPred, "LAST"), 1);
    return luNewsDate >= luLast;
}

u32 ServerInterfaceServerInfo::GetTimeStampFromClientConfig(const char* lpcKey)
{
    CGS_ASSERT_AT(mpServerInterface->GetMessageBuffer(),
                  "mpServerInterface->GetMessageBuffer()", CGS_ARTIST_FILE, 594);

    mpServerInterface->GetMessageBuffer()[0] = 0;
    GetStringFromClientConfig(lpcKey, mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE);
    u32 luTimestamp = 0;
    if (strnicmp(mpServerInterface->GetMessageBuffer(), "0", KI_MESSAGE_BUFFER_SIZE) != 0)
    {
        luTimestamp = TagFieldGetEpoch(mpServerInterface->GetMessageBuffer(), 0);
    }
    return luTimestamp;
}

}
