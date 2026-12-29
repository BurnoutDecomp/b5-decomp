#pragma once
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Gui/CgsSaveLoad.h"
#include "GameShared/GameClasses/Gui/CgsImageFileInfo.h"
#include "GameShared/GameClasses/System/CgsXOverlapped.h"
#include "SDKs/Realmc/RealmcMemcardInterface.h"
#include "SDKs/Realmc/RealmcIGameInterface.h"
#include <coreallocator/icoreallocator_interface.h>
#include <xtl.h>

// ARTIST 0x820E2710: the assert path of the members this header defines inline (GetSize / Read lines 596 / 611 / 614,
// MessageChoiceForOptionIndex line 745, ...).
#define CGS_ARTIST_SAVELOAD_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsSaveLoadX360.h"

namespace CgsMemory { class HeapMalloc; class LinearMalloc; }
namespace CgsLanguage { class LanguageManager; }
namespace RealmcIface { class SaveCheckParams; class LoadEntryInfo; class DataBuffer; class SaveInfo; }
namespace CgsGui
{
class SystemUserProfile;
class XenonFileInputStream
{
public:
    // The size is read inside the constructor: ARTIST's Prepare stores mhFile (`stw r29,0x50(r1)`, 0x8285211C)
    // before the GetFileSize call and the size after it (0x8285212C); no DWARF covers this X360-only class.
    XenonFileInputStream(HANDLE hFile) : mhFile(hFile)
    {
        if (hFile != INVALID_HANDLE_VALUE)
            miSize = static_cast<s32>(GetFileSize(hFile, 0));
    }
    s32 GetSize() const;                         // 8284BD88
    s32 Read(void* lpBuffer, u32 luBytesToRead); // 8284BE28
private:
    HANDLE mhFile;
    s32 miSize;
};

// 820CE2E0: deleting destructor, aligned Alloc, plain Alloc, sized Free.
class MemcardAllocator : public EA::Allocator::ICoreAllocator
{
public:
    static const s32 KI_DEFAULT_ALIGNMENT = 4;
    // Header-inline: ARTIST holds no standalone ~MemcardAllocator; its deleting destructor 0x827DBC00 stores the
    // ICoreAllocator vtable itself (0x827DBC10..0x827DBC24) and conditionally deletes.
    // No destructor is written: ARTIST stores only the base table in SaveLoadSystem's deleting destructor (0x827DDF14).
    virtual void* Alloc(size_t, const char*, unsigned int); // 827DBB08
    virtual void* Alloc(size_t, const char*, unsigned int, unsigned int,
                        unsigned int = 0);                 // 827DBBB0
    virtual void Free(void*, size_t = 0);                  // 827DBBC8
    void SetHeap(CgsMemory::HeapMalloc* lpHeap) { mpHeap = lpHeap; }
private:
    CgsMemory::HeapMalloc* mpHeap; // +4; Prepare writes this at SaveLoad+190
};

// Native bases: OptionHandler at +0 (820CF18C), IGameInterface at +4
// (820CF148). SaveReady/LoadReady extend the primary table at +4/+8;
// they are not entries in the 17-slot Realmc interface.
class SaveLoadSystem : public MessageDisplay::OptionHandler,
                       public RealmcIface::IGameInterface
{
public:
    void Construct(MessageDisplay*, CgsLanguage::LanguageManager*, const char*,
                   const char*, const char*, s32, s32, u32);
    bool Prepare(CgsMemory::HeapMalloc*, CgsMemory::LinearMalloc*, SystemUserProfile*);
    bool Release();
    void Destruct();   // DWARF CgsSaveLoadPS3.h:432
    void Update();
    // Header-inline: DWARF CgsSaveLoadPS3.h:443 declares it inside the class; ARTIST keeps one out-of-line copy
    // (0x82473110, in BrnGuiHUDUnity) called from BootProfile::HandleProfileTaskResult.
    void SetSilentMode(bool bSilent)
    {
        if (mbSilentMode && !bSilent)
            mpMemcardInterface->SetMessageState(0, -1);

        if (!mbSilentMode && bSilent)
            mpMemcardInterface->SetMessageState(1, -1);

        mbSilentMode = bSilent;
    }
    void SetSignedInUserIndex(s32);
    s32 GetSignedInUserIndex() const { return miField210; }
    // DWARF CgsSaveLoadPS3.h:469 (header-inline; no ARTIST copy): ProfileManager::Autosave
    // 0x82513974 reads the +0x180 flag inline for its "mSaveLoadSystem.AutosaveIsEnabled()" assert.
    bool AutosaveIsEnabled() const { return mbField180; }
    // DecFIGS CgsSaveLoadPS3.h:455. ARTIST inlines the pending callback at 0x827E0F7C.
    void UIClosed()
    {
        if (mpfnPendingUIClosed != 0)
        {
            void (SaveLoadSystem::*lpfnUIClosedFunc)() = mpfnPendingUIClosed;
            mpfnPendingUIClosed = 0;
            (this->*lpfnUIClosedFunc)();
        }
    }
    void CopyImageToBuffer(const void*);
    void Load(SaveLoadTaskResultHandler*, const void*);
    void Bootup(SaveLoadTaskResultHandler*, const void*, bool);
    void Save();
    void Save(SaveLoadTaskResultHandler*, const SaveLoadMetadata&, const SaveInfo&);
    void Autosave(SaveLoadTaskResultHandler*, const SaveLoadMetadata&, const SaveInfo&,
                  s32, const ImageFileInfo*);
    void LoadImageFiles(SaveLoadTaskResultHandler*, const void*, s32, const ImageFileInfo*);
    void SetMetadata(const void*, const void*);
    virtual void ShowMessage(const char*, u32, const char**);
    virtual void ShowAutosaveIcon(bool);
    virtual void HandleOption(u32);
    virtual s32 SaveReady();
    virtual s32 LoadReady(s32, s32, s32, s32, RealmcIface::DataBuffer*);
    void BootupShowAutosaveWarning();
    static u32 MessageChoiceForOptionIndex(u32);
    void* GetMugshotBufferFromImageId(s32);
    static const char* LocaleGetStrCallback(u32);
    virtual void ClearMessage();
    void EnableAutosave(s32);
    RealmcIface::SaveCheckParams CreateRealmcSaveCheckParams();
    RealmcIface::SaveInfo CreateRealmcSaveInfo();
    RealmcIface::LoadEntryInfo CreateRealmcMugshotLoadEntryInfo();
    virtual void BootupCheckDone(u32);
    virtual void SaveCheckDone(u32, u32, u32, u32, const int*, s32);
    virtual void SaveDone(u32, u32, const char*);
    virtual s32 CheckLoadedData(u32, RealmcIface::LoadEntryInfo*);
    virtual void LoadDone(s32, s32, u32, void*);
    virtual void SetAutosaveDone(s32, s32, s32);
    virtual void CardRemoved();
    virtual void DeleteDone();
    virtual void ClearEntries();
    virtual void FindEntriesDone(u32, u32);
    virtual void FoundEntry(const void*);
    virtual void Callback3C(u32, u32, const void*);
    virtual void SetActiveCardDone(u32, u32);
    void SignIn();
    void SignInUIClosed();
    void WaitForUIClosed(void (SaveLoadSystem::*)());
    void HandleMemcardOption(u32);
    void BootupStart(u32);
    void LoadHandleConfirmLoad(u32);
    void BootupHandleRetryBootup(u32);
    void SaveHandleRetry(u32);
    void BootupHandleNotSignedInOption(u32);

private:
    // .data pointer tables ARTIST reads entry by entry (`lwz` off 0x82F3319C / 0x82F331A8 / 0x82F331B0): non-const
    // pointers, so the XDK reloads each use rather than folding the literal. Three separate objects: ARTIST
    // reaches element 0 of each with one `lwz` off the `lis` (0x828599A0, 0x828601F4) and the other elements
    // through an `addi` base (Load 0x82859C0C, BootupCheckDone 0x82859AC8), which a single array would not do.
    // PROVISIONAL NAMES (no DWARF/PS3/SDK name found for the two X360 tables; the PS3 sibling class names its
    // message and option tables maMessages / ma...Options): maMessages ARTIST 0x82F3319C, maOptions 0x82F331A8.
    static const char* maMessages[3];
    static const char* maOptions[2];
    static const char* maRealmemcardStringIDs[28];   // name from the assert text at 0x8284C1D4; ARTIST 0x82F331B0

    char macSaveInfoComment[32];                     // 008
    char macSaveInfoDescription[256];                // 028
    void (SaveLoadSystem::*mpfnPendingUIClosed)();    // 128
    SaveLoadTaskResultHandler* mpResultHandler;       // 130
    MessageDisplay* mpMessageDisplay;                // 134
    wchar_t macwTitle[32];                           // 138
    const char* mpacContentInfoFilePath;              // 178
    const char* mpacSaveFilePath;                     // 17C
    bool mbField180;                                 // 180 autosave enabled
    bool mbSilentMode;                               // 181
    bool mbAutoLoad;                                 // 182
    bool mbField183;                                 // 183 bootup checked
    RealmcIface::MemcardInterface* mpMemcardInterface;// 184
    CgsLanguage::LanguageManager* mpLanguageManager;  // 188
    MemcardAllocator mMemcardAllocator;              // 18C
    SystemUserProfile* mpSystemUserProfile;           // 194
    void (SaveLoadSystem::*mMessageDisplayOptionFunc)(u32); // 198
    wchar_t macwMetadataTitle[32];                    // 1A0
    char macTitle[32];                               // 1E0
    OpaqueBuffer mStoredData;                         // 200 {pointer,size}
    s32 miContentInfoFileSize;                        // 208
    void* mpContentInfoFileBuffer;                    // 20C
    s32 miField210;                                   // 210 user index
    s32 miNumberOfMugshotTypes;                       // 214
    s32 miNumberOfMugshotsPerType;                    // 218
    s32 miExtraFilesSizeBytes;                        // 21C
    void* mpMugshotBufferData;                        // 220
    u8 mbAsyncOpState;                               // 224
    CgsSystem::CgsXOverlapped mOverlapped;             // 228, 28 native bytes
    MESSAGEBOX_RESULT mMessageBoxResult;             // 244, 8 native bytes
    bool mbAutosaveIconVisible;                      // 24C
};
CGS_STATIC_ASSERT(sizeof(MemcardAllocator) == 8, "ARTIST MemcardAllocator size");
CGS_STATIC_ASSERT(sizeof(SaveLoadSystem) == 0x250, "ARTIST SaveLoadSystem extent");
}


namespace CgsGui {
    // X360 0x8284BD88.
    inline s32 XenonFileInputStream::GetSize() const
    {
        CGS_ASSERT_STREAM_AT(mhFile != INVALID_HANDLE_VALUE, "File open failed!", CGS_ARTIST_SAVELOAD_H_FILE, 596);
        return miSize;
    }

    // X360 0x8284BE28.
    inline s32 XenonFileInputStream::Read(void* lpBuffer, u32 luBytesToRead)
    {
        CGS_ASSERT_STREAM_AT(mhFile != INVALID_HANDLE_VALUE, "File open failed!", CGS_ARTIST_SAVELOAD_H_FILE, 611);

        DWORD luBytesRead = static_cast<DWORD>(luBytesToRead);
        // The BOOL is compared unsigned (`cmplwi r3,0` at 0x8284BEE4), hence `!= 0u`.
        CGS_ASSERT_STREAM_AT(::ReadFile(mhFile, lpBuffer, static_cast<DWORD>(luBytesToRead), &luBytesRead, 0) != 0u,
                             "File read failed!", CGS_ARTIST_SAVELOAD_H_FILE, 614);

        return static_cast<s32>(luBytesRead);
    }
}
