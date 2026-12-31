#pragma once

// Canonical RenderWare SDK home for the global C-API colour type RwRGBAReal
// (EARenderWare rwcore, rw/core/base/ostypes.h:846-857). Reconstructed from BURNOUT_X360_ARTIST.XEX
// with the public-header names locked from the DecFIGS DWARF
// (SDKs/EATech/include/cmn/rw/core/base/ostypes.h:846-857).
//
// This is the legacy RW3.x global C type (struct tag RwRGBARealTag + typedef), distinct
// from the RW4 rw::RGBA in rwcore_structs.h (that is a 4-byte packed integer
// colour; this is four floating-point channels, 16 bytes).
//
// RwReal is the RenderWare scalar (typedef float); modelled here as plain float so the
// header is self-contained and free of project primitives, matching the vendor convention
// used by rw/math/vpu/types.h.

// DecFIGS ostypes.h:119 `typedef uint32_t TargetPtr;` -- a pointer as the target stores it: the console's 32-bit address,
// what the rwptr helpers (rw/core/base/rwptr/ptrnative.h) convert to and from.
typedef unsigned int TargetPtr;

// rw/core/base/ostypes.h:845 -- floating-point RGBA colour (red/green/blue/alpha in [0,1]).
struct RwRGBARealTag
{
    float red;     // ostypes.h:846
    float green;   // ostypes.h:847
    float blue;    // ostypes.h:848
    float alpha;   // ostypes.h:849

    // ostypes.h:851 -- channel-wise equality.
    bool operator==(const RwRGBARealTag &other) const
    {
        return red == other.red && green == other.green && blue == other.blue && alpha == other.alpha;
    }
};

// ostypes.h:857
typedef RwRGBARealTag RwRGBAReal;

// DecFIGS rw/core/base/detail/hosttype.h:116 to :123 -- the eight-bit colour.
struct RwRGBATag
{
    unsigned char red;
    unsigned char green;
    unsigned char blue;
    unsigned char alpha;
};
typedef RwRGBATag RwRGBA;
