#include "SDKs/EA/GameTalk/GameTalk.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h" // CgsAttribSys::AttribSysMemoryManager
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // CgsAttribSys::AttribSysPackageAllocator
#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "SDKs/Packages/GameTalk/1.8.0/include/GameTalk/IGameTalkProtocol.h" // EA::GameTalk::IGameTalkProtocol
#include "rw/core/stdc/stdc.h"                       // rw::core::stdc::StringLength / StringnCopy

#include <cctype>  // tolower
#include <new>     // placement new
#include <xtl.h>             // XMemCpy
#include <ppcintrinsics.h>   // __loadwordbytereverse

// ============================================================================
// SDKs/EA/GameTalk/GameTalk.cpp
//
// EA::GameTalk namespace-level helpers, reconstructed store-for-store from the
// X360 .XEX (BURNOUT_X360_ARTIST.XEX):
//   EA::GameTalk::Alloc      @ 0x82838000
//   EA::GameTalk::Free       @ 0x82836E18
//   EA::GameTalk::StrIEqual  @ 0x82836C60
//
// Alloc/Free route GameTalk's allocations through the AttribSys GameTalk package
// allocator. ARTIST inlines AttribSysMemoryManager::GetGameTalkAllocator() at every site and has no
// standalone copy, so the accessor is header-inline with its own sbHasLinearAllocator assert
// (CgsAttribSysMemoryManager.h:192); the call sites here only call it. The NULL guard
// short-circuits before the allocator is touched (Alloc returns 0, Free does nothing).
//
// The wire reads and writes copy through XMemCpy and byte-swap through the SDK's byte-reversed load of a
// by-value copy, as ARTIST does at every site (ReadString 0x82837E88: XMemCpy of four bytes into a zeroed
// local, a copy to the next slot, one lwbrx).
// ============================================================================

namespace EA
{
namespace GameTalk
{
    // ARTIST 0x82837E88 / 0x82837F40 / 0x82838D98 / 0x82837B50 / 0x82837770: the by-value copy lands in a
    // stack slot and one byte-reversed load reads it back.
    inline u32 SwapBytes(u32 luValue) { return __loadwordbytereverse(0, &luValue); }

    // @ 0x82838000 -- allocate luSize bytes from the GameTalk package allocator.
    // r3 = size (compared unsigned: cmplwi); r4 = the allocation's name, which this body never reads: every ARTIST
    // caller loads a string literal into r4 before the call (AllocateDataBuffer 0x82838634 "GameTalkMessage",
    // GameTalkManager::GameTalkManager 0x8283933C "GameTalkManager", NFSLiveLink 0x82B4629C / 0x82B468BC
    // "GameTalk::GameTalkMessage"). A zero size returns 0 without touching the allocator.
    // Otherwise the inlined accessor asserts sbHasLinearAllocator and Malloc(&dword_83011B64, size, 0) runs.
    void* Alloc(u32 luSize, const char* /*lpcName*/)
    {
        if (luSize)
        {
            return CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Malloc(luSize, 0);
        }
        return 0;
    }

    // @ 0x82836E18 -- free a block previously returned by Alloc. r3 = block; a NULL
    // block does nothing. Otherwise the inlined accessor asserts sbHasLinearAllocator and
    // Free(&dword_83011B64, block) runs. The function returns void: the asm sets no result (the
    // `mr r3,r31` a pointer return adds is absent).
    void Free(void* lpBlock)
    {
        if (lpBlock)
        {
            CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Free(lpBlock);
        }
    }

    // @ 0x82836C60 -- case-insensitive C-string equality. Walks both strings in
    // lockstep comparing tolower() of each byte; on the first mismatch returns false,
    // and on reaching the end of either string returns whether both terminated at the
    // same position (i.e. *lpcLhs == *lpcRhs at the stop point).
    bool StrIEqual(const char* lpcLhs, const char* lpcRhs)
    {
        while (*lpcLhs && *lpcRhs)
        {
            if (tolower(*lpcLhs++) != tolower(*lpcRhs++))
                return false;
        }
        return *lpcLhs == *lpcRhs;
    }

    // ========================================================================
    // GameTalkMessage bodies (reconstructed from BURNOUT_X360_ARTIST.XEX).
    // ========================================================================

    // Shared entry-buffer capacity, doubled on grow by AddKeyContent. The seed is a
    // data-segment constant in the console image, NOT zero: a zero seed would make the
    // first AllocateDataBuffer ask for 0 bytes and leave the doubling in AddKeyContent
    // stuck at 0 forever, so every message would write its entries through a null table.
    // The config handshake's version string, a writable .data slot (ARTIST 0x82F32FC0 holds the pointer to "2.0.0.0":
    // GameTalkManager::GameTalkManager 0x82839350 and ConfigHandler 0x82839054 both `lwz` the slot before
    // SendKeywordMessage). .data order: this pointer, then KsDataBufferCapacity (0x82F32FC4 = 25), then the two
    // pointers below (0x82F32FC8 / 0x82F32FCC).
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found for the three string slots; ARTIST 0x82F32FC0 / FC8 / FCC.
    const char* KAC_CONFIG_VERSION = "2.0.0.0";
    s32 GameTalkMessage::KsDataBufferCapacity = 25;
    // ReceiveMessage 0x828390E0 loads the filter text it hands IsMessageMatching from this slot; ConfigHandler
    // 0x82839018 loads the key it compares against from the next one.
    const char* KAC_SERVER_MESSAGE_CHANNEL = "Server Message";
    const char* KAC_UPDATE_TARGET_NAME_KEY = "UpdateTargetName";

    // Allocate (and zero) the message's key/content entry-pointer table at the current
    // shared capacity. The console tags the allocation "GameTalkMessage"; Alloc ignores
    // the tag. One slot per entry -- the console asks for four bytes a slot, widened here
    // to the host pointer size like every other pointer in this class. The zero fill runs
    // over the freshly returned block unguarded, so an exhausted GameTalk package heap
    // faults here exactly as it does on the console.
    void* GameTalkMessage::AllocateDataBuffer()
    {
        KeyContent** lppBuffer = static_cast<KeyContent**>(
            EA::GameTalk::Alloc(static_cast<s32>(sizeof(KeyContent*)) * KsDataBufferCapacity, "GameTalkMessage"));

        for (s32 liSlot = 0; liSlot < KsDataBufferCapacity; ++liSlot)
            lppBuffer[liSlot] = 0;

        return lppBuffer;
    }

    // @ 0x828387A8 -- construct a message bound to the named tool channel. Zeroes the
    // flag/entry/count fields, then eagerly allocates the entry-pointer buffer.
    void GameTalkMessage::operator delete(void* lpBlock)
    {
        EA::GameTalk::Free(lpBlock);
    }

    GameTalkMessage::GameTalkMessage(const char* lpcChannel)
        : mbParsed(false)
        , mppEntries(0)
        , miNumKeys(0)
        , mpcChannel(lpcChannel)
    {
        mppEntries = static_cast<KeyContent**>(AllocateDataBuffer());
    }

    // @ 0x82837860 -- tear down the message. Frees the key/content storage. Two
    // strategies keyed on mbParsed (parsed-from-wire frees the channel + each entry's key
    // and content + the slot; built-locally frees only the slots), then the entry table.
    GameTalkMessage::~GameTalkMessage()
    {
        CgsAttribSys::AttribSysPackageAllocator* lpAllocator =
            CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator();

        if (mbParsed)
        {
            lpAllocator->Free(const_cast<char*>(mpcChannel));
            for (s32 liIndex = 0; liIndex < miNumKeys; ++liIndex)
            {
                KeyContent* lpEntry = mppEntries[liIndex];
                lpAllocator->Free(const_cast<char*>(lpEntry->mpcKey));
                lpAllocator->Free(const_cast<void*>(lpEntry->mpContent));
                if (lpEntry)
                    lpAllocator->Free(lpEntry);
                mppEntries[liIndex] = 0;
            }
        }
        else
        {
            for (s32 liIndex = 0; liIndex < miNumKeys; ++liIndex)
            {
                KeyContent* lpEntry = mppEntries[liIndex];
                if (lpEntry)
                    lpAllocator->Free(lpEntry);
                mppEntries[liIndex] = 0;
            }
        }

        if (mppEntries)
            lpAllocator->Free(mppEntries);
        mppEntries = 0;
    }

    // @ 0x82838800 -- attach a key/content entry to the message, growing the entry-pointer
    // buffer (doubling the shared KsDataBufferCapacity) when it is full. Returns the freshly
    // package-allocated 16-byte entry (or NULL on allocation failure).
    void* GameTalkMessage::AddKeyContent(
        const char* lpcKey, s32 liType, const void* lpContent, s32 liLength)
    {
        if (miNumKeys >= KsDataBufferCapacity)
        {
            const s32 liOldCapacity = KsDataBufferCapacity;
            KsDataBufferCapacity *= 2;

            KeyContent** lppNewEntries =
                static_cast<KeyContent**>(AllocateDataBuffer());
            for (s32 liSlot = 0; liSlot < liOldCapacity; ++liSlot)
                lppNewEntries[liSlot] = mppEntries[liSlot];

            if (mppEntries)
                EA::GameTalk::Free(mppEntries);

            mppEntries = lppNewEntries;
        }

        KeyContent* lpEntry = new KeyContent(lpcKey, liType, lpContent, liLength);

        mppEntries[miNumKeys++] = lpEntry;
        return lpEntry;
    }

    // @ 0x82836DD0 / 0x82836DE8 / 0x82836E00 -- indexed entry accessors.
    const char* GameTalkMessage::GetKey(s32 liIndex) const
    {
        return mppEntries[liIndex]->mpcKey;
    }

    const void* GameTalkMessage::GetContent(s32 liIndex) const
    {
        return mppEntries[liIndex]->mpContent;
    }

    s32 GameTalkMessage::GetSize(s32 liIndex) const
    {
        return mppEntries[liIndex]->miSize;
    }

    // The live key/content entry count -- a plain read of the count word.
    s32 GameTalkMessage::GetNumKeys() const
    {
        return miNumKeys;
    }

    // The message's tool channel string (the +0x10 member).
    // Look the named key up (case-insensitively, the same StrIEqual the channel filters
    // use) and hand back that entry's content blob. NULL when the message carries no
    // entries or none of them matches.
    const char* GameTalkMessage::GetKeyContent(const char* lpcKey) const
    {
        for (s32 liIndex = 0; liIndex < miNumKeys; ++liIndex)
        {
            KeyContent* const* lppEntries = mppEntries;
            if (EA::GameTalk::StrIEqual(lppEntries[liIndex]->mpcKey, lpcKey))
                return static_cast<const char*>(mppEntries[liIndex]->mpContent);
        }
        return 0;
    }

    // @ 0x82837E88 -- parse a length-prefixed string from the wire cursor. Reads a
    // big-endian u32 length, advances past it, package-allocates len+1 bytes, copies len
    // bytes and NUL-terminates, advancing the cursor past the len string bytes.
    char* GameTalkMessage::ReadString(const char*& rlpCursor)
    {
        u32 luSwap = 0;
        XMemCpy(&luSwap, rlpCursor, 4);
        const u32 luLength = SwapBytes(luSwap);
        rlpCursor += 4;

        char* lpcString = static_cast<char*>(
            CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Malloc(
                static_cast<size_t>(luLength) + 1, 0));
        rw::core::stdc::StringnCopy(lpcString, rlpCursor, luLength);
        lpcString[luLength] = 0;
        rlpCursor += luLength;
        return lpcString;
    }

    // @ 0x82837F40 -- parse a length-prefixed binary blob from the wire cursor. Reads a
    // big-endian u32 length into *lpuLength, advances the cursor past it, package-allocates
    // that many bytes, copies the payload in and advances past it.
    void* GameTalkMessage::ReadBinary(const char*& rlpCursor, u32* lpuLength)
    {
        u32 luSwap = 0;
        XMemCpy(&luSwap, rlpCursor, 4);
        const u32 luLength = SwapBytes(luSwap);
        rlpCursor += 4;
        *lpuLength = luLength;

        void* lpBlock = CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Malloc(
            static_cast<size_t>(*lpuLength), 0);
        XMemCpy(lpBlock, rlpCursor, *lpuLength);
        rlpCursor += *lpuLength;
        return lpBlock;
    }

    // @ 0x82838D98 -- static factory: decode a big-endian wire buffer into a message.
    // Layout: [u32 header][channel string][u32 keyCount] then keyCount *
    // ([key string][u32 type][content]); type 0 = NUL string, type 1 = length-prefixed
    // binary, other = empty.
    GameTalkMessage* GameTalkMessage::Create(const char* lpBuffer)
    {
        u32 luSwap = 0;
        // The cursor is the parameter itself: ARTIST keeps it in the argument's home slot (`stw r30,0xa4(r1)` at
        // 0x82838DD4, `addi r3,r1,0xa4` for every ReadString / ReadBinary), not in a frame slot of its own.
        XMemCpy(&luSwap, lpBuffer, 4);
        lpBuffer += 4;
        if (static_cast<s32>(SwapBytes(luSwap)) <= 0)
            return 0;

        GameTalkMessage* lpMessage = new GameTalkMessage(ReadString(lpBuffer));

        // The X360 stores mbParsed=1 unconditionally (even on the null-alloc path);
        // preserved store-for-store.
        lpMessage->mbParsed = 1;

        luSwap = 0;
        XMemCpy(&luSwap, lpBuffer, 4);
        s32 liKeyCount = static_cast<s32>(SwapBytes(luSwap));
        lpBuffer += 4;
        while (liKeyCount > 0)
        {
            const char* lpcKey = ReadString(lpBuffer);

            luSwap = 0;
            XMemCpy(&luSwap, lpBuffer, 4);
            u32 luType = SwapBytes(luSwap);
            lpBuffer += 4;

            const void* lpContent = 0;
            s32 liSize = 0;
            if (luType == 0)
            {
                lpContent = ReadString(lpBuffer);
                liSize = rw::core::stdc::StringLength(static_cast<const char*>(lpContent));
            }
            else if (luType == 1)
            {
                u32 luLength = 0;
                lpContent = ReadBinary(lpBuffer, &luLength);
                liSize = static_cast<s32>(luLength);
            }

            lpMessage->AddKeyContent(lpcKey, static_cast<s32>(luType), lpContent, liSize);
            --liKeyCount;
        }
        return lpMessage;
    }

    // @ 0x82837B50 -- serialize the message into a freshly package-allocated big-endian
    // wire buffer. Layout mirrors Create().
    u32 GameTalkMessage::CreateBuffer(const char* lpcKey, void** lppOutBuffer)
    {
        const u32 luKeyLen = static_cast<u32>(rw::core::stdc::StringLength(lpcKey));
        u32 luBodyLen = static_cast<u32>(rw::core::stdc::StringLength(GetChannel())) + 8;

        for (s32 liEntry = 0; liEntry < miNumKeys; ++liEntry)
        {
            luBodyLen += rw::core::stdc::StringLength(mppEntries[liEntry]->mpcKey) + 12;
            luBodyLen += mppEntries[liEntry]->miSize;
        }

        const u32 luTotal = luBodyLen + luKeyLen + 12;

        char* lpcOut = static_cast<char*>(
            CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Malloc(luTotal, 0));
        *lppOutBuffer = lpcOut;

        u32 luSwap;

        luSwap = SwapBytes(luTotal);
        XMemCpy(lpcOut, &luSwap, 4);
        lpcOut += 4;

        luSwap = SwapBytes(luKeyLen);
        XMemCpy(lpcOut, &luSwap, 4);
        lpcOut += 4;

        XMemCpy(lpcOut, lpcKey, luKeyLen);
        lpcOut += luKeyLen;

        luSwap = SwapBytes(luBodyLen);
        XMemCpy(lpcOut, &luSwap, 4);
        lpcOut += 4;

        const u32 luChannelLen =
            static_cast<u32>(rw::core::stdc::StringLength(mpcChannel));
        luSwap = SwapBytes(luChannelLen);
        XMemCpy(lpcOut, &luSwap, 4);
        lpcOut += 4;

        XMemCpy(lpcOut, mpcChannel, luChannelLen);
        lpcOut += luChannelLen;

        const u32 luNumKeys = static_cast<u32>(miNumKeys);
        luSwap = SwapBytes(luNumKeys);
        XMemCpy(lpcOut, &luSwap, 4);
        lpcOut += 4;

        for (s32 liEntry = 0; liEntry < static_cast<s32>(luNumKeys); ++liEntry)
        {
            const u32 luEntryKeyLen =
                static_cast<u32>(rw::core::stdc::StringLength(mppEntries[liEntry]->mpcKey));
            luSwap = SwapBytes(luEntryKeyLen);
            XMemCpy(lpcOut, &luSwap, 4);
            lpcOut += 4;

            XMemCpy(lpcOut, mppEntries[liEntry]->mpcKey, luEntryKeyLen);
            lpcOut += luEntryKeyLen;

            // The two entry fields below are byte-reversed in luSwap's own slot (ARTIST 0x82837D8C / 0x82837DBC:
            // `stw r11,0x50(r1)`, `lwbrx r11,0,r10`, `stw r11,0x50(r1)`, one slot for the whole function); the
            // by-value SwapBytes puts the argument copy in a second slot at these two sites (0x54; 95.4).
            luSwap = static_cast<u32>(mppEntries[liEntry]->miType);
            luSwap = __loadwordbytereverse(0, &luSwap);
            XMemCpy(lpcOut, &luSwap, 4);
            lpcOut += 4;

            const u32 luEntrySize = static_cast<u32>(mppEntries[liEntry]->miSize);
            luSwap = luEntrySize;
            luSwap = __loadwordbytereverse(0, &luSwap);
            XMemCpy(lpcOut, &luSwap, 4);
            lpcOut += 4;

            XMemCpy(lpcOut, mppEntries[liEntry]->mpContent, luEntrySize);
            lpcOut += luEntrySize;
        }

        return luTotal;
    }

    // ========================================================================
    // GameTalkManager bodies (reconstructed from BURNOUT_X360_ARTIST.XEX).
    //
    // The manager is the process-wide GameTalk singleton (off_8303577C). It owns a
    // transport (IGameTalkProtocol) and a table of per-channel message handlers, and
    // it ferries serialized GameTalkMessages between the running game and the
    // external authoring tools. Layout (X360 offsets, pointers widened to x64):
    //   +0x00 vtable  +0x04 mpcName  +0x08 mpProtocol  +0x0C mppHandlers
    //   +0x10 miNumHandlers  +0x14 miMaxChannels   (X360 sizeof == 0x18 == 24)
    // ========================================================================

    namespace
    {
        // Shared keyword-message scratch buffer (X360 &unk_830358C8, a fixed file-scope
        // region: +0x00 total length, +0x04 key length, +0x08 key bytes, then the value
        // length + value bytes). The exact X360 capacity is not recovered; 256 bytes
        // comfortably covers the short "gametalk.config.*" / "initialize" handshakes
        // that are the only messages routed through SendKeywordMessage.
        const s32 KI_KEYWORD_SCRATCH_SIZE = 256;
        u8 sacKeywordScratch[KI_KEYWORD_SCRATCH_SIZE];
    }

    // The published singleton (X360 off_8303577C).
    GameTalkManager* GameTalkManager::spInstance = 0;
    // @ 0x82836CF8 -- return the process-wide singleton.
    GameTalkManager* GameTalkManager::GetInstance()
    {
        return spInstance;
    }

    // CgsGameTalk::GameTalk::Update @0x82837740 dispatches transport slot 3.
    void GameTalkManager::Update()
    {
        mpProtocol->Poll();
    }

    // @ 0x828392F8 -- construct the manager. Stores the transport, installs the
    // receive trampoline into it, allocates + zeroes the handler table, then (when the
    // transport is connected) emits the platform/version/initialize config handshake.
    GameTalkManager::GameTalkManager(void* lpOwner, s32 liMaxChannels, const char* lpcName)
        : mpcName(lpcName)
        , mpProtocol(static_cast<IGameTalkProtocol*>(lpOwner))
        , mppHandlers(0)
        , miNumHandlers(0)
        , miMaxChannels(liMaxChannels)
    {
        // Install the manager's receive trampoline into the transport (X360
        // `stw ReceiverCallback, 4(protocol)`).
        mpProtocol->mpfnMessageHandler = &GameTalkManager::ReceiverCallback;

        // Allocate the handler table (X360 Alloc(4 * maxChannels); widened to x64
        // pointer stride) and clear every slot.
        mppHandlers = static_cast<MessageHandlerEntry**>(
            EA::GameTalk::Alloc(liMaxChannels * static_cast<s32>(sizeof(MessageHandlerEntry*)), "GameTalkManager"));
        for (s32 liSlot = 0; liSlot < miMaxChannels; ++liSlot)
            mppHandlers[liSlot] = 0;

        // Only announce the config handshake once the transport reports connected.
        if (mpProtocol->IsConnected())
        {
            if (!mpcName)
                mpcName = "Game.Xenon";

            SendKeywordMessage("gametalk.config.platform", "xenon");
            SendKeywordMessage("gametalk.config.version", KAC_CONFIG_VERSION);
            SendKeywordMessage("initialize", mpcName);
        }
    }

    // The manager is package-allocated (its operator new is header-inline); the deleting-destructor slot
    // releases managers through GameTalk::Free.
    void GameTalkManager::operator delete(void* lpBlock)
    {
        EA::GameTalk::Free(lpBlock);
    }

    // @ 0x828384A0 -- restore the table and free the handler table.
    GameTalkManager::~GameTalkManager()
    {
        EA::GameTalk::Free(mppHandlers);
        mppHandlers = 0;
    }

    // @ 0x82839420 -- package-allocate + construct the singleton and publish it.
    void GameTalkManager::CreateInstance(void* lpOwner, s32 liMaxChannels, const char* lpcName)
    {
        spInstance = new GameTalkManager(lpOwner, liMaxChannels, lpcName);
    }

    // @ 0x82837770 -- serialize a [key][value] keyword message into the shared scratch
    // buffer (each field a big-endian u32 length prefix + bytes) and Send it. The
    // total length prefixes the buffer: total = keyLen + valueLen + 12 (three u32
    // prefixes).
    bool GameTalkManager::SendKeywordMessage(const char* lpcKey, const char* lpcValue)
    {
        const u32 luKeyLen   = static_cast<u32>(rw::core::stdc::StringLength(lpcKey));
        const u32 luValueLen = static_cast<u32>(rw::core::stdc::StringLength(lpcValue));
        const u32 luTotal    = luKeyLen + luValueLen + 12;

        u8* lpuOut = sacKeywordScratch;
        u32 luSwap;

        // [+0x00] total length (big-endian).
        luSwap = SwapBytes(luTotal);
        XMemCpy(lpuOut, &luSwap, 4);

        // [+0x04] key length (big-endian), [+0x08] key bytes.
        luSwap = SwapBytes(luKeyLen);
        XMemCpy(lpuOut + 4, &luSwap, 4);
        rw::core::stdc::StringnCopy(reinterpret_cast<char*>(lpuOut + 8), lpcKey, luKeyLen);

        // [after the key] value length (big-endian) + value bytes.
        u8* lpuValue = lpuOut + 8 + luKeyLen;
        luSwap = SwapBytes(luValueLen);
        XMemCpy(lpuValue, &luSwap, 4);
        rw::core::stdc::StringnCopy(reinterpret_cast<char*>(lpuValue + 4), lpcValue, luValueLen);

        return mpProtocol->Send(lpuOut, static_cast<s32>(luTotal));
    }

    // @ 0x82838508 -- serialize rMessage under lpcEndpoint and Send it over the
    // singleton's transport, freeing the scratch wire buffer afterwards.
    // The result is the transport's bool, returned without a second narrowing (ARTIST 0x82838574 `mr r30,r3`, no
    // clrlwi after Send), and the out buffer is not initialised (CreateBuffer writes it; no `stw 0` before the call).
    bool GameTalkManager::SendMessage(const char* lpcEndpoint, GameTalkMessage& rMessage)
    {
        bool lbResult = false;
        if (spInstance)
        {
            void* lpBuffer;
            const u32 luSize = rMessage.CreateBuffer(lpcEndpoint, &lpBuffer);
            lbResult = spInstance->mpProtocol->Send(lpBuffer, static_cast<s32>(luSize));

            CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Free(lpBuffer);
        }
        return lbResult;
    }

    // Pointer overload (GROWN for the heap-built-message send path); forwards.
    bool GameTalkManager::SendMessage(const char* lpcEndpoint, GameTalkMessage* lpMessage)
    {
        return SendMessage(lpcEndpoint, *lpMessage);
    }

    // @ 0x82838AA8 -- build a "Client Message" carrying an Add/RemoveChannelFilter key
    // for lpcChannelName and send it to the "GameTalkServer" endpoint. The message is a
    // stack temporary, constructed and destructed in place.
    bool GameTalkManager::SendServerChannel(const char* lpcChannelName, bool lbAdd)
    {
        const char* lpcFilterKey = lbAdd ? "AddChannelFilter" : "RemoveChannelFilter";

        GameTalkMessage lMessage("Client Message");
        lMessage.AddKeyContent(lpcFilterKey, 0, lpcChannelName,
                               rw::core::stdc::StringLength(lpcChannelName));
        return SendMessage("GameTalkServer", lMessage);
    }

    // @ 0x82838B70 -- register lpHandler against the named channel filter in the first
    // free handler slot, then announce the filter to the GameTalk server.
    bool GameTalkManager::RegisterMessageHandler(
        GameTalkManager* lpManager, MessageHandler lpHandler, const char* lpcChannel)
    {
        if (lpManager->miNumHandlers < lpManager->miMaxChannels)
        {
            for (s32 liSlot = 0; liSlot < lpManager->miMaxChannels; ++liSlot)
            {
                if (lpManager->mppHandlers[liSlot] == 0)
                {
                    lpManager->mppHandlers[liSlot] = new MessageHandlerEntry(lpcChannel, lpHandler);
                    ++lpManager->miNumHandlers;
                    break;
                }
            }
            return SendServerChannel(lpcChannel, true);
        }
        return false;
    }

    // @ 0x82836D08 -- hierarchical dotted-name channel match.
    // Difference left (76.3 / 74.2): ARTIST strength-reduces the compare loop on the PATTERN pointer (`mr r11,r31;
    // subf r9,r31,r30; lbzx r8,r9,r11`) where the XDK steps the channel; its three `return true` exits share one
    // `li r3,1` (0x82836DB8) and the final '.' test is an unsigned `cmplwi r11,0x2e` branch, not extsb + cntlzw.
    // Tried: operand order, pointer walks, an if / return tail, u8 casts of the channel byte (none changes it
    // without an unevidenced cast).
    bool GameTalkManager::IsMessageMatching(const char* lpcChannel, const char* lpcPattern)
    {
        const char* lpcPat = lpcPattern ? lpcPattern : "";
        if (EA::GameTalk::StrIEqual(lpcPat, ""))
            return true;  // an empty pattern matches every channel

        const s32 liChannelLen = rw::core::stdc::StringLength(lpcChannel);
        const s32 liPatternLen = rw::core::stdc::StringLength(lpcPat);
        if (liPatternLen > liChannelLen)
            return false;

        // Case-sensitive compare over the pattern length.
        for (s32 i = 0; i < liPatternLen; ++i)
        {
            if (lpcChannel[i] != lpcPat[i])
                return false;
        }

        // Exact match, or a dot-delimited prefix ("a.b" matches "a.b.c").
        if (liPatternLen == liChannelLen)
            return true;
        return lpcChannel[liPatternLen] == '.';
    }

    // @ 0x82838FF0 -- handle a "Server Message". On an "UpdateTargetName" key, adopt
    // the new instance name from the first entry's content, re-announce the config
    // version, then re-register every live channel filter with the server.
    // ARTIST leaves r3 untouched on the no-key path (it returns `this`), so the member returns nothing; the
    // loop bound is the singleton's miMaxChannels, re-read after each SendServerChannel (`lwz r11,0x577c(r29)`
    // at 0x82839064 / 0x82839094, then `lwz r10,0x14(r11)`), while the table is this->mppHandlers (0xC(r28)).
    void GameTalkManager::ConfigHandler(GameTalkMessage* lpMessage)
    {
        if (lpMessage->GetNumKeys())
        {
            if (EA::GameTalk::StrIEqual(lpMessage->GetKey(0), KAC_UPDATE_TARGET_NAME_KEY))
            {
                mpcName = static_cast<const char*>(lpMessage->GetContent(0));
                SendKeywordMessage("gametalk.config.version", KAC_CONFIG_VERSION);

                for (s32 liSlot = 0; liSlot < spInstance->miMaxChannels; ++liSlot)
                {
                    MessageHandlerEntry* lpEntry = mppHandlers[liSlot];
                    if (lpEntry)
                        SendServerChannel(lpEntry->mpcChannel, true);
                }
            }
        }
    }

    // @ 0x828390B8 -- route a decoded incoming message: hand a "Server Message" to the
    // config handler, then dispatch to every registered per-channel handler whose
    // filter matches the message channel (single-arg handler preferred, else the
    // context handler with the entry's context slot).
    // ARTIST reads the singleton pointer (0x8303577C) afresh at every use (0x828390CC, 0x828390F8, 0x82839100,
    // 0x82839118, 0x8283917C): the handlers it calls may replace it, so no local caches it. The function
    // returns nothing (r3 holds the last handler's result at the epilogue and is never set for the caller).
    void GameTalkManager::ReceiveMessage(GameTalkMessage* lpMessage)
    {
        if (!spInstance)
            return;

        if (IsMessageMatching(lpMessage->GetChannel(), KAC_SERVER_MESSAGE_CHANNEL))
            spInstance->ConfigHandler(lpMessage);

        for (s32 liSlot = 0; liSlot < spInstance->miMaxChannels; ++liSlot)
        {
            MessageHandlerEntry* lpEntry = spInstance->mppHandlers[liSlot];
            if (lpEntry)
            {
                if (IsMessageMatching(lpMessage->GetChannel(), lpEntry->mpcChannel))
                {
                    // The registered handlers are void-returning (the X360 Hex-Rays types
                    // them int-returning and captures r3, but the registered callbacks --
                    // e.g. AttribulatorGameTalkHandler -- take only the message and return
                    // nothing). Prefer the single-arg handler, else the context handler
                    // with the entry's context slot.
                    if (lpEntry->mpfnHandler)
                        lpEntry->mpfnHandler(lpMessage);
                    else if (lpEntry->mpfnContextHandler)
                        lpEntry->mpfnContextHandler(lpMessage, &lpEntry->mpContext);
                }
            }
        }
    }

    // The transport receive trampoline the manager installs on its protocol at
    // construction. lpacMessage is a raw run of wire records; each record opens with a
    // big-endian u32 payload length, so the step to the next record is that length plus
    // the four bytes of the prefix itself. Each record is decoded into a message, routed,
    // and released (dtor + the GameTalk package free -- Create package-allocates it, so
    // this is not an operator-delete). The routing call is made even when Create declined
    // the record and returned NULL, which is what the console does; only the release is
    // guarded. The record walk compares signed, so a length with the top bit set ends the
    // loop immediately rather than running away.
    void GameTalkManager::ReceiverCallback(const char* lpacMessage, u32 luLength)
    {
        const s32 liLength = static_cast<s32>(luLength);
        s32 liOffset = 0;

        while (liOffset < liLength)
        {
            const char* lpcRecord = lpacMessage + liOffset;

            u32 luSwap = 0;
            XMemCpy(&luSwap, lpcRecord, 4);
            const s32 liStep = static_cast<s32>(SwapBytes(luSwap)) + 4;

            GameTalkMessage* lpMessage = GameTalkMessage::Create(lpcRecord);
            ReceiveMessage(lpMessage);
            delete lpMessage;

            liOffset += liStep;
        }
    }
}
}

// FOLDED FROM GameTalk_wBT_01.cpp
// ============================================================================
// SDKs/EA/GameTalk/GameTalk_wBT_01.cpp
//
// EA::GameTalk::GameTalkManager::RegisterMessageHandler, the context-handler overload: the same
// first-free-slot registration as the plain overload, but the 16-byte entry keeps the handler in
// its context-handler word and the caller's context in its context slot (the plain handler word
// stays null, so ReceiveMessage dispatches the context handler with the slot's address). Its two
// callers register a director camera behaviour and the game module, each as its own context.
// ============================================================================

#include "SDKs/EA/GameTalk/GameTalk.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"   // CgsAttribSys::AttribSysMemoryManager
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // CgsAttribSys::AttribSysPackageAllocator
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT

namespace EA
{
namespace GameTalk
{
    // Register lpfnHandler / lpContext against the named channel filter in the first free handler
    // slot, then announce the filter to the GameTalk server. A full table registers nothing and
    // returns 0; a table with no free slot only re-announces the filter.
    bool GameTalkManager::RegisterMessageHandler(GameTalkManager* lpManager,
                                                 void (*lpfnHandler)(GameTalkMessage* lpMessage, void* lpContext),
                                                 const char* lpcChannel, void* lpContext)
    {
        if (lpManager->miNumHandlers >= lpManager->miMaxChannels)
            return false;

        if (lpManager->miMaxChannels > 0)
        {
            s32 liSlot = 0;
            while (lpManager->mppHandlers[liSlot])
            {
                ++liSlot;
                if (liSlot >= lpManager->miMaxChannels)
                    return SendServerChannel(lpcChannel, true);
            }

            MessageHandlerEntry* lpEntry = static_cast<MessageHandlerEntry*>(
                CgsAttribSys::AttribSysMemoryManager::GetGameTalkAllocator()->Malloc(
                    sizeof(MessageHandlerEntry), 0));
            if (lpEntry)
            {
                lpEntry->mpcChannel         = lpcChannel;
                lpEntry->mpfnContextHandler = lpfnHandler;
                lpEntry->mpContext          = lpContext;
                lpEntry->mpfnHandler        = 0;
            }

            lpManager->mppHandlers[liSlot] = lpEntry;
            ++lpManager->miNumHandlers;
        }

        return SendServerChannel(lpcChannel, true);
    }
}
}

