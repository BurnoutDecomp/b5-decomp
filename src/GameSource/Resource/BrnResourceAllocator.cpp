// ARTIST reached BrnResourceAllocator.h through a nested include here (see the header).
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_NESTED_INCLUDE
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include <cstring>
#include "GameSource/Resource/BrnMemoryMapData.h"  // gauMemoryMapImage
#include "ppmalloc/EAGeneralAllocator.h"   // the backing EA general allocator
#include "rw/rwcore_general_alloc.h"       // native embedded-heap allocator
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include <xtl.h>   // GlobalMemoryStatus (PrintConsoleMemory / GetAvailableMemory)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Resource/BrnResourceAllocator.cpp"
namespace BrnResource
{
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_FILE "..\\..\\..\\GameSource\\Resource/BrnResourceAllocator.h"
    // The memory-map image: initialised data at ARTIST 0x82F2A788 (7,900 B; declared in BrnMemoryMapData.h).
    // These are the image words as linked, read from the ARTIST image 0x82F2A788..0x82F2C663.
    u32 gauMemoryMapImage[1975] =
    {
        0x00000000, 0x00000000, 0x00000010, 0x0000001B, 0x00000001, 0x00000007, 0x00000008, 0x00000004,
        0x00000004, 0x00000040, 0x00000580, 0x000017A4, 0x00001800, 0x000019DC, 0x00001BFC, 0x00001D6C,
        0x526F6F74, 0x2042616E, 0x6B000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0xFFFFFFFF, 0x00000000, 0x07000000, 0x00000000, 0x0CB00000, 0x00000000, 0x00000000, 0x00000380,
        0x00000001, 0x00000658, 0x00000001, 0x00000001, 0x00010000, 0x4F70656E, 0x576F726C, 0x64000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000001, 0x02380000,
        0x00000000, 0x05620000, 0x00000000, 0x00000000, 0x0000011C, 0x00000001, 0x000002B1, 0x00000001,
        0x00000001, 0x00010000, 0x50687973, 0x69637300, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000002, 0x00B60000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x0000005B, 0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000, 0x43617273,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000003, 0x00600000, 0x00000000, 0x05580000, 0x00000000, 0x00000000, 0x00000060, 0x00000001,
        0x000002AC, 0x00000001, 0x00000001, 0x00010000, 0x536F756E, 0x64000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x015A0000, 0x00000000,
        0x00020000, 0x00000000, 0x00000000, 0x000000AD, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
        0x00010000, 0x47554900, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000005, 0x008E0000, 0x00000000, 0x01180000, 0x00000000, 0x00000000,
        0x00000238, 0x00000001, 0x0000008C, 0x00000001, 0x00000001, 0x00010000, 0x47616D65, 0x44617461,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000006,
        0x006A0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000035, 0x00000001, 0x00000000,
        0x00000001, 0x00000001, 0x00010000, 0x4D697363, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000008, 0x00400000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000080, 0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000,
        0x41747472, 0x69625379, 0x73000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x0000000A, 0x00140000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000050,
        0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000, 0x4E657477, 0x6F726B00, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000001A, 0x00780000,
        0x00000000, 0x00200000, 0x00000000, 0x00000000, 0x00000078, 0x00000001, 0x00000010, 0x00000001,
        0x00000001, 0x00010000, 0x43616D65, 0x72617300, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x0000001D, 0x00080000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000080, 0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000, 0x56465800,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000021, 0x003E0000, 0x00000000, 0x007A0000, 0x00000000, 0x00000000, 0x0000001F, 0x00000001,
        0x0000003D, 0x00000001, 0x00000001, 0x00010000, 0x476C6F62, 0x616C2054, 0x65787475, 0x72657300,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000023, 0x00200000, 0x00000000,
        0x00380000, 0x00000000, 0x00000000, 0x00000010, 0x00000001, 0x0000001C, 0x00000001, 0x00000001,
        0x00010000, 0x5265706C, 0x61797300, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x0000002F, 0x00200000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000010, 0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000, 0x506C6179, 0x65722050,
        0x68797369, 0x63730000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000002, 0x00000032,
        0x000C0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000008, 0x00000001, 0x00000000,
        0x00000001, 0x00000001, 0x00010000, 0x4D617373, 0x69766500, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000003E, 0x00020000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000001, 0x00000001, 0x00010000,
        0x00000000, 0xFFFFFFFF, 0x00000000, 0x466F6E74, 0x73000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000040, 0x00000000, 0x000192B0, 0x00000010,
        0x00200000, 0x00001000, 0x00000000, 0x00000001, 0x00000020, 0x00000020, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000007, 0x00000005, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000001, 0x50687973, 0x69637300,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x0000012C,
        0x00000000, 0x000F0000, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x0000012C,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x0000000B, 0x00000002, 0x00000000, 0x00000000, 0xFFFFFFFF,
        0x00000002, 0x4F70656E, 0x576F726C, 0x64506879, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000003, 0x000003E8, 0x00000000, 0x01740000, 0x00000010, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x000003E8, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000000C, 0x00000001,
        0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000005, 0x47616D65, 0x44617461, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x000001F4, 0x00000000, 0x006872C0,
        0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x000001F4, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x0000000F, 0x00000006, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000006, 0x536F756E,
        0x64000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003,
        0x00000400, 0x00000000, 0x0108E800, 0x00000040, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000400, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000010, 0x00000004, 0x00000000, 0x00000000,
        0xFFFFFFFF, 0x00000007, 0x41747472, 0x69625379, 0x73506F6F, 0x6C000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000003, 0x00000064, 0x00000000, 0x00039800, 0x00000010, 0x00000000,
        0x00000001, 0x00000000, 0x00000001, 0x00000064, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000011,
        0x0000000A, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000008, 0x4775695F, 0x50657273, 0x69737465,
        0x6E745F41, 0x70745F50, 0x6F6F6C00, 0x00000000, 0x00000000, 0x00000003, 0x000000B4, 0x00000000,
        0x00369AF0, 0x00000010, 0x00820000, 0x00001000, 0x00000000, 0x00000001, 0x000000B4, 0x00000040,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000012, 0x00000005, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000009,
        0x4170745F, 0x53747265, 0x616D696E, 0x675F4461, 0x74610000, 0x00000000, 0x00000000, 0x00000000,
        0x00000003, 0x00000080, 0x00000000, 0x000917C0, 0x00000010, 0x00400000, 0x00001000, 0x00000000,
        0x00000001, 0x00000080, 0x00000030, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000001C, 0x00000005, 0x00000000,
        0x00000000, 0xFFFFFFFF, 0x0000000A, 0x476C6F62, 0x616C2054, 0x65787475, 0x72657300, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x000001F4, 0x00000000, 0x001E3C00, 0x00000010,
        0x00380000, 0x00001000, 0x00000000, 0x00000001, 0x000001F4, 0x000001F4, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000024, 0x00000023, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000003, 0x4F70656E, 0x576F726C,
        0x64477200, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00002134,
        0x00000000, 0x009BE000, 0x00000010, 0x05620000, 0x00001000, 0x00000000, 0x00000001, 0x00002134,
        0x00001770, 0x00000000, 0x00000001, 0x0000000A, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x0000000D, 0x00000001, 0x00000000, 0x00000000, 0xFFFFFFFF,
        0x0000000B, 0x4775695F, 0x4C616E67, 0x5F46736D, 0x5F446174, 0x615F506F, 0x6F6C0000, 0x00000000,
        0x00000000, 0x00000003, 0x00000040, 0x00000000, 0x0007CEC0, 0x00000010, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000040, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000025, 0x00000005,
        0x00000000, 0x00000000, 0xFFFFFFFF, 0x0000000C, 0x4775695F, 0x5361745F, 0x4E61765F, 0x54657874,
        0x75726573, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000100, 0x00000000, 0x000043C0,
        0x00000010, 0x00360000, 0x00001000, 0x00000000, 0x00000001, 0x00000040, 0x00000080, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000027, 0x00000005, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x0000000D, 0x56465820,
        0x506F6F6C, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003,
        0x00000078, 0x00000000, 0x00057800, 0x00000010, 0x00380000, 0x00001000, 0x00000000, 0x00000001,
        0x00000078, 0x0000004B, 0x00000000, 0x00000001, 0x0000000A, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000028, 0x00000021, 0x00000000, 0x00000000,
        0xFFFFFFFF, 0x0000000E, 0x49434520, 0x506F6F6C, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000003, 0x00000096, 0x00000000, 0x00029230, 0x00000010, 0x00000000,
        0x00000001, 0x00000000, 0x00000001, 0x00000096, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000002B,
        0x0000001D, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000010, 0x456E7669, 0x726F6E6D, 0x656E7400,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000064, 0x00000000,
        0x0007A800, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000064, 0x00000000,
        0x00000000, 0x00000001, 0x0000000A, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x0000002E, 0x00000001, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000011,
        0x43617230, 0x20506879, 0x73696373, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000003, 0x00000005, 0x00000000, 0x00017C00, 0x00000010, 0x00000000, 0x00000001, 0x00000000,
        0x00000001, 0x00000005, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000033, 0x00000032, 0x00000000,
        0x00000000, 0xFFFFFFFF, 0x00000012, 0x43617231, 0x20506879, 0x73696373, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000005, 0x00000000, 0x00017C00, 0x00000010,
        0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000005, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000034, 0x00000032, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000013, 0x43617232, 0x20506879,
        0x73696373, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000005,
        0x00000000, 0x00017C00, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000005,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000035, 0x00000032, 0x00000000, 0x00000000, 0xFFFFFFFF,
        0x00000014, 0x43617233, 0x20506879, 0x73696373, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000003, 0x00000005, 0x00000000, 0x00017C00, 0x00000010, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000005, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000036, 0x00000032,
        0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000015, 0x43617234, 0x20506879, 0x73696373, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000005, 0x00000000, 0x00017C00,
        0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000005, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000037, 0x00000032, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000016, 0x43617235,
        0x20506879, 0x73696373, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003,
        0x00000005, 0x00000000, 0x00017C00, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000005, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000038, 0x00000032, 0x00000000, 0x00000000,
        0xFFFFFFFF, 0x00000017, 0x43617236, 0x20506879, 0x73696373, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000003, 0x00000005, 0x00000000, 0x00017C00, 0x00000010, 0x00000000,
        0x00000001, 0x00000000, 0x00000001, 0x00000005, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000039,
        0x00000032, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000018, 0x43617237, 0x20506879, 0x73696373,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000005, 0x00000000,
        0x00017C00, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000005, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x0000003A, 0x00000032, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000019,
        0x43617253, 0x68617265, 0x64506F6F, 0x6C000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000003, 0x00000064, 0x00000000, 0x00009C00, 0x00000010, 0x00440000, 0x00001000, 0x00000000,
        0x00000001, 0x00000064, 0x00000064, 0x00000000, 0x00000001, 0x0000000A, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000003B, 0x00000003, 0x00000000,
        0x00000000, 0xFFFFFFFF, 0x00000004, 0x43617250, 0x6F6F6C00, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00000DAC, 0x00000000, 0x00200000, 0x00000010,
        0x02980000, 0x00001000, 0x00000000, 0x00000001, 0x00000DAC, 0x00000DAC, 0x00000000, 0x00000002,
        0x0000000A, 0x00000019, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x0000000E, 0x00000003, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x0000000F, 0x54726166, 0x66696300,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000003, 0x00001388,
        0x00000000, 0x00217800, 0x00000010, 0x027C0000, 0x00001000, 0x00000000, 0x00000001, 0x00001388,
        0x00001388, 0x00000000, 0x00000002, 0x0000000A, 0x00000019, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x0000002D, 0x00000003, 0x00000000, 0x00000000, 0xFFFFFFFF,
        0x0000001A, 0x46726565, 0x6275726E, 0x20436861, 0x6C6C656E, 0x67657300, 0x00000000, 0x00000000,
        0x00000000, 0x00000003, 0x00000014, 0x00000000, 0x0003F000, 0x00000010, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000014, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000040, 0x0000001A,
        0x00000000, 0x00000000, 0x00000000, 0x00000006, 0x49636500, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000022, 0x0000001D, 0x00040000, 0x00000010,
        0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000000, 0x00000000, 0x00000004, 0x41747472, 0x69625379, 0x734C696E, 0x416C6C6F, 0x63000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000016, 0x0000000A, 0x00000000, 0x00044000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x42656861, 0x76696F75, 0x72730000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000001E, 0x0000001D, 0x00000000, 0x00010000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x4775695F, 0x53746174, 0x655F416C,
        0x6C6F6361, 0x746F7200, 0x00000000, 0x00000000, 0x00000000, 0x0000002C, 0x00000005, 0x00000000,
        0x000F0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x5265706C, 0x61797320,
        0x416C6C6F, 0x6361746F, 0x72000000, 0x00000000, 0x00000000, 0x00000000, 0x00000030, 0x0000002F,
        0x00000000, 0x00200000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x53502041,
        0x6C6C6F63, 0x61746F72, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000003D,
        0x00000002, 0x00000000, 0x00419000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004,
        0x4D756773, 0x686F7473, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000041, 0x00000005, 0x00000000, 0x00100000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000004, 0x464C4150, 0x545F416C, 0x6C6F6361, 0x746F7200, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000042, 0x00000005, 0x00000000, 0x000E1000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000004, 0x41747472, 0x53797348, 0x65617000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000013, 0x0000000A, 0x00000000, 0x00094000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000004, 0x47616D65, 0x54616C6B, 0x416C6C6F, 0x63000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000014, 0x0000000A, 0x00000000, 0x00024000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x45415374, 0x6C000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000015, 0x0000000A, 0x00000000, 0x00004000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x4E657477, 0x6F726B20, 0x4D656D6F,
        0x72790000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000001B, 0x0000001A, 0x00000000,
        0x006F0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x4170745F, 0x48656170,
        0x5F416C6C, 0x6F636174, 0x6F720000, 0x00000000, 0x00000000, 0x00000000, 0x00000020, 0x00000005,
        0x00000000, 0x000D0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004, 0x4775695F,
        0x46534D5F, 0x4C616E67, 0x5F416C6C, 0x6F630000, 0x00000000, 0x00000000, 0x00000000, 0x00000026,
        0x00000005, 0x00000000, 0x00080000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004,
        0x56465820, 0x48656170, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000029, 0x00000021, 0x00000000, 0x00340000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000004, 0x4D617373, 0x69766520, 0x48656170, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x0000003F, 0x0000003E, 0x00000000, 0x00020000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000002, 0x50687973, 0x69637341, 0x6C6C6F63, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000017, 0x00000002, 0x003ED800, 0x00000010, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000000,
        0x00000002, 0x4E657477, 0x6F726B20, 0x496D6167, 0x6520416C, 0x6C6F6361, 0x746F7200, 0x00000000,
        0x00000000, 0x0000002A, 0x0000001A, 0x00040000, 0x00000010, 0x00000000, 0x00000001, 0x00200000,
        0x00000080, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00000002,
        0x5363656E, 0x65204D61, 0x6E616765, 0x72000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000031, 0x00000002, 0x0017A800, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00000002, 0x56465820,
        0x47726170, 0x68696373, 0x20416C6C, 0x6F636174, 0x6F720000, 0x00000000, 0x00000000, 0x0000003C,
        0x00000021, 0x0003C000, 0x00000010, 0x00000000, 0x00000001, 0x00400000, 0x00000080, 0x00000000,
        0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00000003, 0x506C6179, 0x6261636B,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000009, 0x00000004,
        0x0013BC00, 0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00000003, 0x52776163, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000018, 0x00000004, 0x0035C000,
        0x00000010, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000,
        0x00000001, 0x00000000, 0x00000000, 0x00000003, 0x4C6F6769, 0x63000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000019, 0x00000004, 0x0003BC00, 0x00000010,
        0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
        0x00000000, 0x00000000, 0x00000003, 0x32442049, 0x6D6D6564, 0x69617465, 0x20486561, 0x70000000,
        0x00000000, 0x00000000, 0x00000000, 0x0000001F, 0x00000008, 0x003FC000, 0x00000010, 0x00000000,
        0x00000001, 0x00000000, 0x00001000, 0x00000000, 0x00000001, 0x00000000, 0x00000001,
    };

    // Native startup wrappers. ARTIST mRuntimeAllocator is 82F2C854 and
    // mEmbeddedTextureAllocator is 82F2C870; ConstructChildAllocators supplies
    // their backing allocators. Static zero initialization is not backing memory.
    HeapResourceAllocator Allocators::mRuntimeAllocator;
    LinearResourceAllocator Allocators::mEmbeddedTextureAllocator;
    LinearResourceAllocator Allocators::mGlobalResourceAllocator;

    LinearResourceAllocator* GetGlobalResourceAllocator()
    {
        return &Allocators::mGlobalResourceAllocator;
    }

    // ARTIST82666E48/50/68: Runtime backing allocator, name and print level.
    void HeapResourceAllocator::Construct(rw::core::GeneralResourceAllocator* lpAllocator,
                                          const char* lpcName, s32 liPrintLevel)
    {
        mpGeneralAllocator = lpAllocator;
        mpcName = lpcName;
        miPrintLevel = liPrintLevel;
    }

    // DWARF BrnResourceAllocator.cpp:1025 (_compile/BrnResourceUnity.cpp lists lExtendedDescriptor :1028 and lMemory
    // :1031, with IResourceAllocator::Allocate and the descriptor's destructor as its inlined calls). The parent
    // allocator carves the memory, ClearResource clears it and the general allocator is built over it.
    void HeapResourceAllocator::Construct(rw::IResourceAllocator* lpParentAllocator,
                                          const rw::ResourceDescriptor& lDescriptor,
                                          const char* lpcName, s32 liPrintLevel)
    {
        rw::ResourceDescriptor lExtendedDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(lDescriptor);
        rw::Resource lMemory = lpParentAllocator->Allocate(lExtendedDescriptor, 0);
        ClearResource(lMemory, lExtendedDescriptor);
        Construct(rw::core::GeneralResourceAllocator::Initialize(lMemory, lDescriptor), lpcName, liPrintLevel);
    }

    HeapResourceAllocator* GetRuntimeAllocator()
    {
        return &Allocators::mRuntimeAllocator;
    }

    LinearResourceAllocator* GetEmbeddedTextureAllocator()
    {
        return &Allocators::mEmbeddedTextureAllocator;
    }

    rw::core::GeneralResourceAllocator* Allocators::mpInternalDebugAllocator = 0;
    rw::core::GeneralResourceAllocator* Allocators::mpInternalGlobalSystemAllocator = 0;
    rw::LinearResourceAllocator* Allocators::mpInternalResourceAllocator = 0;
    DefaultLinearAllocator Allocators::mInitialDefaultAllocator;
    HeapResourceAllocator Allocators::mGlobalSystemAllocator;
    HeapResourceAllocator Allocators::mGlobalDebugAllocator;
    rw::Resource Allocators::mGlobalSystemMemory;
    rw::ResourceDescriptor Allocators::mGlobalSystemMemoryDescriptor;
    rw::Resource Allocators::mGlobalDebugMemory;
    rw::ResourceDescriptor Allocators::mGlobalDebugMemoryDescriptor;
    rw::Resource Allocators::mGlobalResourceMemory;
    rw::ResourceDescriptor Allocators::mGlobalResourceMemoryDescriptor;

    // Never written by the game (the flag sits in initialised data with readers only), so a
    // failed memory check logs but does not assert.
    bool Allocators::mbAssertOnMemoryChange = false;

    // One line per memory figure, each behind its own message-filter test. The field values are
    // shifted down to MB before they are streamed.
    void PrintConsoleMemory(const char* lpcMessage)
    {
        if (lpcMessage != NULL)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpcMessage << " ";
            }
        }

        MEMORYSTATUS lMemoryStatus;
        GlobalMemoryStatus(&lMemoryStatus);

        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "XBox 360 memory status: \n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalVirtual >> 20)
                                       << " total MB of virtual memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailVirtual >> 20)
                                       << " free MB of virtual memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalPhys >> 20)
                                       << " total MB of physical memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailPhys >> 20)
                                       << " free MB of physical memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalPageFile >> 20)
                                       << " total MB of paging file.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailPageFile >> 20)
                                       << " free MB of paging file.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwMemoryLoad)
                                       << " percent of memory is in use.\n";
        }
    }

    // ARTIST 0x82664728. Relocate the embedded memory-map image once (DWARF BrnResourceAllocator.cpp:86 / :87:
    // `MemoryMap* lpMap` over the block, `Resource lResource` whose slot 0 is its base), then install the
    // initial default allocator before GameDataModule construction and its map consumers. The cast is
    // DWARF's own shape: PS3 maps the file into lpMap, the X360 build embeds the bytes (gauMemoryMapImage).
    void Allocators::InitMemoryMap()
    {
        PrintConsoleMemory("Pre-memory map initialisation");

        // ARTIST 0x82F2A788 is a raw data block that DWARF's `MemoryMap* lpMap` (BrnResourceAllocator.cpp:86) views as the map
        CgsMemory::MemoryMap* lpMap = reinterpret_cast<CgsMemory::MemoryMap*>(gauMemoryMapImage);
        rw::Resource lResource;
        lResource.m_baseResources[0] = lpMap;
        lpMap->FixUp(lResource);

        mInitialDefaultAllocator.Construct(0);
        rw::ResourceAllocatorRegistry::SetDefaultAllocator(&mInitialDefaultAllocator);

        PrintConsoleMemory("Post-memory map initialisation");
    }

    u32 GetAvailableMemory()
    {
        MEMORYSTATUS lMemoryStatus;
        GlobalMemoryStatus(&lMemoryStatus);
        return static_cast<u32>(lMemoryStatus.dwAvailPhys);
    }

    namespace
    {
        const char* const KAC_DEFAULT_LINEAR_RESOURCE_NAMES[5] =
        {
            "main memory",
            "disposable",
            "physical",
            "uninitialized",
            "disposable uninitialized"
        };
    }

    // ARTIST 0x82661A60. The argument is unused; construct five typed X360 allocator lanes,
    // then create lanes 0 and 2 over the original fixed-size allocations.
    void DefaultLinearAllocator::Construct(u32 luPreAllocatedSize)
    {
        (void)luPreAllocatedSize;
        for (s32 liType = 0; liType < 5; ++liType)
            maAllocators[liType].Construct();

        maAllocators[0].Create(XPhysicalAlloc(0x800u, MAXULONG_PTR, 0x10000u, PAGE_READWRITE), 0x800u);
        maAllocators[2].Create(XPhysicalAlloc(0x400000u, MAXULONG_PTR, 0x10000u,
                                            PAGE_READWRITE | PAGE_WRITECOMBINE), 0x400000u);
    }

    // ARTIST 0x82664800, DWARF BrnResourceAllocator.cpp:908..961. One liIndex (h:908) for the four
    // loops; each of the three reports declares luMB / luKB / luB / lacOutput[256] (:915/:930/:957) and
    // prints them through SPrintf, the second and third from GetFreeMemory() read afresh for every piece
    // (ARTIST 0x82664954..0x82664988 / 0x82664B18..0x82664B4C); the third loop's Malloc failure is the
    // streamed assert at :948.
    rw::Resource DefaultLinearAllocator::DoAllocate(
        const rw::ResourceDescriptor& lResourceDescriptor, const char* /*lpcName*/)
    {
        s32 liIndex;
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "-----------------------------------------\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Allocating into default linear allocator:\n";

        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                u32 luMB = lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                u32 luKB = (lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                u32 luB = lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Remaining pre-allocation\n";
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetFreeMemory() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetFreeMemory() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetFreeMemory() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetFreeMemory() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }

        rw::Resource lResource;
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            const rw::BaseResourceDescriptor& lBaseDescriptor =
                lResourceDescriptor.m_baseResourceDescriptors[liIndex];
            if (lBaseDescriptor.m_size > 0)
            {
                maAllocators[liIndex].SetAlignment(lBaseDescriptor.m_alignment);
                lResource.m_baseResources[liIndex] = maAllocators[liIndex].Malloc(lBaseDescriptor.m_size);
                CGS_ASSERT_STREAM_AT(lResource.m_baseResources[liIndex] != 0,
                    "Failed to allocate memory\n", CGS_ARTIST_FILE, 948);
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Remaining post-allocation\n";
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetFreeMemory() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetFreeMemory() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetFreeMemory() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetFreeMemory() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "-----------------------------------------\n";
        return lResource;
    }

    // ARTIST 0x82661CF8: this initial global allocator is monotonic and cannot free a block.
    void DefaultLinearAllocator::DoFree(const rw::Resource& /*lrResource*/)
    {
        CGS_FAIL_STREAM_AT("Should never be freeing memory from the global allocator\n", CGS_ARTIST_FILE, 984);
    }

    // ARTIST 0x82661D88: disposable allocation/free is not supported on this allocator.
    void DefaultLinearAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_FAIL_STREAM_AT("Should never be allocating or freeing disposable memory!!!\n", CGS_ARTIST_FILE, 999);
    }

    // Out-of-line defaulted destructor: anchors the DefaultLinearAllocator vtable in this TU so
    // the compiler emits its polymorphic-delete thunk (the X360 `scalar deleting destructor'
    // @0x82666948). The underlying object teardown is trivial (only the rw::IResourceAllocator
    // base) -- the X360 thunk just rewrites the vptr and conditionally operator-deletes.
    DefaultLinearAllocator::~DefaultLinearAllocator() {}

    rw::IResourceAllocator* Allocators::GetGlobalGraphicsAllocator()
    {
        return &mGlobalGraphicsAllocator;
    }

    rw::Resource Allocators::mGlobalGraphicsMemory;
    rw::ResourceDescriptor Allocators::mGlobalGraphicsMemoryDescriptor;
    rw::LinearResourceAllocator* Allocators::mpInternalGraphicsAllocator = 0;
    LinearResourceAllocator Allocators::mGlobalGraphicsAllocator;

    void LinearResourceAllocator::Construct(rw::LinearResourceAllocator* lpAllocator,
                                            const char* lpcName)
    {
        mpLinearAllocator = lpAllocator;
        mpcName = lpcName;
    }

    // ARTIST826647B0: fill every present resource lane with the original0xCD pattern.
    void ClearResource(rw::Resource& lrResource, const rw::ResourceDescriptor& lrDescriptor)
    {
        for (u32 luLane = 0; luLane < rw::KU_RESOURCE_LANE_COUNT; ++luLane)
            if (lrResource.m_baseResources[luLane])
                std::memset(lrResource.m_baseResources[luLane], 0xCD,
                            lrDescriptor.m_baseResourceDescriptors[luLane].m_size);
    }

    // ARTIST82666B70: the native graphics heap and wrapper.
    void Allocators::ConstructGlobalGraphicsMemory()
    {
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x640000;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 4096;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0x1D00000;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 4096;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(mGlobalGraphicsMemoryDescriptor);
        mGlobalGraphicsMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, 0xFFFFFFFFUL, 4096, 0x20000004UL);
        mGlobalGraphicsMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, 0xFFFFFFFFUL, 4096, 0x20000404UL);
        ClearResource(mGlobalGraphicsMemory, lDescriptor);
        mpInternalGraphicsAllocator = rw::LinearResourceAllocator::Initialize(
            mGlobalGraphicsMemory, mGlobalGraphicsMemoryDescriptor);
        mGlobalGraphicsAllocator.Construct(mpInternalGraphicsAllocator, "GlobalGraphics");
    }


    // ARTIST 0x82661AF0: report all five lanes and enforce the two fixed boot budgets. DWARF
    // BrnResourceAllocator.cpp:808..818: liIndex, then luMB / luKB / luB / lacOutput[256] per lane;
    // ARTIST calls GetUsage() once for the test and once for each of the three pieces (0x82661B54..0x82661B88),
    // so the pieces are computed from the allocator, not from one stored value.
    void DefaultLinearAllocator::CheckRenderwareBudget()
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Render budget used:\n";
        for (s32 liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetUsage() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetUsage() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetUsage() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetUsage() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        CGS_ASSERT_STREAM_AT(maAllocators[0].GetUsage() <= 0x800u,
            "Renderware over budget in main memory\n", CGS_ARTIST_FILE, 825);
        CGS_ASSERT_STREAM_AT(maAllocators[2].GetUsage() <= 0x400000u,
            "Renderware over budget in physical memory\n", CGS_ARTIST_FILE, 826);
    }

    // ARTIST82664BF0: preserve unsupported-lane checks, print-level gates and
    // the backing allocator's virtual dispatch. Each requested lane is checked.
    rw::Resource HeapResourceAllocator::DoAllocate(
        const rw::ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        s32 liIndex;
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[3].m_size == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1101);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[4].m_size == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1102);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[1].m_size == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1103);
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1113);
        if (miPrintLevel > 0 && miPrintLevel <= 2)
        {
            // ARTIST 0x82664DE4..0x82664E44 tests the name first, the print flag inside each arm.
            if (mpcName)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Executing allocations into " << mpcName << "\n";
            }
            else
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Executing allocations: \n";
            }
            for (liIndex = 0; liIndex < 5; ++liIndex)
            {
                if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
                {
                    u32 luMB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                    u32 luKB = (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                    u32 luB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                    char lacOutput[256];
                    CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                        KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << lacOutput;
                }
            }
        }
        rw::Resource lRetVal = mpGeneralAllocator->DoAllocate(lrDescriptor, lpcName);
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                CGS_ASSERT_STREAM_AT(lRetVal.m_baseResources[liIndex] != 0,
                    "Failed to allocate memory type " << KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex] << "\n",
                    CGS_ARTIST_FILE, 1153);
            }
        }
        return lRetVal;
    }

    // ARTIST82664FD8 and82661E18, including the assertion-only disposable path.
    void HeapResourceAllocator::DoFree(const rw::Resource& lrResource)
    {
        CGS_ASSERT_STREAM_AT(lrResource.GetUninitializedResource() == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1180);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableUninitializedResource() == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1181);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableResource() == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1182);
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1192);
        mpGeneralAllocator->DoFree(lrResource);
    }

    void HeapResourceAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1209);
        CGS_FAIL_STREAM_AT(
            "Should never be allocating or freeing disposable memory!!!\n", CGS_ARTIST_FILE, 1210);
    }

    // ARTIST82666990/82666A80: independently backed native heaps.
    void Allocators::ConstructGlobalSystemMemory()
    {
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x1B04000;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(mGlobalSystemMemoryDescriptor);
        mGlobalSystemMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
        ClearResource(mGlobalSystemMemory, lDescriptor);
        mpInternalGlobalSystemAllocator = rw::core::GeneralResourceAllocator::Initialize(
            mGlobalSystemMemory, mGlobalSystemMemoryDescriptor);
        mGlobalSystemAllocator.Construct(mpInternalGlobalSystemAllocator, "GlobalSystem", 1);
    }

    void Allocators::ConstructGlobalDebugMemory()
    {
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x1240000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0x100000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(mGlobalDebugMemoryDescriptor);
        mGlobalDebugMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
        mGlobalDebugMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x10000, 0x20000404);
        ClearResource(mGlobalDebugMemory, lDescriptor);
        mpInternalDebugAllocator = rw::core::GeneralResourceAllocator::Initialize(
            mGlobalDebugMemory, mGlobalDebugMemoryDescriptor);
        mGlobalDebugAllocator.Construct(mpInternalDebugAllocator, "GlobalDebug", 2);
    }

    // ARTIST82666C58: root bank sizes are at Params+28/+30; both physical
    // allocations use128KiB alignment while the descriptors retain64KiB.
    void Allocators::ConstructGlobalResourceMemory(const CgsMemory::MemoryBank::Params* lpRootBankParams)
    {
        const u32 luPhysicalSize = lpRootBankParams->mauBankSize[2] + 0x200000;
        const u32 luSystemSize = lpRootBankParams->mauBankSize[0] + 0xFC0000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[0].m_size = luSystemSize;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[2].m_size = luPhysicalSize;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(mGlobalResourceMemoryDescriptor);
        mGlobalResourceMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x20000, 0x20000004);
        mGlobalResourceMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x20000, 0x20000004);
        ClearResource(mGlobalResourceMemory, lDescriptor);
        mpInternalResourceAllocator = rw::LinearResourceAllocator::Initialize(
            mGlobalResourceMemory, mGlobalResourceMemoryDescriptor);
        mGlobalResourceAllocator.Construct(mpInternalResourceAllocator, "GlobalResource");
    }

    // ARTIST82666D48 raw assembly: Runtime is carved through GlobalSystem;
    // EmbeddedTexture owns two separate physical allocations and is not cleared.
    void Allocators::ConstructChildAllocators()
    {
        rw::ResourceDescriptor lRunTimeDescriptor;
        lRunTimeDescriptor.m_baseResourceDescriptors[0].m_size = 0x1B00000;
        lRunTimeDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;
        // DWARF BrnResourceAllocator.cpp:564..:580 lists lRunTimeDescriptor and the header-inline GetSystemAllocator
        // (BrnResourceAllocator.h:360); the PS3 body passes both to HeapResourceAllocator::Construct(parent, descriptor,
        // name, level) (cpp:1025), which the XDK expands here (ARTIST has no out-of-line copy).
        mRuntimeAllocator.Construct(GetSystemAllocator(), lRunTimeDescriptor, "Runtime", 1);

        {
            // DWARF :574 scope (lEmbeddedTextureDescriptor). The PS3 body hands it to LinearResourceAllocator::Construct(
            // parent, descriptor, name) (cpp:1235); the X360 body (ARTIST 0x82666EE0 / 0x82666EFC) takes the two
            // lanes straight from XPhysicalAlloc instead, so lExtendedDescriptor / lMemory (that member's DWARF locals,
            // :1238 / :1241) are named after their roles there. No DWARF covers the X360 variant.
            rw::ResourceDescriptor lEmbeddedTextureDescriptor;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[0].m_size = 0x20000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[2].m_size = 0x300000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
            rw::ResourceDescriptor lExtendedDescriptor;
            lExtendedDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(lEmbeddedTextureDescriptor);
            rw::Resource lMemory;
            lMemory.m_baseResources[0] = XPhysicalAlloc(
                lExtendedDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
            lMemory.m_baseResources[2] = XPhysicalAlloc(
                lExtendedDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
            mEmbeddedTextureAllocator.Construct(rw::LinearResourceAllocator::Initialize(
                lMemory, lEmbeddedTextureDescriptor), 0);
        }
    }

    void Allocators::Construct()
    {
        PrintConsoleMemory("Pre-allocators construction");
        mInitialDefaultAllocator.CheckRenderwareBudget();
        // ARTIST 0x82F2A788 is a raw data block that DWARF's `MemoryMap* lpMap` (BrnResourceAllocator.cpp:86) views as the map
        CgsMemory::MemoryMap* lpMap = reinterpret_cast<CgsMemory::MemoryMap*>(gauMemoryMapImage);
        const CgsMemory::MemoryBank::Params* lpParams = lpMap->GetRootBank()->GetParams();
        ConstructGlobalSystemMemory();
        ConstructGlobalDebugMemory();
        ConstructGlobalGraphicsMemory();
        ConstructGlobalResourceMemory(lpParams);
        ConstructChildAllocators();
        rw::ResourceAllocatorRegistry::SetDefaultAllocator(&mGlobalSystemAllocator);
        PrintConsoleMemory("Post-allocators construction");
    }

    // ARTIST826651C0: real descriptor validation, diagnostics, allocation and
    // per-requested-lane pointer/alignment validation. No native arena fallback.
    rw::Resource LinearResourceAllocator::DoAllocate(
        const rw::ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        s32 liIndex;
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[3].m_size == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1293);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[4].m_size == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1294);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[1].m_size == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1295);
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1305);

        const rw::ResourceDescriptor lAvailable = mpLinearAllocator->GetAvailable();
        // ARTIST 0x826653F8..0x82665410: the name is tested first, the print flag inside each arm.
        if (mpcName)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Executing allocations into " << mpcName << "\n";
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Executing allocations: \n";
        }
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                u32 luMB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                u32 luKB = (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                u32 luB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "Size:  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
                luMB = lAvailable.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                luKB = (lAvailable.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                luB = lAvailable.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                CgsCore::SPrintf(lacOutput, 256, "Free:  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        rw::Resource lRetVal = mpLinearAllocator->DoAllocate(lrDescriptor, lpcName);
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                void* lpMemory = lRetVal.m_baseResources[liIndex];
                CGS_ASSERT_STREAM_AT(lpMemory != 0,
                    "Failed to allocate memory type " << KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex] << "\n",
                    CGS_ARTIST_FILE, 1355);
                u32 luAlignment = lrDescriptor.m_baseResourceDescriptors[liIndex].m_alignment;
                CGS_ASSERT_STREAM_AT(reinterpret_cast<u32>(lpMemory) % luAlignment == 0,
                    "Allocated memory is not aligned to " << luAlignment << "bytes\n",
                    CGS_ARTIST_FILE, 1358);
            }
        }
        return lRetVal;
    }

    void LinearResourceAllocator::DoFree(const rw::Resource& lrResource)
    {
        CGS_ASSERT_STREAM_AT(lrResource.GetUninitializedResource() == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1385);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableUninitializedResource() == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1386);
        CGS_ASSERT_STREAM_AT(lrResource.GetDisposableResource() == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1387);
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1397);
        mpLinearAllocator->DoFree(lrResource);
    }

    void LinearResourceAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0, "General allocator not set\n", CGS_ARTIST_FILE, 1414);
        CGS_FAIL_STREAM_AT("Should never be allocating or freeing disposable memory!!!\n",
            CGS_ARTIST_FILE, 1415);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNRESOURCEALLOCATOR_FILE
