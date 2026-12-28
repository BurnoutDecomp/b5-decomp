#pragma once

// Attrib::Gen::song — generated AttribSys class (a music-track attribute record: song
// name/artist/album, used by EaTraxHelper and MusicEffect). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::song::song @ 0x82697490
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as iceanim / surfacelist /
// debrisparams. The X360 build inlines the generated accessor / `using` API away, so the
// constructor is the only song function in the ledger (minimal X360-faithful recon). Derives from
// Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include <cstring>

namespace Attrib
{
namespace Gen
{
    class song : private Instance
    {
    public:
        explicit song(const RefSpec& lrRefSpec, void* lpOwner = 0);

        // DWARF song.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute, at the offsets ARTIST reads.
        struct _LayoutStruct
        {
            const char*  TrackName;                       // +0x00
            const char*  StreamName;                      // +0x04
            const char*  ArtistName;                      // +0x08
            const char*  AlbumName;                       // +0x0C
        };

        // The song's stream NAME, a const char* stored at +0x04 inside the 0x14-byte
        // data area. X360-attested by MusicEffect::UpdateParams @0x826FE5C8 --
        // 0x826FEC9C..0x826FECA8:
        //     lwz r11, var_13C(r1)   ; the song Instance's mpAttributeData
        //     lwz r3,  4(r11)        ; -> CgsSound::Playback::Name::MakeHash
        // (the generated accessor itself is inlined away on the console).
        const char* const& StreamName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StreamName; }

        // The three EA-Trax display strings, X360-attested by the three EaTraxHelper
        // accessors, each of which builds a song Instance from GetSongRefSpec and then
        // reads ONE word out of its attribute data:
        //     GetSongName   @0x826B0380 -> `lwz r31, 0(r11)`     +0x00
        //     GetArtistName @0x826B03D0 -> `lwz r31, 8(r11)`     +0x08
        //     GetAlbumName  @0x826B0420 -> `lwz r31, 0xC(r11)`   +0x0C
        // (r11 is the Instance's mpAttributeData in all three.) That places Stream's
        // +0x04 between Name and Artist, and the four together fill the first 16 bytes
        // of the 0x14-byte record.
        const char* const& TrackName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TrackName; }
        const char* const& ArtistName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ArtistName; }
        const char* const& AlbumName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AlbumName; }


    public:
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::song
    // (skipping the assert when the class is unset/0), then give the instance a
    // default data area (0x14 bytes) if it has none.
    inline song::song(const RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {
        static const u64 KU_SONG_CLASS = 0x858461ECF9654B4CULL; // ARTIST 0x826974BC
        if (GetClass() != KU_SONG_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SONG_CLASS, GetCollection());
        SetDefaultLayout(0x14u);
    }
}
}
