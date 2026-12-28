#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceHttp.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceHttp.cpp"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterfaceErrors.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"   // MemAlloc / MemFree
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include <string.h>   // strlen, _strnicmp

// Case-insensitive bounded compare (console strnicmp -> MSVC _strnicmp).
#if defined(_MSC_VER)
#  define strnicmp _strnicmp
#endif

// The HTTPS download component over DirtySDK ProtoHttp. StartHttpsDownload issues the
// GET; Update pumps the transfer, sizes the buffer from the body length, receives the
// whole body and rejects an HTML error page, then completes the action. The buffer is
// owned by the component until DestroyHttpsDownload (or a disconnect) frees it.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceHttp.cpp".

namespace CgsNetwork
{
    namespace
    {
        // ProtoHttp receive-buffer size handed to ProtoHttpCreate.
        const s32 KI_PROTO_HTTP_BUFFER_SIZE = 0x2000;

        // ProtoHttpStatus selectors.
        const s32 KI_HTTP_STATUS_TIMEOUT = 0x74696D65;   // 'time'
        const s32 KI_HTTP_STATUS_BODY    = 0x626F6479;   // 'body'

        // ProtoHttpStatus('body') result while the header is still pending.
        const s32 KI_HTTP_BODY_PENDING = -2;

        // Download results EndAction maps through the error table.
        const s32 KI_HTTP_RESULT_OK           = 0;
        const s32 KI_HTTP_RESULT_TIMEOUT      = 1;
        const s32 KI_HTTP_RESULT_FAILURE      = 2;
        const s32 KI_HTTP_RESULT_INVALID_DATA = 3;

    }

    // 48 marks an action that is not a lobby request; ARTIST 0x820E9340, before the error mapping.
    const int ServerInterfaceHttp::KAI_ACTION_CODE_MAPPING[E_ACTION_COUNT] = { 48 };

    namespace
    {
        const DSErrorToServerInterfaceError KA_HTTP_DS_SERVER_INTERFACE_ERROR_MAPPING[4] =
        {
            { KI_HTTP_RESULT_OK,           E_SERVER_INTERFACE_ERROR_NONE },
            { KI_HTTP_RESULT_TIMEOUT,      E_SERVER_INTERFACE_HTTP_ERROR_CONNECTION_TIMEOUT },
            { KI_HTTP_RESULT_FAILURE,      E_SERVER_INTERFACE_HTTP_ERROR_DOWNLOAD_FAILURE },
            { KI_HTTP_RESULT_INVALID_DATA, E_SERVER_INTERFACE_HTTP_ERROR_INVALID_DOWNLOAD_DATA },
        };
    }

    const DSErrorToServerInterfaceErrorTable
    ServerInterfaceHttp::KA_DS_ERROR_TABLE_LOOKUP[ServerInterfaceHttp::E_ACTION_COUNT] =
    {
        { KA_HTTP_DS_SERVER_INTERFACE_ERROR_MAPPING, 4 },
    };

    const char* ServerInterfaceHttp::KAPC_ACTION_NAMES[ServerInterfaceHttp::E_ACTION_COUNT] =
    {
        "Download Http",
    };

    void ServerInterfaceHttp::Construct()
    {
        meStatus               = 2;
        mpcCurrentAction       = "";
        miLastError            = 0;
        mpServerInterface      = 0;
        mpHttp                 = 0;
        mpcDownloadBuffer      = 0;
        meCurrentAction        = E_ACTION_COUNT;
        miAmountHttpDownloaded = 0;
        miHttpBufferSize       = 0;
        mi16Timeout            = 0;
    }

    void ServerInterfaceHttp::Destruct()
    {
        mpServerInterface      = 0;
        mpHttp                 = 0;
        mpcDownloadBuffer      = 0;
        meCurrentAction        = E_ACTION_COUNT;
        miAmountHttpDownloaded = 0;
        miHttpBufferSize       = 0;
        mi16Timeout            = 0;
    }

    bool ServerInterfaceHttp::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        mpServerInterface = lpServerInterface;
        meCurrentAction   = E_ACTION_COUNT;
        mpHttp            = ProtoHttpCreate(KI_PROTO_HTTP_BUFFER_SIZE);
        CGS_ASSERT_AT(NULL != mpHttp,
            "NULL != mpHttp", CGS_ARTIST_FILE, 143 /* ARTIST 0x8287AA9C */);
        return true;
    }

    bool ServerInterfaceHttp::Release()
    {
        mpServerInterface = 0;
        meCurrentAction   = E_ACTION_COUNT;
        if (mpcDownloadBuffer != 0)
        {
            ServerInterfaceDirtySock::MemFree(mpcDownloadBuffer, 0, 0);
            mpcDownloadBuffer = 0;
        }
        if (mpHttp != 0)
        {
            ProtoHttpDestroy(mpHttp);
            mpHttp = 0;
        }
        return true;
    }

    void ServerInterfaceHttp::Update()
    {
        if (mpHttp == 0 || meCurrentAction != E_ACTION_DOWNLOADING)
        {
            return;
        }

        ProtoHttpUpdate(mpHttp);

        if (ProtoHttpStatus(mpHttp, KI_HTTP_STATUS_TIMEOUT, 0, 0) == 1)
        {
            EndAction(KI_HTTP_RESULT_TIMEOUT);
            return;
        }

        if (miHttpBufferSize <= 0)
        {
            miHttpBufferSize = ProtoHttpStatus(mpHttp, KI_HTTP_STATUS_BODY, 0, 0);
            if (miHttpBufferSize < 0 && miHttpBufferSize != KI_HTTP_BODY_PENDING)
            {
                EndAction(KI_HTTP_RESULT_INVALID_DATA);
            }
        }
        else
        {
            if (mpcDownloadBuffer == 0)
            {
                mpcDownloadBuffer = static_cast<char*>(
                    ServerInterfaceDirtySock::MemAlloc(miHttpBufferSize + 1, 0, 0));
            }

            const char* lpcTestString  = "<!DOCTYPE";
            const char* lpcTestString2 = "<html>";
            const s32 liRecvResult = ProtoHttpRecvAll(mpHttp, mpcDownloadBuffer, miHttpBufferSize);
            if (liRecvResult > 0)
            {
                miAmountHttpDownloaded = liRecvResult;

                // A server error page instead of the requested document.
                if (strnicmp(mpcDownloadBuffer, lpcTestString, strlen(lpcTestString)) == 0)
                {
                    EndAction(KI_HTTP_RESULT_FAILURE);
                    return;
                }
                if (strnicmp(mpcDownloadBuffer, lpcTestString2, strlen(lpcTestString2)) == 0)
                {
                    EndAction(KI_HTTP_RESULT_FAILURE);
                    return;
                }

                mpcDownloadBuffer[miAmountHttpDownloaded] = 0;
                EndAction(KI_HTTP_RESULT_OK);
            }
            else if (liRecvResult < 0)
            {
                EndAction(KI_HTTP_RESULT_INVALID_DATA);
            }
        }
    }

    // Nothing to pause or restart: the server interface's suspend / resume fan-out reaches the
    // shared empty body for this component.
    void ServerInterfaceHttp::Suspend()
    {
    }

    void ServerInterfaceHttp::Resume()
    {
    }

    void ServerInterfaceHttp::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
    {
        if (leEvent == E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED)
        {
            miAmountHttpDownloaded = 0;
            meCurrentAction        = E_ACTION_COUNT;
            mi16Timeout            = 0;
            if (mpcDownloadBuffer != 0)
            {
                ServerInterfaceDirtySock::MemFree(mpcDownloadBuffer, 0, 0);
                mpcDownloadBuffer = 0;
            }
            ClearLastError();
        }
    }

    EServerInterfaceError ServerInterfaceHttp::ConvertError(s32 liError, EAction leAction)
    {
        // Indexed twice in one call expression (ARTIST EndAction 0x8287AB34: two lwzx).
        return ServerInterfaceComponent::ConvertError(liError, KA_DS_ERROR_TABLE_LOOKUP[leAction].mpMappingTable,
                                                      KA_DS_ERROR_TABLE_LOOKUP[leAction].miNumMappings);
    }

    void ServerInterfaceHttp::EndAction(s32 liError)
    {
        CGS_ASSERT_AT(meCurrentAction != E_ACTION_COUNT,
            "Trying to end an action when not doing anything\n",
            "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceHttp.cpp", 414 /* ARTIST 0x8287AB10 */);

        ServerInterfaceComponent::EndActionCore(ConvertError(liError, meCurrentAction));

        miHttpBufferSize = 0;
        meCurrentAction  = E_ACTION_COUNT;
        mi16Timeout      = 0;
    }

    void ServerInterfaceHttp::StartHttpsDownload(const char* lpcUrl, s32 liBufferSize, s16 li16Timeout)
    {
        CGS_ASSERT_AT(mpHttp != 0,
            "mpHttp != NULL", CGS_ARTIST_FILE, 437 /* ARTIST 0x8287ABB0 */);

        miHttpBufferSize       = liBufferSize;
        miAmountHttpDownloaded = 0;

        CGS_ASSERT_AT(li16Timeout > 0,
            "li16Timeout > 0", CGS_ARTIST_FILE, 442 /* ARTIST 0x8287ABE4 */);

        mi16Timeout = li16Timeout;
        ProtoHttpGet(mpHttp, lpcUrl, 0);

        meCurrentAction = E_ACTION_DOWNLOADING;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[E_ACTION_DOWNLOADING]);
    }

    void ServerInterfaceHttp::StopHttpDownload()
    {
        if (meCurrentAction == E_ACTION_DOWNLOADING)
        {
            ProtoHttpAbort(mpHttp);
            EndAction(KI_HTTP_RESULT_OK);
        }
    }

    void ServerInterfaceHttp::DestroyHttpsDownload()
    {
        if (mpcDownloadBuffer != 0)
        {
            ServerInterfaceDirtySock::MemFree(mpcDownloadBuffer, 0, 0);
            mpcDownloadBuffer = 0;
        }
    }

    u8* ServerInterfaceHttp::GetHttpsDownloadBuffer()
    {
        return reinterpret_cast<u8*>(mpcDownloadBuffer);
    }
}
