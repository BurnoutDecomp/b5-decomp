// The core library's allocators, global manager and debug formatter, one object in ARTIST: the functions of these files alternate in
// 0x82BBC118..0x82BBD3DC (rwcore_alloc.cpp 0x82BBC488, 0x82BBC680 and 0x82BBCA38, OSGlobalManager.cpp 0x82BBC878 and 0x82BBD228,
// ResourceAllocatorRegistry.cpp 0x82BBC490 and 0x82BBD1E0), and host::Open 0x82BBC508 reaches its two prefixes from the second one
// (addi r3, r30, -4 at 0x82BBC580), which the compiler does only behind another file's constants.
// The file name and the order of the includes are ours, the order after the addresses. OSGlobalManager.cpp stands right behind the
// hash functions: its texts share ARTIST's constants with the two FNV bases (0x82180F38..0x82180F68).
#include "debug/Formatter.cpp"
#include "../RwHash32String.cpp"
#include "../OSGlobalManager.cpp"
#include "../../rwcore_alloc.cpp"
#include "../ResourceAllocatorRegistry.cpp"
#include "debug/DebugCriticalSection.cpp"
#include "debug/host.cpp"
#include "../DefaultSystemAllocatorInitializer.cpp"
#include "debug/Manager.cpp"
