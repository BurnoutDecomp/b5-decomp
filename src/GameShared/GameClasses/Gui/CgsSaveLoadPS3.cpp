// Native Xenon SaveLoad implementation. This historical filename is retained
// because the workflow's TU attribution keyed the class to the PS3 source file: DecFIGS' DWARF for
// CgsSaveLoadPS3.cpp / .h is the PS3 thread implementation (sys_memory_container_t, worker threads, a
// SaveDataSystem), so it names only Construct / Prepare / Release / Update / SetMetadata / Load / LoadImageFiles
// / Autosave / Save / HandleOption / Bootup... as declarations and lists locals (lSaveInfo, lStrStream) of that
// other implementation. ARTIST's class lived in CgsSaveLoadX360.cpp (its assert path, every line number below);
// this file and CgsSaveLoadX360.cpp are its two halves, built together in the CgsGuiUnity unit (D1). Where a
// local below is not in DWARF's list, no DWARF block describes the X360 body and ARTIST is the evidence cited.
// ARTIST controls every path and the native layout in CgsSaveLoadX360.h.
#include "GameShared/GameClasses/Gui/CgsSaveLoadX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"
#include "SDKs/Realmc/RealmcGameInfo.h"
#include "SDKs/Realmc/RealmcSaveInfo.h"
#include "SDKs/Realmc/RealmcLoadEntryInfo.h"
#include "SDKs/Realmc/RealmcIfaceSaveCheckParams.h"
#include "SDKs/Realmc/RealmcTitleInfo.h"
#include <cstring>

// ARTIST 0x8305A6F8 (.bss): written by Prepare, read by Prepare and Release only. No DWARF names it (X360-only class).
// External linkage: Prepare reloads it after the member store at 0x82852148, which a file-scope static would not need.
EA::Allocator::ICoreAllocator* gpMemcardAllocator = 0;
// ARTIST's assert location string (the class lives in CgsSaveLoadX360.cpp there): one macro, each site records its line.
#define CGS_ARTIST_SAVELOAD_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsSaveLoadX360.cpp"

namespace CgsGui
{
// 8284C050
void SaveLoadSystem::Construct(MessageDisplay* pDisplay, CgsLanguage::LanguageManager* pLanguage,
    const char* title, const char* contentPath, const char* savePath,
    s32 types, s32 perType, u32 extraBytes)
{
    CGS_ASSERT_AT(pDisplay != 0, "lpMessageDisplay != NULL", CGS_ARTIST_SAVELOAD_FILE, 183);
    CGS_ASSERT_AT(pLanguage != 0, "lpLanguageManager != NULL", CGS_ARTIST_SAVELOAD_FILE, 184);
    ConvertAsciiToWideCharSafe(macwTitle, title, 32);
    mpacContentInfoFilePath = contentPath;
    mpacSaveFilePath = savePath;
    mpLanguageManager = pLanguage;
    mpMessageDisplay = pDisplay;
    mpMemcardInterface = 0;
    mpSystemUserProfile = 0;
    mMessageDisplayOptionFunc = 0;
    mpfnPendingUIClosed = 0;
    mpResultHandler = 0;
    miField210 = -1;
    miNumberOfMugshotTypes = types;
    miNumberOfMugshotsPerType = perType;
    miExtraFilesSizeBytes = extraBytes;
    mbField180 = true;
    mbSilentMode = false;
    mbField183 = false;
    mbAsyncOpState = 0;
    mbAutosaveIconVisible = false;
}

// 82851FC0: the callback is IGameInterface +4, allocator is the object +18C.
bool SaveLoadSystem::Prepare(CgsMemory::HeapMalloc* pHeap,
    CgsMemory::LinearMalloc* pLinear, SystemUserProfile* pProfile)
{
    CGS_ASSERT_AT(pHeap != 0, "lpHeapMalloc", CGS_ARTIST_SAVELOAD_FILE, 226);
    CGS_ASSERT_AT(pLinear != 0, "lpLinearMalloc", CGS_ARTIST_SAVELOAD_FILE, 227);
    CGS_ASSERT_AT(pProfile != 0, "lpSystemUserProfile", CGS_ARTIST_SAVELOAD_FILE, 228);
    mMemcardAllocator.SetHeap(pHeap);
    gpMemcardAllocator = &mMemcardAllocator;
    RealmcIface::MemcardInterface::CreateParams params;
    params.mpAllocator = &mMemcardAllocator;
    params.mpfnGetStr = &SaveLoadSystem::LocaleGetStrCallback;
    params.mpThreadParams = 0;
    mpSystemUserProfile = pProfile;
    RealmcIface::GameInfo gameInfo(macwTitle);
    mpMemcardInterface = RealmcIface::MemcardInterface::CreateInstance(&params, this, gameInfo);
    mpMemcardInterface->SetMonitor(1);
    mpMugshotBufferData = pLinear->Malloc(miExtraFilesSizeBytes *
        miNumberOfMugshotsPerType * miNumberOfMugshotTypes);
    CGS_ASSERT_AT(mpMugshotBufferData != 0, "mpMugshotBufferData", CGS_ARTIST_SAVELOAD_FILE, 247);
    HANDLE file = CreateFileA(mpacSaveFilePath, GENERIC_READ, FILE_SHARE_READ,
                             0, OPEN_EXISTING, 0, 0);
    XenonFileInputStream stream(file);
    if (file != INVALID_HANDLE_VALUE)
    {
        miContentInfoFileSize = stream.GetSize();
        mpContentInfoFileBuffer = gpMemcardAllocator->Alloc(miContentInfoFileSize, "", 0);
        stream.Read(mpContentInfoFileBuffer, miContentInfoFileSize);
        CloseHandle(file);
        return true;
    }
    miContentInfoFileSize = 0;
    mpContentInfoFileBuffer = 0;
    return true;
}

// 8284C158
bool SaveLoadSystem::Release()
{
    gpMemcardAllocator->Free(mpContentInfoFileBuffer, miContentInfoFileSize);
    miContentInfoFileSize = 0;
    mpContentInfoFileBuffer = 0;
    return true;
}

// 8284CB38 (folded `blr`): ProfileManager::Destruct calls it from GuiModule::Destruct 0x825077E0.
void SaveLoadSystem::Destruct() {}


// 8284C240: source 30/34 and destination 200/204 are one OpaqueBuffer.
void SaveLoadSystem::SetMetadata(const void* pMetadata, const void* pSaveInfo)
{
    const SaveLoadMetadata& metadata = *static_cast<const SaveLoadMetadata*>(pMetadata);
    const SaveInfo& info = *static_cast<const SaveInfo*>(pSaveInfo);
    ConvertAsciiToWideCharSafe(macwMetadataTitle, metadata.macTypename, 32);
    CgsCore::StrnCpy(macTitle, metadata.macFilename, 32);
    CgsCore::StrnCpy(macSaveInfoComment, info.macTitle, 32);
    CgsCore::StrnCpy(macSaveInfoDescription, info.macDescription, 256);
    mStoredData = metadata.mStoredData;
}

// 82859B70
void SaveLoadSystem::Load(SaveLoadTaskResultHandler* handler, const void* metadata)
{
    const char* options[2] = { maRealmemcardStringIDs[6] /* GENERAL_OPTION_YES */,
                               maRealmemcardStringIDs[7] /* GENERAL_OPTION_NO */ };
    SaveInfo lSaveInfo = { { 0 }, { 0 } };
    mpResultHandler = handler;
    SetMetadata(metadata, &lSaveInfo);
    mMessageDisplayOptionFunc = &SaveLoadSystem::LoadHandleConfirmLoad;
    mpMessageDisplay->ShowMessage(this, maMessages[2], options, 2);
}

// 828601D8
void SaveLoadSystem::Bootup(SaveLoadTaskResultHandler* handler, const void* metadata, bool autoLoad)
{
    mpResultHandler = handler;
    SaveInfo lSaveInfo = { { 0 }, { 0 } };
    SetMetadata(metadata, &lSaveInfo);
    mbAutoLoad = autoLoad;
    if (miField210 < 0)
    {
        const char* options[2] = { maOptions[0] /* SAVELOAD_SIGN_IN */,
                                   maRealmemcardStringIDs[4] /* SAVELOAD_CONTINUE_WITHOUT_SAVING */ };
        mMessageDisplayOptionFunc = &SaveLoadSystem::BootupHandleNotSignedInOption;
        mpMessageDisplay->ShowMessage(this, maRealmemcardStringIDs[23] /* SAVELOAD_NOT_SIGNED_IN */, options, 2);
    }
    else
    {
        WaitForUIClosed(&SaveLoadSystem::BootupShowAutosaveWarning);
    }
}

// 8285F268. The pre-boot path parks BootupStart/SignIn instead of writing.
void SaveLoadSystem::Save(SaveLoadTaskResultHandler* handler,
                         const SaveLoadMetadata& metadata, const SaveInfo& info)
{
    mpResultHandler = handler;
    SetMetadata(&metadata, &info);
    void (SaveLoadSystem::*continuation)() = static_cast<void (SaveLoadSystem::*)()>(&SaveLoadSystem::Save);
    if (!mbField183)
    {
        mbAutoLoad = false;
        // ARTIST uses the same 8-byte member pointer for the unused-option
        // BootupStart callback and for the zero-argument UI continuation.
        continuation = miField210 >= 0
            ? reinterpret_cast<void (SaveLoadSystem::*)()>(&SaveLoadSystem::BootupStart)
            : &SaveLoadSystem::SignIn;
    }
    WaitForUIClosed(continuation);
}

// 8284CA78
void SaveLoadSystem::ShowMessage(const char* message, u32 count, const char** options)
{
    mMessageDisplayOptionFunc = &SaveLoadSystem::HandleMemcardOption;
    mpMessageDisplay->ShowMessage(this, message, options, count);
}
// 8284CA18: reload the flag after the display callback, then invert it.
void SaveLoadSystem::ShowAutosaveIcon(bool visible)
{
    if (visible != mbAutosaveIconVisible)
    {
        mpMessageDisplay->ShowAutosaveIcon(visible);
        mbAutosaveIconVisible = !mbAutosaveIconVisible;
    }
}
// 8284C730
void SaveLoadSystem::HandleOption(u32 option)
{
    CGS_ASSERT_AT(mMessageDisplayOptionFunc != 0,
        "mpMessageDisplayOptionFunc != 0",
            "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsSaveLoadX360.cpp", 843 /* ARTIST 0x8284C760 */);

    mpMessageDisplay->HideMessage();
    void (SaveLoadSystem::*callback)(u32) = mMessageDisplayOptionFunc;
    mMessageDisplayOptionFunc = 0;
    (this->*callback)(option);
}
// 828599A0
void SaveLoadSystem::BootupShowAutosaveWarning()
{
    mpMessageDisplay->ShowAutosaveIcon(true);
    const char* options[1] = { maRealmemcardStringIDs[3] /* SAVELOAD_CONTINUE */ };
    mMessageDisplayOptionFunc = &SaveLoadSystem::BootupStart;
    mpMessageDisplay->ShowMessage(this, maMessages[0], options, 1);
}
// 8284C6D8
void SaveLoadSystem::HandleMemcardOption(u32 option)
{
    mpMemcardInterface->MessageDone(MessageChoiceForOptionIndex(option));
}
// 82855A60
void SaveLoadSystem::BootupStart(u32)
{
    mpMessageDisplay->ShowAutosaveIcon(false);
    if (mbAutoLoad == true)   // `cmplwi r11,1 ; bne` at 0x82855A8C
    {
        RealmcIface::LoadEntryInfo entries[2];
        RealmcIface::DataBuffer empty, data;
        data.mpData = mStoredData.mpData;
        data.muSize = mStoredData.miSize;
        RealmcIface::LoadEntryInfo lEntryInfo(macTitle, &empty, &data);
        entries[0] = lEntryInfo;
        entries[1] = CreateRealmcMugshotLoadEntryInfo();
        mpMemcardInterface->BootupCheck(CreateRealmcSaveInfo(), 2, entries, &RealmcIface::TitleInfo::Empty());
    }
    else
    {
        mpMemcardInterface->BootupCheck(CreateRealmcSaveInfo(), 0, 0, &RealmcIface::TitleInfo::Empty());
    }
    Update();
}
// 82855BC0. The native loop deliberately reuses the first image descriptor:
// there is no increment of r22 between its iterations at 82855D3C..82855D8C.
void SaveLoadSystem::Autosave(SaveLoadTaskResultHandler* handler,
    const SaveLoadMetadata& metadata, const SaveInfo& info, s32 count, const ImageFileInfo* images)
{
    CGS_ASSERT_STREAM_AT(AutosaveIsEnabled(), "SaveLoad: can't call Autosave while autosave is disabled",
                         CGS_ARTIST_SAVELOAD_FILE, 599);
    CGS_ASSERT_STREAM_AT(miField210 >= 0, "SaveLoad: user must be signed in before Autosave task can run",
                         CGS_ARTIST_SAVELOAD_FILE, 600);
    CGS_ASSERT_AT(count <= KI_MAX_IMAGE_FILES_PER_OPERATION,
                  "liNumberOfImageFiles <= KI_MAX_IMAGE_FILES_PER_OPERATION", CGS_ARTIST_SAVELOAD_FILE, 601);
    RealmcIface::LoadEntryInfo entries[2];
    mpResultHandler = handler;
    SetMetadata(&metadata, &info);
    // PS3 :878 tests the count before it takes the images.
    if (count > 0)
    {
        for (s32 i = 0; i < count; ++i)
        {
            CGS_ASSERT_AT(images->miSize == miExtraFilesSizeBytes,
                          "lpImageFile->miSize == miExtraFilesSizeBytes", CGS_ARTIST_SAVELOAD_FILE, 614);
            CgsCore::MemCpy(GetMugshotBufferFromImageId(images->miId), images->mpBuffer, miExtraFilesSizeBytes);
        }
    }
    RealmcIface::DataBuffer empty, data;
    data.mpData = mStoredData.mpData;
    data.muSize = mStoredData.miSize;
    RealmcIface::LoadEntryInfo lEntryInfo(macTitle, &empty, &data);
    entries[0] = lEntryInfo;
    entries[1] = CreateRealmcMugshotLoadEntryInfo();
    mpMemcardInterface->Save(CreateRealmcSaveInfo(), 2, entries, 1, &RealmcIface::TitleInfo::Empty());
    Update();
    ShowAutosaveIcon(true);
}

// 82855EC0
void SaveLoadSystem::LoadHandleConfirmLoad(u32 option)
{
    if (option == 1)
    {
        RealmcIface::LoadEntryInfo entries[2];
        RealmcIface::DataBuffer empty, data;
        data.mpData = mStoredData.mpData;
        data.muSize = mStoredData.miSize;
        RealmcIface::LoadEntryInfo lEntryInfo(macTitle, &empty, &data);
        entries[0] = lEntryInfo;
        entries[1] = CreateRealmcMugshotLoadEntryInfo();
        RealmcIface::EntryContentName name(macwMetadataTitle, macTitle,
            miExtraFilesSizeBytes * miNumberOfMugshotsPerType * miNumberOfMugshotTypes + mStoredData.miSize);
        mpMemcardInterface->Load(&name, 2, entries, 0, &RealmcIface::TitleInfo::Empty());
        Update();
    }
    else
    {
        mpResultHandler->HandleSaveLoadTaskResult(E_SAVELOADTASKRESULT_FAILURE);
    }
}
// 82856040
void SaveLoadSystem::Save()
{
    RealmcIface::LoadEntryInfo entries[2];
    mpMemcardInterface->SetAutosave(0, RealmcIface::SaveCheckParams(0, 0));
    RealmcIface::DataBuffer empty, data;
    data.mpData = mStoredData.mpData;
    data.muSize = mStoredData.miSize;
    // lEntryInfo is a named local, not an unnamed temporary: ARTIST passes its own address to operator=
    // (`addi r4,r1,0x110` at 0x828560D8) where a temporary would use the constructor's returned r3
    // (`mr r4,r3`), and keeps it in a slot apart from the mugshot temporary. No DWARF block covers this body.
    RealmcIface::LoadEntryInfo lEntryInfo(macTitle, &empty, &data);
    entries[0] = lEntryInfo;
    entries[1] = CreateRealmcMugshotLoadEntryInfo();
    // The interface and its vtable are read before the arguments: the SaveInfo / TitleInfo arguments are the
    // calls themselves (CreateRealmcSaveInfo, TitleInfo::Empty), as ARTIST's order shows (0x82856070..0x82856154).
    mpMemcardInterface->Save(CreateRealmcSaveInfo(), 2, entries, 0, &RealmcIface::TitleInfo::Empty());
    Update();
}

// 82859C30
void SaveLoadSystem::SaveDone(u32 result, u32, const char*)
{
    ShowAutosaveIcon(false);
    switch (result)
    {
    case 0:
    {
        // lpThis: the adjusted pointer is materialised once for the call and the handler read after it
        // (`addi r30,r31,-4` at 0x82859D04, `lwz r3,0x130(r30)`), as in BootupCheckDone and LoadDone.
        SaveLoadSystem* const lpThis = this;
        mbField180 = true;
        lpThis->EnableAutosave(-1);
        lpThis->mpResultHandler->HandleSaveLoadTaskResult(E_SAVELOADTASKRESULT_SUCCESS);
        break;
    }

    case 1:
    case 2:
    {
        const char* options[2] = { maOptions[1] /* SAVELOAD_RETRY */,
                                   maRealmemcardStringIDs[4] /* SAVELOAD_CONTINUE_WITHOUT_SAVING */ };
        mMessageDisplayOptionFunc = &SaveLoadSystem::SaveHandleRetry;
        mpMessageDisplay->ShowMessage(this, maMessages[1] /* SAVELOAD_RETRY_BOOT */, options, 2);
        break;
    }

    default:
        CGS_FAIL_AT("Should not get here", CGS_ARTIST_SAVELOAD_FILE, 956 /* ARTIST 0x82859C78 */);
        break;
    }
}
// Folded bodies in table820CF148, not synthesized defaults.
void SaveLoadSystem::SaveCheckDone(u32, u32, u32, u32, const int*, s32) {} // 8284CB38
s32 SaveLoadSystem::CheckLoadedData(u32, RealmcIface::LoadEntryInfo*) { return 0; } // ARTIST +0x24 receives count and entry array.
void SaveLoadSystem::Callback3C(u32, u32, const void*) {}               // 8284CB38
void SaveLoadSystem::SetActiveCardDone(u32, u32) {}                    // 8284CB38
void SaveLoadSystem::ClearEntries()                                  // 8284CB40
{
    CGS_FAIL_AT("ClearEntries called", CGS_ARTIST_SAVELOAD_FILE, 1239 /* ARTIST 0x8284CB54 */);
}
void SaveLoadSystem::LoadImageFiles(SaveLoadTaskResultHandler* /*lpResultHandler*/,
                                        const void* /*lpMetadata*/, s32 liNumberOfImageFiles,
                                        const ImageFileInfo* laImageFileInfo)
    {
        CGS_ASSERT_AT(liNumberOfImageFiles > 0, "liNumberOfImageFiles > 0", CGS_ARTIST_SAVELOAD_FILE, 790);
        CGS_ASSERT_AT(laImageFileInfo != 0, "lpImageFile != NULL", CGS_ARTIST_SAVELOAD_FILE, 791);

        // The X360 walks the array as `r31 = laImageFileInfo + 8` (@0x82852254) stepping by
        // `addi r31,r31,0x10` (@0x828522A4): 0x10 is the CONSOLE sizeof(CgsGui::ImageFileInfo)
        // with 4-byte pointers, so it must NOT be reproduced as a literal -- mpBuffer widens to
        // 8 bytes on the x64 host (24-byte record) and a baked 16-byte stride would desynchronise
        // after the first element. Index the typed array and read named members:
        //   lwz r11,-4(r31)  == record+0x04 == miSize    (compared to miExtraFilesSizeBytes)
        //   lwz r4,-8(r31)   == record+0x00 == miId      (-> GetMugshotBufferFromImageId)
        //   lwz r3,0(r31)    == record+0x08 == mpBuffer  (the XMemCpy DESTINATION)
        for (s32 liIndex = 0; liIndex < liNumberOfImageFiles; ++liIndex)
        {
            const ImageFileInfo& lrRecord = laImageFileInfo[liIndex];

            CGS_ASSERT_AT(lrRecord.miSize == miExtraFilesSizeBytes,
                          "lpImageFile[liIndex].miSize == miExtraFilesSizeBytes", CGS_ARTIST_SAVELOAD_FILE, 798);

            // lpSrc: ARTIST reloads the size and the destination after the GetMugshotBufferFromImageId call
            // (0x82852294 `lwz r5,0x21c(r29)`); a nested call argument hoists them above it. DWARF's
            // LoadImageFiles block (lSaveInfo, lStrStream) belongs to the PS3 thread version, not this body.
            void* lpSrc = GetMugshotBufferFromImageId(lrRecord.miId);
            CgsCore::MemCpy(lrRecord.mpBuffer, lpSrc, miExtraFilesSizeBytes);
        }

        // (***(this+0x130))(this+0x130, 0) -- the bound result handler's first vtable slot.
        // NOTE: the X360 only READS +0x130 here (`lwz r3,0x130(r29)` @0x828522B0); there is no
        // store to +0x130 anywhere in this body, which is why the r4 handler argument is
        // dropped. The binding is established by the preceding task starter -- Load
        // @0x82859B70 / Bootup (`stw r29,0x130(r31)` @0x82859BD4) -- which the same
        // ProfileManager drives with the same `this`, so the read resolves to that object.
        mpResultHandler
            ->HandleSaveLoadTaskResult(static_cast<ESaveLoadTaskResult>(0));
    }

u32 SaveLoadSystem::MessageChoiceForOptionIndex(u32 luOptionIndex)
    {
        switch (luOptionIndex)
        {
        case 0: return 1;
        case 1: return 2;
        case 2: return 3;
        case 3: return 4;
        default:
            CGS_FAIL_STREAM_AT("SaveLoad: unexpected option index: " << luOptionIndex,
                               CGS_ARTIST_SAVELOAD_H_FILE, 745);
            return 0;
        }
    }

void* SaveLoadSystem::GetMugshotBufferFromImageId(s32 liImageId)
    {
        const s32 liType  = liImageId / 1000;
        const s32 liTypeIndex = liImageId % 1000;

        CGS_ASSERT_AT(liType < miNumberOfMugshotTypes,
            "liType < miNumberOfMugshotTypes",
                CGS_ARTIST_SAVELOAD_FILE, 1153 /* ARTIST 0x8284C964 */);

        CGS_ASSERT_AT(liTypeIndex < miNumberOfMugshotsPerType,
            "liIndex < miNumberOfMugshotsPerType",
                CGS_ARTIST_SAVELOAD_FILE, 1154 /* ARTIST 0x8284C98C */);


        const s32 liIndex = miNumberOfMugshotsPerType * liType + liTypeIndex;
        CGS_ASSERT_AT(0 <= liIndex,
            "0 <= liIndex", CGS_ARTIST_SAVELOAD_FILE, 1160 /* ARTIST 0x8284C9BC */);
        CGS_ASSERT_AT(liIndex <= miNumberOfMugshotTypes * miNumberOfMugshotsPerType,
            "liIndex <= miNumberOfMugshotTypes * miNumberOfMugshotsPerType",
                CGS_ARTIST_SAVELOAD_FILE, 1161 /* ARTIST 0x8284C9EC */);


        return reinterpret_cast<u8*>(mpMugshotBufferData) + miExtraFilesSizeBytes * liIndex;
    }

// 8284C4E0. Defined after its callers, as DWARF has it (Autosave cpp:868, Save :1037, Load :1142, Update :1495): ARTIST calls it
// out of line from all four (0x82855B74, 0x82855E98, 0x82855FB0, 0x82856178).
void SaveLoadSystem::Update()
{
    if (mbAsyncOpState == 1 && !mOverlapped.IsOperationInProgress())
        mbAsyncOpState = 0;
    if (mpMemcardInterface)
        mpMemcardInterface->Update(0);
}
}
