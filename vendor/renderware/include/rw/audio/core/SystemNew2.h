#pragma once

// rw/audio/core/SystemNew2.h: the definition of System::New2<T> (declared in PlugIn.h), for the translation units that
// instantiate it themselves. Kept out of PlugIn.h on purpose: with the body visible every includer inlines its single
// call (PlugInRegistry::CreateInstance, Decoder / Voice / DecoderRegistry creation), where ARTIST calls the out-of-line
// New2<PlugInRegistry> 0x82B6C350 and its siblings; System.cpp holds those explicit instantiations.

#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

// New2<T> -- the templated allocate-and-default-construct helper. The X360 audio PDB lists instantiations in several
// objects (New2<Snd9::AemsStandardSamplePlayer> in the AEMS object), so the body is header-visible: ARTIST inlines it
// into the AEMS sample-player factory, which calls System::Alloc (0x82B6BE18) and the constructor out of line
// (0x82B72648). Behaviour, identical in every instantiation (New2<Decoder> @0x82B6C2D0, New2<PlugInRegistry>
// @0x82B6C350, New2<Voice> @0x82B6E140: where System.cpp inlines the allocator dispatch itself): size 0 -> sizeof(T);
// allocate through System::Alloc(size, name, align, allocator) (a null allocator selects the System's own); store the
// result through `outResult` both before and after construction, constructing only when non-null.
template <class T>
inline void System::New2(T **outResult, const char *name,
                         unsigned size, unsigned align,
                         EA::Allocator::ICoreAllocator *allocator)
{
    if (!size)
        size = sizeof(T);
    T *result = static_cast<T *>(Alloc(size, name, align, allocator));
    *outResult = result;
    if (result)
        *outResult = new (result) T;
}

} // namespace core
} // namespace audio
} // namespace rw
