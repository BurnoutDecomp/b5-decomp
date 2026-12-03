// Native DirtySDK display-list lookups from the original lobbyapilist.c owner.
// The original accessors return through the compact size-optimized leaf.

#include "lobbyapi_x360_internal.h"

DispListRef* LobbyApiListGetDisp(LobbyApiRefT* pLobbyApi, s32 iListType)
{
    LobbyListRefT* pListRef = pLobbyApi->pListRef;
    if (pListRef != NULL)
    {
        return pListRef->Lists[iListType].pDisp;
    }
    return NULL;
}

HasherRef* LobbyApiListGetHash(LobbyApiRefT* pLobbyApi, s32 iListType)
{
    LobbyListRefT* pListRef = pLobbyApi->pListRef;
    if (pListRef != NULL)
    {
        return pListRef->Lists[iListType].pHash;
    }
    return NULL;
}
