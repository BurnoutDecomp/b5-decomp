#ifndef GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_READ_SERIALISER_H
#define GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_READ_SERIALISER_H

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"

#include <cstdio>   // FILE / fscanf (the nested-block template reads its header line inline)

// ============================================================================
// GameSource/Director/Camera/Utils/BrnTextFileReadSerialiser.h
//
// BrnDirector::Camera::TextFileReadSerialiser -- the text-file READ serialiser the camera
// tunings bank and the ICE playlists drive when loading a human-readable tunings file
// ("d:\\camera.txt" / the playlist file). The read counterpart of TextFileWriteSerialiser:
// every leaf consumes one "<label> : <value>\n" line, ignoring the label (only the value is
// used; the walk order is what matches lines to fields).
//
// Layout: one word, the wrapped FILE* (every reader loads it as `*this`).
//
// The scalar readers and nested-block template are inline. BrnTextFileReadSerialiser.cpp
// owns construction, destruction, and the vector readers.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
namespace Camera
{

// The versioned-block tag and the FOV wrapper (definitions in CameraUtils.h).
namespace Utils { struct VersionNumber; struct FOV; }

class TextFileReadSerialiser
{
public:
    // Fixed label-buffer length.
    static const s32 KI_CHARBUFFERLENGTH = 64;

    // Open `lpcFilename` for reading ("r"). DWARF defines it in the class body (Serialisation.h:475); ARTIST keeps
    // no out-of-line copy and expands it into BehaviourParameterBank::LoadParameters and
    // DebugComponent::LoadPlaylists.
    void Construct(const char* lpcFilename)
    {
        mpFile = std::fopen(lpcFilename, "r");
    }

    // Close the file if it opened (DWARF Serialisation.h:481, a class-body member as well).
    void Destruct()
    {
        if (mpFile != 0)
            std::fclose(mpFile);
    }

    // ARTIST expands the scalar readers at their call sites. The
    // label is consumed from the file rather than compared to the field name.
    void Serialise(const char* /*lpcName*/, f32& lrfInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            std::fscanf(mpFile, "%s : %f\n", lacBuffer, &lrfInOut);
        }
    }

    void Serialise(const char* /*lpcName*/, u32& lruInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            std::fscanf(mpFile, "%s : %d\n", lacBuffer, &lruInOut);
        }
    }

    void Serialise(const char* /*lpcName*/, s32& lriInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            std::fscanf(mpFile, "%s : %d\n", lacBuffer, &lriInOut);
        }
    }

    // The flag is scanned as an int and stored as (value != 0). The console scans into an
    // uninitialised stack word (ARTIST 0x82232D78 `cntlzw` over it, no load of the flag first).
    void Serialise(const char* /*lpcName*/, bool& lrbInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            s32  liTemp;
            std::fscanf(mpFile, "%s : %d\n", lacBuffer, &liTemp);
            lrbInOut = (liTemp != 0);
        }
    }

    void Serialise(const char* /*lpcName*/, Utils::VersionNumber& lrInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            std::fscanf(mpFile, "%s : %d\n", lacBuffer, &lrInOut.muVersion);
        }
    }

    void Serialise(const char* /*lpcName*/, Utils::FOV& lrInOut)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];
            std::fscanf(mpFile, "%s : %f\n", lacBuffer, &lrInOut.mfFOV);
        }
    }

    // The vec3 leaf: builds "<name>: x" / ": y" / ": z" labels and hands each component to the
    // per-component reader below.
    void Serialise(const char* lpcName, Vector3& lrValue);

    // The per-component reader: one "<label> : <float>\n" line into the lane the reference names (ARTIST
    // 0x82213BA0 / 0x82213C30 / 0x82213CC0, one out-of-line copy per axis). The argument is a
    // rw::math::vpu::VecFloatRef<INDEX> passed by value, as DWARF's Serialise<VectorAxisX> shows.
    // Body + the three instances in the .cpp.
    template<rw::math::vpu::VectorAxis INDEX>
    void Serialise(const char* lpcName, rw::math::vpu::VecFloatRef<INDEX> lrInOut);

    // The nested-block reader: consume the section-header line the writer emitted, then read
    // T's own fields. One shared body; the console emits it per T.
    template<class T>
    void Serialise(const char* /*lpcName*/, T& lrParams)
    {
        if (mpFile != 0)
        {
            char lacBuffer[KI_CHARBUFFERLENGTH];   // the header token, read and discarded
            std::fscanf(mpFile, "%s\n", lacBuffer);
        }
        lrParams.Serialise(*this);
    }

private:
    std::FILE* mpFile;   // +0x00
};

} // namespace Camera
} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_CAMERA_UTILS_BRN_TEXT_FILE_READ_SERIALISER_H
