#include "SDKs/Csis/CsisSystem.h"
#include "SDKs/Csis/CsisClassData.h" // gpCoreAllocator
#include "SDKs/Csis/CsisFunctionHandle.h"
#include "SDKs/Csis/CsisGlobalVariableHandle.h"
#include "coreallocator/icoreallocator_interface.h"
#include <xtl.h>
#include <cstring>

// File-scope variables of csis.cpp. The names Csis::gMutexHandle, Csis::gIsInited and Csis::gUniqueKeyId come from the PS3
// symbols (Csis::System::Init / IsInited / Lock / Subscribe in the DecFIGS export; csis.cpp itself is not in the DWARF dumps, so
// the dumps give no storage class and the linkage below rests on ARTIST's code). The allocator flag and the subscribed-system
// list have no PS3 name (the list head shows as an unnamed word there), so they keep local names.
// ARTIST reads the mutex, the init flag and the system list through a lis of their own each (Init 0x82B0F214 / 0x82B0F218 /
// 0x82B0F22C, Subscribe 0x82B0F3F4): external variables, which the XDK does not anchor with their neighbours. gUniqueKeyId is
// the one ARTIST reaches from an anchor and keeps in a register across Subscribe's loops (0x82B0F2D4 loads it once,
// 0x82B0F330 / 0x82B0F390 / 0x82B0F3F0 store it after each loop): a variable of internal linkage whose address is never taken
// (an external or anonymous-namespace one is reloaded and stored on every iteration).
namespace Csis { HANDLE gMutexHandle = 0; }          // 8324E8FC
namespace
{
    unsigned char gbCsisAllocatorSet = 0;            // 8324E900
}
namespace Csis { bool gIsInited = false; }             // 8324E901
namespace
{
    // PROVISIONAL NAME: no PS3 symbol or DWARF name for the subscribed-system list; ARTIST 0x8324E90C.
    CListDStack gSystemList;                        // 8324E90C
}
namespace Csis { static short gUniqueKeyId = 0; }    // 8324E908
EA::Allocator::ICoreAllocator* gpCoreAllocator = 0; // csisi.h:33, 0x8324E904
namespace Csis
{
// The PS3 build's AemsFactory constructor calls Csis::System::SetAbortMessage(void (*)(char const*)) here (0x867954).
// ARTIST keeps the call (0x826DAB90) and a body that ignores the callback: 0x82B0F1B8, directly before SetAllocator.
int System::SetAbortMessage(void (*)(const char*)) { return RESULT_OK; }
int System::SetAllocator(EA::Allocator::ICoreAllocator* allocator)
{
    if (gIsInited) return RESULT_ERR_ILLEGALOP;
    gpCoreAllocator = allocator;
    gbCsisAllocatorSet = 1;
    return RESULT_OK;
}
int System::Init()
{
    gMutexHandle = ::CreateMutexA(0, FALSE, 0);
    gSystemList.Reset();
    gIsInited = true;
    return 0;
}
bool System::IsInited() { return gIsInited; }
int System::Lock() { ::WaitForSingleObject(gMutexHandle, 0xFFFFFFFFu); return 0; }
int System::Unlock() { ::ReleaseMutex(gMutexHandle); return 0; }

// ARTIST 82B0F2A8: native header +28hex followed by 12/12/16-byte records.
int System::Subscribe(void* data)
{
    // One index for the three loops: ARTIST orders the operands of the six adds so (0x82B0F2F8, 0x82B0F350, 0x82B0F358, 0x82B0F378,
    // 0x82B0F3B0, 0x82B0F3D8); an index per loop turns all six round.
    int i;
    SystemContent* content = static_cast<SystemContent*>(data);
    char* lp = reinterpret_cast<char*>(content + 1);
    content->pFunctionDesc = reinterpret_cast<CsisDef::FunctionDesc*>(lp);
    lp += content->numFunctions * sizeof(CsisDef::FunctionDesc);
    content->pClassDesc = reinterpret_cast<CsisDef::ClassDesc*>(lp);
    lp += content->numClasses * sizeof(CsisDef::ClassDesc);
    content->pGlobalVariableDesc = reinterpret_cast<CsisDef::GlobalVariableDesc*>(lp);
    for (i = 0; i < content->numFunctions; ++i)
    {
        // The stored string id is an offset from the record until subscription: ARTIST 0x82B0F2F4..0x82B0F2FC adds the record's address.
        content->pFunctionDesc[i].pStringId += reinterpret_cast<uintptr_t>(content);
        if (++gUniqueKeyId < 0) gUniqueKeyId = 1;
        content->pFunctionDesc[i].u.crcAndKey.key = gUniqueKeyId;
    }
    for (i = 0; i < content->numClasses; ++i)
    {
        // Same relocation of the class ids, ARTIST 0x82B0F354..0x82B0F35C.
        content->pClassDesc[i].pStringId += reinterpret_cast<uintptr_t>(content);
        if (++gUniqueKeyId < 0) gUniqueKeyId = 1;
        content->pClassDesc[i].u.crcAndKey.key = gUniqueKeyId;
    }
    for (i = 0; i < content->numGlobalVariables; ++i)
    {
        // Same relocation of the global variable ids, ARTIST 0x82B0F3B4..0x82B0F3BC.
        content->pGlobalVariableDesc[i].pStringId += reinterpret_cast<uintptr_t>(content);
        if (++gUniqueKeyId < 0) gUniqueKeyId = 1;
        content->pGlobalVariableDesc[i].u.crcAndKey.key = gUniqueKeyId;
    }
    gSystemList.Push(&content->linkNode);
    return 0;
}
int System::Unsubscribe(void* data)
{
    SystemContent* content = static_cast<SystemContent*>(data);
    for (int i = 0; i < content->numFunctions; ++i) content->pFunctionDesc[i].u.key = -1;
    for (int i = 0; i < content->numClasses; ++i) content->pClassDesc[i].u.key = -1;
    for (int i = 0; i < content->numGlobalVariables; ++i) content->pGlobalVariableDesc[i].u.key = -1;
    gSystemList.Remove(&content->linkNode);
    return 0;
}

// ARTIST 0x82B0F7A0 / 0x82B0F890 / 0x82B0F9D0: two passes over the subscribed systems, the first restricted to the
// interface's system CRC (`clrlwi.` on the pass flag, 0x82B0F7E0), the second over all of them. The descriptor array
// and its count are chosen by the caller (0x82B0FB10: li r6,0x14 / li r7,0xa for functions, 0x18 / 0xc for classes,
// 0x1c / 0xe for global variables, which are SystemContent's member offsets) and read from the system record with
// `lwzx r30,r3,r6` / `lhzx r29,r3,r7` (0x82B0F7CC / 0x82B0F7D0), so they are member pointers. The third argument
// (`li r5,0`) is a descriptor-typed tag, as in ValidHandle. No DWARF dump covers these templates (csis.cpp is not in
// the dumps); the loop shape is ARTIST's: the next system is read from the record's own link (`lwz r11,0x20(r3)`,
// 0x82B0F84C), and the match returns the descriptor by index (`mulli r11,r31,0xc ; add`, 0x82B0F868).
template <class THandle, class TId, class TDesc>
Result SetHandle(THandle* handle, const TId* id, TDesc* descriptors, TDesc* SystemContent::* pmDescriptors, u16 SystemContent::* pmCount)
{
    bool lbAnySystem = false;
    for (;;)
    {
        SystemContent* content;
        for (CListDNode* node = gSystemList.GetHead(); node; node = content->linkNode.GetNext())
        {
            // The list node is SystemContent's linkNode (+0x20, csisdef.h:261 SystemDesc::linkNode); ARTIST subtracts it
            // (`addi r3,r11,-0x20`, 0x82B0F7C8).
            content = reinterpret_cast<SystemContent*>(
                reinterpret_cast<char*>(node) - offsetof(SystemContent, linkNode));
            descriptors = content->*pmDescriptors;
            int count = content->*pmCount;
            if (content->crc == id->systemCrc || lbAnySystem)
            {
                for (int i = 0; i < count; ++i)
                {
                    if (id->interfaceCrc == descriptors[i].u.crcAndKey.crc &&
                        std::strcmp(id->pString, descriptors[i].pStringId) == 0)
                    {
                        handle->mpDescriptor = &descriptors[i];
                        handle->miIndex = descriptors[i].u.key;
                        return RESULT_OK;
                    }
                }
            }
        }
        if (lbAnySystem) return RESULT_ERR_NOTFOUND;
        lbAnySystem = true;
    }
}
template Result SetHandle<ClassHandle, const InterfaceId, CsisDef::FunctionDesc>(ClassHandle*, const InterfaceId*, CsisDef::FunctionDesc*, CsisDef::FunctionDesc* SystemContent::*, u16 SystemContent::*);
template Result SetHandle<FunctionHandle, const InterfaceId, CsisDef::FunctionDesc>(FunctionHandle*, const InterfaceId*, CsisDef::FunctionDesc*, CsisDef::FunctionDesc* SystemContent::*, u16 SystemContent::*);
template Result SetHandle<GlobalVariableHandle, const InterfaceId, CsisDef::GlobalVariableDesc>(GlobalVariableHandle*, const InterfaceId*, CsisDef::GlobalVariableDesc*, CsisDef::GlobalVariableDesc* SystemContent::*, u16 SystemContent::*);
}
