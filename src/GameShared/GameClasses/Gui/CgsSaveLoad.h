#pragma once

#include "types.hpp"
#include <cstddef>

#include "GameShared/GameClasses/Gui/CgsOpaqueBuffer.h"   // CgsGui::OpaqueBuffer (SaveLoadMetadata::mStoredData)
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT_STREAM_AT (the header-inline conversion's assert)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <string.h>                                        // strlen
#include <algorithm>                                       // std::find (ConvertWideCharToAsciiSafe's terminator search)

// The assert path of the header-inline ConvertAsciiToWideCharSafe: ARTIST's copy 0x8284BC98 loads this spelling.
#ifndef CGS_ARTIST_CGSSAVELOAD_H_FILE
#define CGS_ARTIST_CGSSAVELOAD_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsSaveLoad.h"
#endif

// CgsGui save/load shared declarations -- the wide-char-to-ASCII conversion helpers and
// the save/load vocabulary (task-result + content-image-file enums, the SaveInfo /
// SaveLoadMetadata records, and the MessageDisplay / ContentInformation interfaces).
// Declaration surface only; the out-of-line bodies live in their own TUs. Member set,
// enums and signatures from the DecFIGS DWARF (GameShared/GameClasses/Gui/CgsSaveLoad.h).
//
// This header is the declaration home for CgsGui::ConvertWideCharToAsciiSafe /
// WideCharIsAscii (CgsSaveLoad.h:272/:284/:305), which the CrashNav on-screen-keyboard
// listeners (BrnGui::CrashNav*KeyboardListener::KeyboardClosed) call to copy the keyboard
// result text into their fixed ASCII string buffers.

namespace CgsGui
{
    // CgsSaveLoad.h:44/:45/:50 -- save/load sizing constants.
    const u32 KI_KB_SIZE_BYTES                  = 1024;
    const u32 KI_FILE_BLOCK_SIZE_BYTES          = 65536;
    const s32 KI_MAX_IMAGE_FILES_PER_OPERATION  = 3;

    // CgsSaveLoad.h:55 -- the result reported back to a SaveLoadTaskResultHandler.
    enum ESaveLoadTaskResult
    {
        E_SAVELOADTASKRESULT_SUCCESS   = 0,
        E_SAVELOADTASKRESULT_FAILURE   = 1,
        E_SAVELOADTASKRESULT_CANCELLED = 2,
        E_SAVELOADTASKRESULT_MAX       = 3,
    };

    // CgsSaveLoad.h:63 -- the content-image-file slots (icon/picture/sound) of a
    // save-data or game-data container.
    enum ESaveLoadCif
    {
        E_SAVELOADCIF_SAVEDATA_START = 0,
        E_SAVELOADCIF_SAVEDATA_ICON0 = 0,
        E_SAVELOADCIF_SAVEDATA_ICON1 = 1,
        E_SAVELOADCIF_SAVEDATA_PIC1  = 2,
        E_SAVELOADCIF_SAVEDATA_SND0  = 3,
        E_SAVELOADCIF_SAVEDATA_COUNT = 4,
        E_SAVELOADCIF_GAMEDATA_START = 4,
        E_SAVELOADCIF_GAMEDATA_ICON0 = 4,
        E_SAVELOADCIF_GAMEDATA_ICON1 = 5,
        E_SAVELOADCIF_GAMEDATA_PIC1  = 6,
        E_SAVELOADCIF_GAMEDATA_SND0  = 7,
        E_SAVELOADCIF_GAMEDATA_COUNT = 4,
        E_SAVELOADCIF_COUNT          = 8,
    };

    // CgsSaveLoad.h:139 -- the callback interface the save/load system reports a finished
    // task to (success/failure/cancelled). DWARF: single virtual HandleSaveLoadTaskResult.
    class SaveLoadTaskResultHandler
    {
    public:
        virtual void HandleSaveLoadTaskResult(ESaveLoadTaskResult leResult) = 0;
    };

    // CgsSaveLoad.h:107/:117/:119/:121-:127 -- the on-screen message/icon display interface
    // the save/load system drives (yes/no prompts, no-space prompt, autosave icon). DWARF
    // vtable order: ShowMessage(0), ShowNoSpaceMessage(1), HideMessage(2), ShowAutosaveIcon(3).
    class MessageDisplay
    {
    public:
        // CgsSaveLoad.h:117 -- the option-choice callback a shown message routes the user's
        // selection through. DWARF: single virtual HandleOption(uint32_t).
        class OptionHandler
        {
        public:
            virtual void HandleOption(u32 luOption) = 0;
        };

        virtual void ShowMessage(OptionHandler* lpHandler, const char* lpcMessage,
                                 const char** lpacOptions, u32 luNumberOfOptions) = 0;
        virtual void ShowNoSpaceMessage(OptionHandler* lpHandler, const char* lpcMessage,
                                        u32 luRequiredKb, u32 luFreeKb) = 0;
        virtual void HideMessage() = 0;
        virtual void ShowAutosaveIcon(bool lbVisible) = 0;
    };

    // ADDITIVE GROW (BrnGuiProfile wave): the two save-description records this header's
    // banner already names. Shape + names from the DecFIGS DWARF (CgsSaveLoad.h:153/:170).
    // BrnGui::ProfileManager embeds one of each (X360 mSaveInfo @+267000 / mMetadata @+266944);
    // ProfileManager::Construct @0x824FEED0 fills the three strings and the save/autosave
    // starters publish the stored-data image through mStoredData (MakeOpaqueBuffer).

    // CgsSaveLoad.h:153 -- the user-facing description of one save.
    struct SaveInfo
    {
        static const usize TITLELENGTH_MAX       = 32;    // CgsSaveLoad.h:154 [DWARF names kept]
        static const usize DESCRIPTIONLENGTH_MAX = 256;   // CgsSaveLoad.h:155

        char macTitle[TITLELENGTH_MAX];              // CgsSaveLoad.h:157 (X360 +0x00)
        char macDescription[DESCRIPTIONLENGTH_MAX];  // CgsSaveLoad.h:158 (X360 +0x20)
    };

    // CgsSaveLoad.h:170 -- the container/type description of one save plus the raw image view.
    struct SaveLoadMetadata
    {
        static const s32 TYPENAMELENGTH_MAX = 32;    // CgsSaveLoad.h:171 [DWARF names kept]
        static const s32 FILENAMELENGTH_MAX = 16;    // CgsSaveLoad.h:172

        char         macTypename[TYPENAMELENGTH_MAX];  // CgsSaveLoad.h:174 (X360 +0x00)
        char         macFilename[FILENAMELENGTH_MAX];  // CgsSaveLoad.h:175 (X360 +0x20)
        OpaqueBuffer mStoredData;                      // CgsSaveLoad.h:177 (X360 +0x30: {ptr,size})
    };

    CGS_STATIC_ASSERT(sizeof(SaveLoadMetadata) == 0x38, "ARTIST metadata size");
    CGS_STATIC_ASSERT(offsetof(SaveLoadMetadata, mStoredData) == 0x30, "ARTIST metadata data pair");

    // CgsSaveLoad.h:189/:195-:212 -- the content-information-file provider the save/load
    // system inherits from so the memory-card layer can query/load its CIF blobs.
    // DWARF vtable order: IsSavingCif(0), GetCifFileType(1), GetCifFileName(2), LoadCifFile(3).
    class ContentInformationFileInterface
    {
    public:
        virtual bool        IsSavingCif(ESaveLoadCif leCif) = 0;
        virtual int         GetCifFileType(ESaveLoadCif leCif) = 0;
        virtual const char* GetCifFileName(ESaveLoadCif leCif) = 0;
        virtual bool        LoadCifFile(ESaveLoadCif leCif, void** lppData, s32* lpiSize) = 0;
    };

    // CgsSaveLoad.h:272 / :284 -- true when the wide character(s) are representable in one ASCII byte (below 0x100).
    // Header-inline in DWARF: no .cpp dump holds a body, and ARTIST expands both into ConvertWideCharToAsciiSafe
    // (0x824C0690..0x824C0698: `li r9,0x100`, the unsigned compare, then the terminator test per character).
    inline bool WideCharIsAscii(wchar_t c)
    {
        return c < 0x100;
    }

    inline bool WideCharIsAscii(const wchar_t* lpcString)
    {
        while (*lpcString != 0)
        {
            // ARTIST advances the pointer right after loading the character (0x824C066C addi r11,r11,2, before the compare).
            if (!WideCharIsAscii(*lpcString++))
            {
                return false;
            }
        }
        return true;
    }

    // CgsSaveLoad.h:305 -- copy the wide-character string lpcSource into the ASCII buffer lpcTarget (the on-screen-keyboard
    // listeners pass their fixed string buffer). Header-inline: ARTIST's copy 0x824C0590 asserts on this header's own
    // path at lines 307 and 308 (0x82068DC0). The terminator search is DWARF's std::find<const wchar_t*, wchar_t>
    // (_compile/BrnGuiUnity.cpp:6285), matched against the end of the liTargetSize window (0x824C05B0..0x824C05D0).
    inline void ConvertWideCharToAsciiSafe(char* lpcTarget, const wchar_t* lpcSource, size_t liTargetSize)
    {
        CGS_ASSERT_STREAM_AT(std::find(lpcSource, lpcSource + liTargetSize, L'\0') != lpcSource + liTargetSize, "source string is too long", CGS_ARTIST_CGSSAVELOAD_H_FILE, 307);
        CGS_ASSERT_STREAM_AT(WideCharIsAscii(lpcSource), "source string is not ascii", CGS_ARTIST_CGSSAVELOAD_H_FILE, 308);

        while (*lpcSource != 0)
        {
            *lpcTarget++ = static_cast<char>(*lpcSource++);
        }
        *lpcTarget = 0;
    }

    // CgsSaveLoad.h:326 -- the reverse of ConvertWideCharToAsciiSafe: copy the
    // null-terminated ASCII string lpacSource into the wide-character buffer lpwDest,
    // sign-extending each byte to a wide character. luMaxLen is the destination capacity;
    // the source length (excluding the terminator) must be strictly less than it.
    // Header-inline at its ARTIST home: the out-of-line copy 0x8284BC98 asserts on this header's own path and line 326
    // (the lowercase absolute spelling, ARTIST 0x82068DC0). Called by CgsGui::SaveLoadSystem::Construct / ::SetMetadata.
    // The length is measured by the inline strlen the XDK expands (ARTIST 0x8284BCB0..0x8284BCD0) and compared as an
    // unsigned 32-bit value.
    inline void ConvertAsciiToWideCharSafe(wchar_t* lpwDest, const char* lpacSource, size_t luMaxLen)
    {
        CGS_ASSERT_STREAM_AT(strlen(lpacSource) < luMaxLen, "source string is too long", CGS_ARTIST_CGSSAVELOAD_H_FILE, 326);

        while (*lpacSource != 0)
        {
            *lpwDest++ = *lpacSource++;
        }
        *lpwDest = 0;
    }
}
