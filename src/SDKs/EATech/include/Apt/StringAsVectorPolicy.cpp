// ===========================================================================
// EATech Apt -- StringAsVectorPolicy::ReAlloc<T>: the two instantiations ARTIST holds.
//     StringAsVectorPolicy::ReAlloc<AptFileSavedInputState>   @ 0x82AEFC00
//     StringAsVectorPolicy::ReAlloc<AptSharedPtr<AptFile> >   @ 0x82AFD5E0
// The body is the template in StringAsVectorPolicy.h.
// ===========================================================================

#include "SDKs/EATech/include/Apt/StringAsVectorPolicy.h"

template AptFileSavedInputState* StringAsVectorPolicy::ReAlloc<AptFileSavedInputState>(
    const AptFileSavedInputState*, int32_t, int32_t);
template AptSharedPtr<AptFile>* StringAsVectorPolicy::ReAlloc<AptSharedPtr<AptFile> >(
    const AptSharedPtr<AptFile>*, int32_t, int32_t);
