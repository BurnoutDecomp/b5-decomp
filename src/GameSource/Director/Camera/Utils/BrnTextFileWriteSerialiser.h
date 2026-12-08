#ifndef GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_WRITE_SERIALISER_H
#define GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_WRITE_SERIALISER_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 (the vec3 leaf overload)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"   // Utils::VersionNumber / Utils::FOV (the inline leaves)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (the nesting-depth guard in Serialise<T>)

#include <cstdio>   // FILE / fprintf (the nested-block template writes its header line inline)
#include <cstring>  // strlen (FormatName)

// ============================================================================
// GameSource/Director/Camera/Utils/BrnTextFileWriteSerialiser.h
//
// BrnDirector::Camera::TextFileWriteSerialiser -- the text-file WRITE serialiser the camera
// tunings bank and the ICE playlists drive when saving a human-readable tunings file. Every
// leaf writes one "<formatted-name> : <value>\n" line; nested blocks write a "<formatted-name>\n"
// header line and indent their fields one level deeper (FormatName prefixes 4 underscores per
// level and turns spaces into underscores).
//
// Layout (console member order):
//     u32        muRecursionDepth;   // +0x00
//     std::FILE* mpFile;             // +0x04
//
// Bodies: the scalar leaf writers, FormatName and the nested-block template are inline below (DWARF
// defines them in the class body, Serialisation.h:689..:791); Construct / Destruct and the vec3 overload
// (ARTIST 0x822089C0, one out-of-line copy) are in BrnTextFileWriteSerialiser.cpp.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
namespace Camera
{

// The versioned-block tag and the FOV wrapper (definitions in CameraUtils.h).
namespace Utils { struct VersionNumber; struct FOV; }

class TextFileWriteSerialiser
{
public:
    // Fixed label-buffer length.
    static const s32 KI_CHARBUFFERLENGTH = 64;

    // Open `lpcFilename` for writing ("w") and reset the nesting depth. DWARF defines it in the class body
    // (Serialisation.h:634); ARTIST keeps no out-of-line copy and expands it into
    // BehaviourParameterBank::SaveParameters 0x822732D0 and DebugComponent::SavePlaylists 0x8225EAC8.
    void Construct(const char* lpcFilename)
    {
        mpFile           = std::fopen(lpcFilename, "w");
        muRecursionDepth = 0;
    }

    // Assert the nesting fully unwound, then close the file if it opened. DWARF defines it in the class body
    // (Serialisation.h:641); ARTIST expands it at both callers (0x8225EB1C / 0x8227331C) with the assert on
    // Serialisation.h line 643 (li r5, 0x283; message 0x82003DB8, file 0x82003D58).
    void Destruct()
    {
        CGS_ASSERT_AT(muRecursionDepth == 0, "muRecursionDepth == 0",
                      "..\\..\\..\\GameSource\\Director/Camera/Behaviours/Serialisation.h", 643);
        if (mpFile != 0)
            std::fclose(mpFile);
    }

    // ---- leaf writers: one "<formatted-name> : <value>\n" line each (no-op without a file) ----
    // DWARF defines them in the class body (Serialisation.h:689 f32, :702 s32, :715 u32, :728 VersionNumber,
    // :741 FOV, :754 bool), so they are header-inline; ARTIST expands them into every
    // Parameters::Serialise<TextFileWriteSerialiser> instance and keeps one out-of-line copy of the f32 leaf
    // (0x82208878).
    void Serialise(const char* lpcName, f32& lrfInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %f\n", lacBuffer, lrfInOut);
        }
    }

    void Serialise(const char* lpcName, s32& lriInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %d\n", lacBuffer, lriInOut);
        }
    }

    void Serialise(const char* lpcName, u32& lruInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %d\n", lacBuffer, static_cast<s32>(lruInOut));
        }
    }

    void Serialise(const char* lpcName, Utils::VersionNumber& lrInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %d\n", lacBuffer, static_cast<s32>(lrInOut.muVersion));
        }
    }

    void Serialise(const char* lpcName, Utils::FOV& lrInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %f\n", lacBuffer, lrInOut.mfFOV);
        }
    }

    void Serialise(const char* lpcName, bool& lrbInOut)
    {
        if (mpFile != 0)
        {
            // DWARF (_compile/BrnDirectorUnity.cpp, Serialisation.h:758..:759) lists `lacBuffer` and the int
            // `liTemp` for this leaf; ARTIST loads the flag before the FormatName call (0x82216164
            // `lbz r30, 0x30(r30)` ahead of 0x82216170), which is the order of these two declarations.
            char lacBuffer[KI_CHARBUFFERLENGTH];
            s32  liTemp = lrbInOut;
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s : %d\n", lacBuffer, liTemp);
        }
    }

    // The vec3 leaf: three lines, labelled "<name>: x" / ": y" / ": z".
    void Serialise(const char* lpcName, Vector3& lrValue);

    // The nested-block writer: the "<formatted-name>\n" header line, then T's own fields one
    // nesting level deeper. One shared body; the console emits it per T.
    template<class T>
    void Serialise(const char* lpcName, T& lrParams)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            FormatName(lacBuffer, lpcName);
            std::fprintf(mpFile, "%s\n", lacBuffer);
        }

        ++muRecursionDepth;
        // ARTIST bakes Serialisation.h's path and line 663 into every instantiation (li r5,0x297,
        // e.g. 0x82214D9C..0x82214DB4): DWARF places TextFileWriteSerialiser and this template in
        // Serialisation.h (Construct :634, Destruct :641, the leaf writers from :689).
        CGS_ASSERT_AT(muRecursionDepth < KI_MAX_RECURSION_DEPTH,
                      "muRecursionDepth < KI_MAX_RECURSION_DEPTH",
                      "..\\..\\..\\GameSource\\Director/Camera/Behaviours/Serialisation.h", 663);

        lrParams.Serialise(*this);

        --muRecursionDepth;
    }

private:
    // The per-field label builder: (4 * muRecursionDepth) leading '_' characters, then
    // lpcSource with every space replaced by '_', NUL-terminated. DWARF defines it in the class body
    // (Serialisation.h:791); ARTIST keeps one out-of-line copy, 0x821F6128.
    void FormatName(char* lpcDest, const char* lpcSource)
    {
        const u32 luNumPrefixChars = 4u * muRecursionDepth;
        const u32 luSourceLength = static_cast<u32>(strlen(lpcSource));
        const char lcReplacement = '_';

        u32 luLoop = 0;
        for (; luLoop < luNumPrefixChars; ++luLoop)
            lpcDest[luLoop] = lcReplacement;

        const u32 luFormattedLength = luSourceLength + luNumPrefixChars;
        for (; luLoop < luFormattedLength; ++luLoop)
        {
            const char lcChar = lpcSource[luLoop - luNumPrefixChars];
            if (lcChar == ' ')
                lpcDest[luLoop] = lcReplacement;
            else
                lpcDest[luLoop] = lcChar;
        }

        lpcDest[luLoop] = '\0';
    }

    // Nesting cap of the depth guard.
    static const u32 KI_MAX_RECURSION_DEPTH = 8u;

    u32        muRecursionDepth;   // +0x00 -- current nesting depth (indent = 4 * depth)
    std::FILE* mpFile;             // +0x04 -- the destination text file handle
};

} // namespace Camera
} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_WRITE_SERIALISER_H
