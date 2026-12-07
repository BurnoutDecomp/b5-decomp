// ============================================================================
// SDKs/Packages/Lion/Final/Allocator/iallocator.cpp
//
// Definition home of the Lion allocator interface EA::Allocator::IAllocator (declared in
// SDKs/Packages/Lion/Final/Allocator/include/allocator/iallocator.h).
//
// IAllocator has no out-of-line member: DWARF iallocator.h:183 declares its destructor
// protected and virtual with no concrete body, so it is defined inline in the header. ARTIST
// emits the deleting form (0x82277E80, the `vector deleting destructor' for the vtable
// off_8200FDB4) wherever the vtable is needed and inlines the destructor into the derived
// classes' own (BrnParticle::IInternalAllocator's 0x822898A0). Nothing is defined here.
// ============================================================================

#include "SDKs/Packages/Lion/Final/Allocator/include/allocator/iallocator.h"
