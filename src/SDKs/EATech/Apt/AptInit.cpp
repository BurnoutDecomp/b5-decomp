// ===========================================================================
// EATech Apt -- AptInit.cpp: the Apt runtime BRING-UP entry points.
//
// Decompiled store-for-store from the X360 ARTIST.XEX (the `assembly` field is
// authoritative for the call order + which register/global each store touches).
// These are the functions CgsGui::AptAux::InitializeApt @0x82848E50 chains to
// stand up the Apt runtime; the GUI Apt host (BrnGuiAptRuntime.cpp) previously
// stood these pieces up with an invented facade, which this TU retires.
//
// PHYSICALLY-REQUIRED PC DEVIATIONS (each // FLAG'd at its site):
//   * The X360 protects the shared render/simulation thread ids with the
//     interrupt-disabling lwarx/stwcx. lock (the mfmsr/mtmsree idiom), and uses
//     the same atomic reservation for the common-init latch. This TU preserves
//     those operations through the XDK interlocked intrinsics; the separate
//     PC-only lock elisions in AptTarget.cpp / AptStringPool.cpp do not apply here.
//   * The console stores 4-byte pointers into its .data slots; on x64 those slots
//     hold sizeof(ptr) -- the pervasive Apt x64-port rule. All storage here is
//     x64-native (the globals are C++ objects, not a serialised image).
//   * StringPool::Initialize points the interned AS-name table at the 264-byte
//     StaticStringHelperT record block sStringPoolData @0x82F733FC -- contents
//     RECOVERED (the 0x82F733FC dump confirms record 0 == {refCount 1, length 9,
//     flags 1, 0} + "__proto__"; the CRT initializer sub_82C71F10 fills records
//     1..87 at runtime) and statically interned at the saConstant definition
//     (AptStringPool.cpp); the structural pool-array allocation stays faithful.
//   * AptValueInitialize @0x82B02800 (the AS value-singleton bootstrap) is homed
//     here IN FULL (befriended into the value classes): the value singletons, the
//     nine-entry AS builtin class table + prototype seeding (the console's
//     tail-call sub_82AF6B68), and the seven AS global native-function singletons
//     over their real cbCallMethod_* bodies (AptIntervalTimer.cpp /
//     AptActionInterpreterBuiltins.cpp).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/Apt/AptInit.h"

#include <cstring>   // memcpy / memset
#include "types.hpp"   // intptr_t
#include <new>       // placement new (AptTarget)

// ---- the shared fixed-size pool + the value pools --------------------------
#include "SDKs/EATech/Apt/DogmaAllocator.h"                     // DOGMA_PoolManager::Allocate / DOGMA_FreeSized
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"              // AptValueGC_PoolManager + gAptValueGC*ItemSize
#include "SDKs/EATech/include/Apt/AptDefine.h"                  // gpNonGCPoolManager / gpGCPoolManager

// ---- the leaves AptCommonInitialize calls ----------------------------------
#include "SDKs/EATech/Apt/AptMath.h"                            // AptMath::ClipStackInit
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"         // AptAnimationTarget::SetupStaticData
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"    // AptValueVector (ctor)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"       // AptActionInterpreter::initialize + InitDispatchTable + AptInitParmsT

// ---- the value singletons AptValueInitialize builds -------------------------
#include "SDKs/EATech/include/Apt/AptValue/AptNone.h"           // AptNone (the `undefined` singleton; befriended)
#include "SDKs/EATech/include/Apt/AptExtObject.h"              // CreateNewAptFunction (the registerClass native wrap)
#include "SDKs/EATech/include/Apt/AptObject.h"                 // AptObject::RegisterClassNative (registerClass native)
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"         // AptNativeFunction (complete type for the AptValue* store)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"             // the _global hash (builtin class install)
#include "SDKs/EATech/include/Apt/AptPrototype.h"               // AptPrototype (builtin prototype seeding)
#include "SDKs/EATech/include/Apt/AptCIHNativeFunctionHelper.h" // the MovieClip prototype's native methods
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"        // AptBoolean::Initialize/Shutdown (befriended)
#include "SDKs/EATech/include/Apt/AptValue/AptLookup.h"         // AptLookup::Initialize/Shutdown
#include "SDKs/EATech/include/Apt/AptValue/AptRegister.h"       // AptRegister::Initialize/Shutdown
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"        // AptInteger::ClearPool (befriended for AptCommonShutdown)
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"          // AptFloat::ClearPool (befriended for AptCommonShutdown)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"         // AptCharacterHelper::Shutdown (AptValueShutdownRemaining)
#include "SDKs/EATech/include/Apt/AptCIHNone.h"                 // AptCIHNone (the "EmptyCIH" placeholder; befriended)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"         // EAStringC ("EmptyCIH" name assignment)
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"        // AptRenderingContext (the shared render context)
#include "SDKs/EATech/include/Apt/AptValue/AptExtern.h"         // AptExtern (the extern-interface singleton)
#include "SDKs/EATech/include/Apt/AptKey.h"                     // AptKey (the Key manager singleton)
#include "SDKs/EATech/include/Apt/AptGlobal.h"                  // AptGlobal (the _global fallback scope)
#include "SDKs/EATech/include/Apt/AptGlobalExtensionObject.h"   // AptGlobalExtensionObject (_global extension)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"         // AptString::Create (the shared empty string)


// ---- the AptTarget context (AptUpdateInitialize's a2 branch) ---------------
#include "SDKs/EATech/include/Apt/AptTarget.h"                  // AptTarget (ctor) + AptChangeTargetInstance

// ---- the saved-input checkpoint list (dword_8324D810; constructed here) -----
#include "SDKs/EATech/include/Apt/AptSavedInputCheckpoints.h"   // gpAptSavedInputCheckpoints

// ---- the shutdown-teardown leaves AptUpdateShutdown chains through ----------
#include "SDKs/EATech/include/Apt/AptArray.h"                   // AptArray::CleanNativeFunctions
#include "SDKs/EATech/include/Apt/AptScriptColour.h"            // AptScriptColour::CleanNativeFunctions
#include "SDKs/EATech/include/Apt/AptCIH.h"                     // AptCIH::CleanNativeFunctions
#include "SDKs/EATech/include/Apt/AptError.h"                   // AptError::CleanNativeFunctions
#include "SDKs/EATech/include/Apt/AptGC.h"                      // AptGC::CleanAll

// ---- EA::Thread (record the sim/render thread ids + the shared mutex) -------
#include "eathread/eathread.h"                                  // EA::Thread::GetThreadId / ThreadId
#include "eathread/eathread_mutex.h"                            // EA::Thread::Mutex (vendor)
#include "eathread/eathread_storage.h"                          // EA::Thread::ThreadLocalStorage (gAptTargetTls)

// ===========================================================================
// The Apt bring-up .data/.bss globals this TU owns (the X360 objects the init
// routines populate). Faithful pre-init state: 0 / null. Named after their
// X360 symbol; access is by name.
// ===========================================================================

// ARTIST 0x82F733B8. Shared 68-byte Apt initialization parameters.
typedef char AptInitParmsSizeMustBe68Bytes[sizeof(AptInitParmsT) == 0x44 ? 1 : -1];
AptInitParmsT gAptInitParms;

// The simulation thread id (pointer-sized EA::Thread::ThreadId). External: the AptValue
// ctor compares it against the current thread. The RENDER id is owned by AptGlobals.cpp
// (gAptRenderThreadId) since AptTarget.cpp and the AptValue release path read it there.
EA::Thread::ThreadId gAptSimThreadId = EA::Thread::ThreadId();

// The start-up objects of this file, in ARTIST's order (CRT slots 0x82CD3BD8..0x82CD3BF0), under the names the PS3 build gives them
// in its start-up function (0xF35864).
EA::Thread::MutexParameters mutexParms(true, 0);         // 0x8324E8D4, initialiser 0x82C73768
EA::Thread::AtomicInt32 gThreadCheckMutex(0);            // 0x8324E724, 0x82C73780: around the two recorded thread ids
EA::Thread::AtomicInt32 gGlobalExtensionObjectGuard(0);  // 0x8324E71C, 0x82C737A8
EA::Thread::Mutex gAptInitShutdownCheckMutex(&mutexParms);  // 0x8324E7E0, 0x82C737D0
EA::Thread::Mutex gAptFreeTextureMutex(&mutexParms);        // 0x8324E728, 0x82C73810
EA::Thread::AtomicInt32 gbCommonInitialized(0);          // 0x8324E6E0, 0x82C73850

// ARTIST 0x82F733B0. Shared temporary for bytecode string lookups.
AptNativeString gstrTempString;

// Which sides are up. Statics of this unit: ARTIST reaches the second from the first (0x82B0C300, 0x82B0C194).
static int gbAptUpdateInitDone;   // dword_8324E50C
static int gbAptRenderInitDone;   // dword_8324E510

namespace
{
    // (the deferred-release vector: the ONE off_8324E51C global gpValuesToRelease
    //  lives in AptGlobals.cpp -- declared below, OUTSIDE this anonymous namespace.)

    // (the saved-input checkpoint list dword_8324D810 == gpAptSavedInputCheckpoints
    //  is owned by AptSavedInputCheckpoints.cpp; AptUpdateInitialize constructs it.)

    // ---- config-derived flag byte (byte_8324E393) --------------------------
    unsigned char gbAptUpdateFlag393 = 0;   // byte_8324E393

} // namespace

// The shared fixed-size pool handle (off_8324D808). Defined in AptGlobals.cpp.

// The ONE deferred-release vector pointer (off_8324E51C; console symbol
// gValuesToRelease). Defined in AptGlobals.cpp; allocated + family-(B)-constructed
// by AptCommonInitialize below, nulled by AptCommonShutdown.
extern AptValueVector* gpValuesToRelease;   // off_8324E51C

// The DOGMA sized-free hook (dword_8324E820) the update-init installs when null.

// byte_8324E392 -- the mouse-wheel default flag (AptGlobals.cpp).
extern bool gAptDefaultTextMouseWheelEnabled;   // byte_8324E392

// dword_8324E504 -- the render-thread id (AptGlobals.cpp; AptTarget.cpp reads it).
extern void* gAptRenderThreadId;   // dword_8324E504 (EA::Thread::ThreadId == void*)

// The interpreter VM singleton (dword_8324E760). Defined in AptGlobals.cpp.
extern AptActionInterpreter gAptActionInterpreter;

// gAptFuncs (dword_8324E818) -- the host user-function table, defined in CgsAptAux.cpp.
// The full layout comes from Apt.h: AptAllocatorInitialize calls its FIRST member
// (pfnMemAlloc == the console's dword_8324E818(48) base-alloc), so the complete
// type is needed here.
#include "SDKs/EATech/include/Apt/Apt.h"
extern AptUserFunctions gAptFuncs;

// The Apt pool-pointer globals AptAllocatorInitialize wires (all alias off_8324D808).
// Defined in AptGlobals.cpp; wired here. (off_8324D834 -- the GC value pool -- is
// gpGCPoolManager, declared by the AptDefine.h include above; the extra `void*
// gpAptValueGCPool` view of that same slot was RETIRED 2026-08-11, see AptGlobals.cpp.)

// ARTIST 0x82B0AC08. Tear down the shared Apt runtime.
void AptCommonShutdown();

// The render-item / deferred-release pool count (dword_8324E508, homed in
// AptGlobals.cpp); the shutdown drain hands each pooled slot to gAptFuncs.pfnFreeTexture.
extern unsigned int gAptDeferredReleaseCapacity;  // ARTIST 0x82F73004

// ===========================================================================
// AptAllocatorInitialize @0x82ADD118 -- construct the Apt value pools + wire the
// pool-pointer globals.
//
// X360: AptValueGC_PoolManager::StaticInitialize(); mem = dword_8324E818(48) [the base
// allocator hook]; off_8324D808 = DOGMA_PoolManager(mem, dogmaMain, dogmaOvf, 4, 256,
// 0, 0, 0); mem2 = dword_8324E818(48); off_8324D834 = AptValueGC_PoolManager(mem2,
// gcMain, gcOvf). AptAux::InitializeApt calls it (0x10000, 0x4000, 0x10000, 0x4000).
//
// The pool-manager OBJECTS come from the host base-alloc hook: the console's
// dword_8324E818(48) is gAptFuncs.pfnMemAlloc (CgsGui::AptCallbackMemory::Alloc
// @0x828491C8, installed by AptAux::ConstructApt before InitializeApt chains here);
// console 48 covers the 32-bit object, x64 allocates sizeof. Neither object is ever
// freed -- process-lifetime, matching the console. The GC min/max statics come
// straight from StaticInitialize's scan of the per-VFT size table (byte_82144A18
// rodata RECOVERED -- 0x82144A18 dump: the console-shipped scan yields min 0x00 /
// max 0x44; StaticInitialize regenerates the x64 table contents from the
// reconstructed class set before scanning -- AptValueGCPoolManager.cpp), so the
// old x64 4/256 override FLAG is retired. WireAllocatorGlobals
// sets off_8324D808/off_8324D834 (+ the operand/pseudo/render/shared/single-list
// aliases the engine reads off the non-GC pool). The DOGMA fixed-size params
// (minSize 4, maxSize 256, 0/0/0, bTrackOutsideAllocations 1) are transcribed from
// the @0x82ADD118 asm.
// ===========================================================================
void AptAllocatorInitialize(int nGcMain, int nGcOvf, int nDogmaMain, int nDogmaOvf)
{
    AptValueGC_PoolManager::StaticInitialize();

    // Minimum 4, maximum 256, the free link at offset 0, no stored size, outside allocations tracked.
    gpNonGCPoolManager = new DOGMA_PoolManager(nDogmaMain, nDogmaOvf, 4, 256, 0, false, 0, true);
    gpGCPoolManager = new AptValueGC_PoolManager(nGcMain, nGcOvf);
}

void AptSetRenderThreadID()
{
    // X360 unk_8324E724 reservation lock protects both recorded thread ids.
    while (!gThreadCheckMutex.SetValueConditional(1, 0)) {}
    EA::Thread::ThreadId id = EA::Thread::GetThreadId();
    gAptRenderThreadId = id;                    // dword_8324E504 = result
    gThreadCheckMutex.SetValue(0);
}

void AptSetSimulationThreadID()
{
    // ARTIST 0x82AD8F90 calls the zero-argument GetThreadId and stores dword_8324E500.
    while (!gThreadCheckMutex.SetValueConditional(1, 0)) {}
    EA::Thread::ThreadId id = EA::Thread::GetThreadId();
    gAptSimThreadId = id;
    gThreadCheckMutex.SetValue(0);
}

// ARTIST 0x82AE91F0. Initialize the shared animation and string data, then
// construct the deferred-release vector in the shared DOGMA pool.
// ARTIST uses one epilogue for both outcomes of the allocation.
// The free function of a host that gives none (0x82AD9030).
static void AptDefaultMemFreeSize(void* pBlock, unsigned int /*nBytes*/)
{
    gAptFuncs.pfnMemFree(pBlock);
}

void AptCommonInitialize(const AptInitParmsT* pConfig)
{
    gbCommonInitialized.SetValue(1);
    AptAnimationTarget::SetupStaticData(*pConfig);
    EAStringC::MemInitialize(&gAptFuncs);
    StringPool::Initialize(pConfig->iStringPoolSize);

    gpValuesToRelease = new AptValueVector(pConfig->iDeferedVectorSize);
}

// ===========================================================================
// AptValueInitialize @0x82B02800 -- the AS value-singleton bootstrap (wired IN FULL).
//
// The console builds the AS value singletons here and drains the common-init
// deferred-release vector. In the console's order:
//   1. off_8324D814 (gpUndefinedValue) = a pooled AptNone -- the shared `undefined`
//      (X360: Allocate(off_8324D808, 8) then AptNone::AptNone(); the pooled operator
//      new + the befriended protected ctor reproduce that on x64 widths).
//   2. AptBoolean::Initialize()  (the shared true/false pair; befriended)
//   3. AptLookup::Initialize() uses iLookupArraySize for its slot-indexed table.
//   4. AptRegister::Initialize() uses iRegArraySize for its register file. Then
//      the cached default character templates at 0x8324E498 and 0x8324E49C reset.
//   5. gpAptEmptyCIH (dword_8324D700) = a pinned AptCIHNone named "EmptyCIH" (the
//      absent-CIH placeholder handle; befriended)
//   6. AptRenderingContext, AptExtern, AptKey (+AddRef), AptGlobal (+AddRef), the
//      _global extension object (+AddRef), the shared empty AptString (+root+AddRef)
//   7. dword_8324E2D4 = 0, then the AS-globals bootstrap (the console's tail-call
//      sub_82AF6B68): nine builtin class natives + prototypes + Object.registerClass
//   8. the colour-transform/matrix default stores (const-subsumed, see below) and
//      the seven AS global native-function singletons (real cbCallMethod_* bodies)
// Returns 0 (the console's r3 == the final ReleaseValues result, dead in every caller).
// ===========================================================================
extern AptValue* gpUndefinedValue;            // off_8324D814 (defined in AptGlobals.cpp)
extern AptCIH*   gpAptEmptyCIH;               // dword_8324D700 (defined in AptGlobals.cpp)
extern AptValue* gpAptExternObject;           // off_8324E2CC  ("")
extern AptValue* gpAptKeyObject;              // off_8324E2A8  ("")
// (gpAptGlobalFallback off_8324E380 is declared by AptGlobal.h, included above)
extern AptValue* gpAptStringObject;           // off_8324D82C  ("")
extern AptValue* gpObjRegistrationFunc;       // off_8324D748  (the Object.registerClass native fn)
extern AptValue* gpAptFunctionPrototypeRoot;  // dword_8324E4EC (the builtin prototype root)
extern AptValue* gpAptRootTargetMC;           // dword_8324D830 (the root-prototype mirror store)
extern AptValue* gpAptCurrentTargetMC;        // dword_8324D818 (SECOND view of the same console slot)
extern AptNativeHash* gpAptClassRegistry;     // dword_8324E2D4 (AptObject.cpp)
extern AptValue* gpAptFnSetInterval;          // off_8324D828 (AptGlobals.cpp; AptCIH::objectMemberLookup reads it)
extern AptValue* gpAptFnClearInterval;        // off_8324D81C ("")
extern AptValue* gpAptFnIsNaN;                // off_8324D824 ("")
extern AptValue* gpAptFnUnescape;             // off_8324E1FC ("")
extern AptValue* gpAptFnEscape;               // off_8324D80C ("")
extern AptValue* gpAptFnBoolean;              // off_8324D74C ("")
// off_8324E378 -- the ASSetPropFlags native-fn singleton slot (X360-xref'd only by
// this TU's init/teardown pair, so file-local).
static AptValue* gpAptFnASSetPropFlags = 0;

// The registerClass native is AptObject::RegisterClassNative (AptObject.cpp;
// X360 sub_82AF6A38); its declaration arrives with AptObject.h below.

// ARTIST 0x82AF6B68 (unnamed): the nine built-in classes of the global object, their prototypes and Object.registerClass.
void AptRegisterBuiltInClasses()
{
    gpValuesToRelease->ReleaseValues();

    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_OBJECT],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_ARRAY],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_COLOR],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_DATE],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_TEXTFORMAT],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_MOVIECLIP],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_XML],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_ERROR],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));
    gpAptGlobalFallback->Set(StringPool::saConstant[StringPool::KU_NAME_STRING],
        new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags)));

    AptValue* pClass;
    AptPrototype* pPrototype;

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_OBJECT]);
    gpAptFunctionPrototypeRoot = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(gpAptFunctionPrototypeRoot);
    gpAptRootTargetMC = gpAptFunctionPrototypeRoot;
    pClass->setGCRoot(1);
    gpAptFunctionPrototypeRoot->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_ARRAY]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_COLOR]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_DATE]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_TEXTFORMAT]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_MOVIECLIP]);
    pPrototype = new AptPrototype();
    gpAptCurrentTargetMC = pPrototype;   // 0x8324D818
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_XML]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_ERROR]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_STRING]);
    pPrototype = new AptPrototype();
    pClass->GetNativeHashVirtual()->SetPrototype(pPrototype);
    pClass->GetNativeHashVirtual()->Set__Proto__(gpAptFunctionPrototypeRoot);
    pClass->setGCRoot(1);
    pPrototype->setGCRoot(1);

    // Object.registerClass: AptObject::objectMemberLookup (0x82AD6480) answers with it.
    gpObjRegistrationFunc = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptObject::RegisterClassNative));
    gpObjRegistrationFunc->setGCRoot(1);
    gpObjRegistrationFunc->AddRef();

    gpValuesToRelease->ReleaseValues();
}

void AptValueInitialize()
{
    gpUndefinedValue = new AptNone();

    AptBoolean::Initialize();
    AptLookup::Initialize();
    AptRegister::Initialize();

    AptCharacterHelper::spDefaultTextCharacter  = 0;
    AptCharacterHelper::spDefaultMovieCharacter = 0;

    gpAptEmptyCIH = new AptCIHNone();
    gpAptEmptyCIH->mInstanceName = EAStringC("EmptyCIH");

    gpAptRenderingContext = new AptRenderingContext();
    gpAptExternObject = new AptExtern();

    gpAptKeyObject = new AptKey();
    gpAptKeyObject->AddRef();

    gpAptGlobalFallback = new AptGlobal();
    gpAptGlobalFallback->AddRef();

    AptLockNativeGlobals();
    gpAptNativeGlobals = new AptGlobalExtensionObject();
    gpAptNativeGlobals->AddRef();
    AptUnlockNativeGlobals();

    gpAptStringObject = AptString::Create();
    gpAptStringObject->setGCRoot(1);
    gpAptStringObject->AddRef();

    gpAptClassRegistry = 0;
    AptRegisterBuiltInClasses();

    // The transforms that change nothing: every scale 255 with no offset, and the identity matrix.
    gAptNullCXForm.scale.SetValuef(AptColorHelper::Red, 255.0f);
    gAptNullCXForm.scale.SetValuef(AptColorHelper::Green, 255.0f);
    gAptNullCXForm.scale.SetValuef(AptColorHelper::Blue, 255.0f);
    gAptNullCXForm.scale.SetValuef(AptColorHelper::Alpha, 255.0f);
    gAptNullCXForm.translate.SetValuef(AptColorHelper::Red, 0.0f);
    gAptNullCXForm.translate.SetValuef(AptColorHelper::Green, 0.0f);
    gAptNullCXForm.translate.SetValuef(AptColorHelper::Blue, 0.0f);
    gAptNullCXForm.translate.SetValuef(AptColorHelper::Alpha, 0.0f);
    gAptIdentityMatrix.a  = 1.0f;
    gAptIdentityMatrix.b  = 0.0f;
    gAptIdentityMatrix.c  = 0.0f;
    gAptIdentityMatrix.d  = 1.0f;
    gAptIdentityMatrix.tx = 0.0f;
    gAptIdentityMatrix.ty = 0.0f;

    gpAptFnSetInterval = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_setInterval));
    gpAptFnSetInterval->setGCRoot(1);
    gpAptFnSetInterval->AddRef();
    gpAptFnClearInterval = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_clearInterval));
    gpAptFnClearInterval->setGCRoot(1);
    gpAptFnClearInterval->AddRef();
    gpAptFnIsNaN = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_isNaN));
    gpAptFnIsNaN->setGCRoot(1);
    gpAptFnIsNaN->AddRef();
    gpAptFnUnescape = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_unescape));
    gpAptFnUnescape->setGCRoot(1);
    gpAptFnUnescape->AddRef();
    gpAptFnEscape = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_escape));
    gpAptFnEscape->setGCRoot(1);
    gpAptFnEscape->AddRef();
    gpAptFnBoolean = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_boolean));
    gpAptFnBoolean->setGCRoot(1);
    gpAptFnBoolean->AddRef();
    gpAptFnASSetPropFlags = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptActionInterpreter::cbCallMethod_ASSetPropFlags));
    gpAptFnASSetPropFlags->setGCRoot(1);
    gpAptFnASSetPropFlags->AddRef();

    for (int i = 0; i < 4; ++i)
        gAptActionInterpreter.mapRegisters[i] = 0;

    gpValuesToRelease->ReleaseValues();
}


// ---------------------------------------------------------------------------
// Un-homed siblings/globals the shutdown paths (AptCommonShutdown +
// AptUpdateShutdown) reach; declared here at the call site (the codebase pattern).
// ---------------------------------------------------------------------------
// The per-thread current-target TLS mirror (unk_8324E814); defined in
// AptGlobals.cpp. (Re-declared later in the AptUpdateTarget section; a
// redundant extern is harmless and keeps the shutdown bodies self-contained.)

// AptUpdateZombieVector @0x82B0.. (homed in AptGC.cpp) -- reap the per-target zombie
// vector, retiring the entries flagged this pass. Canonical void* return.
extern void AptUpdateZombieVector(bool bClear);

// ===========================================================================
// AptCommonShutdown @0x82B0AC08 -- release the shared Apt runtime state.
//
// Keep the ARTIST order: refresh the render/simulation thread ids, clean the
// animation target statics, shut down and free the current target, clear the
// target globals/TLS, tear down the AS value singletons and config string,
// drain/free the common deferred-release vector, then clear the integer/float
// pools and temporary strings before resetting the common-init latch.
// ===========================================================================
void AptCommonShutdown()
{
    AptSetRenderThreadID();
    AptSetSimulationThreadID();
    gbAptRenderInitDone = 0;
    AptAnimationTarget::CleanupStaticData();

    delete gpAptTargetCurrent;

    gpAptTarget = 0;
    gpAptTargetCurrent = 0;
    gpAptTargetTLS = 0;
    SetTLSTarget(0);

    AptValueShutdownRemaining();

    EAStringC::DecreaseInternalRefCount(gstrTempString.m_pData);
    gstrTempString.m_pData = reinterpret_cast<EAStringC::DebugDataC*>(EAStringC::s_EmptyInternalData);
    StringPool::Teardown();

    gpValuesToRelease->ReleaseValues();
    delete gpValuesToRelease;
    gpValuesToRelease = 0;

    AptInteger::ClearPool();
    AptFloat::ClearPool();
    StringPool::ClearTemporaryPool();

    EAStringC::sAptCallbacks = 0;
    gbCommonInitialized.SetValue(0);
}

// ===========================================================================
// ARTIST 0x82AEDE90. Start the render side and allocate the shared release queue.
void AptRenderInitialize()
{
    gAptInitShutdownCheckMutex.Lock();
    if (!gbCommonInitialized)
        AptCommonInitialize(&gAptInitParms);

    AptMath::ClipStackInit(128);
    gbAptRenderInitDone = 1;
    AptSetRenderThreadID();
    gAptInitShutdownCheckMutex.Unlock();

    gAptDeferredReleaseQueue = static_cast<void**>(
        gpNonGCPoolManager->Allocate(sizeof(void*) * gAptDeferredReleaseCapacity));
}

// ARTIST 0x82B0C2F0. Drain and free the same queue used by the render pass.
void AptRenderShutdown()
{
    gbAptRenderInitDone = 0;
    AptMath::ClipStackShutdown();
    if (!gbAptUpdateInitDone)
        AptCommonShutdown();

    if (gAptDeferredReleaseCount != 0)
    {
        gAptFreeTextureMutex.Lock();
        for (unsigned int i = 0; i < gAptDeferredReleaseCount; ++i)
        {
            gAptFuncs.pfnFreeTexture(gAptDeferredReleaseQueue[i]);
            gAptDeferredReleaseQueue[i] = 0;
        }
        gAptDeferredReleaseCount = 0;
        gAptFreeTextureMutex.Unlock();
    }

    gpNonGCPoolManager->Deallocate(gAptDeferredReleaseQueue,
                                   sizeof(void*) * gAptDeferredReleaseCapacity);
    gAptDeferredReleaseQueue = 0;
    gAptDeferredReleaseCount = 0;
}

// ARTIST 0x82AE9298. The allocator shutdown with its debug printing compiled out of the shipped build, which leaves the
// two leak walks (no body of their own) and the deletion of the two pool managers: the non-GC pool's outside-allocation
// list is walked through DOGMA_PoolManager's GetFirst/GetNextOutsideAllocation (ARTIST inlines both,
// 0x82AE92B4..0x82AE92F4: mnItemsAllocated at +0x28, mbTrackOutsideAllocations at +0x20, the list head at +0x24, the
// node's pNext at -8 of the returned pointer), the GC pool through AptValueGC_PoolManager::GetFirstAptValue /
// GetNextAptValue (calls to 0x82AE0DF8 / 0x82AE0BE0), then `delete` of each manager: the scalar deleting destructors
// 0x82ADD1D8 / 0x82AE3858 (the class operator delete frees through the sized hook with 0x30). The globals are left as
// they are, as in ARTIST (no stores after the deletes).
void AptAllocatorShutdown()
{
    if (gpNonGCPoolManager->mnItemsAllocated != 0 && gpNonGCPoolManager->GetFirstOutsideAllocation() != 0)
    {
        void* lpCurrent = gpNonGCPoolManager->GetFirstOutsideAllocation();
        while (lpCurrent != 0)
            lpCurrent = gpNonGCPoolManager->GetNextOutsideAllocation(lpCurrent);
    }

    if (gpGCPoolManager->mnItemsAllocated != 0 && gpGCPoolManager->GetFirstOutsideAllocation() != 0)
    {
        AptValue* lpCurrent = gpGCPoolManager->GetFirstAptValue();
        while (lpCurrent != 0)
            lpCurrent = gpGCPoolManager->GetNextAptValue(lpCurrent);
    }

    delete gpNonGCPoolManager;
    delete gpGCPoolManager;
}

// ===========================================================================
// AptUpdateInitialize @0x82B02D08 -- bring up the Apt sim/update side.
//
// X360: Mutex::Lock; AptSetSimulationThreadID(r3); build the default AptUpdateParams
// (v13[]) when a1 is null; memcpy(&unk_82F733B8, params, 68); if (!off_82F733B0)
// off_82F733B0 = &unk_82F72FF8; byte_8324E392 = 0; byte_8324E393 = params[+0x3D];
// if (!dword_8324E820) dword_8324E820 = sub_82AD9030; if (!dword_8324E6E0)
// AptCommonInitialize(&unk_82F733B8); if (params[14] && (m=Allocate(12)))
// off_8324E528 = AptValueVector(m, params[14]) else off_8324E528 = 0;
// AptValueInitialize(); AptActionInterpreter::initialize(&dword_8324E760, params);
// build the 28-byte single-list node (dword_8324D810); if (a2) create+select the
// initial AptTarget; dword_8324E50C = 1; Mutex::Unlock.
// ===========================================================================

// sub_82AD9030 -- the DOGMA sized-free hook (DOGMA_FreeSized), via the adapter above.

// The zombie vector (off_8324E528) -- defined in AptGC.cpp next to its reap;
// allocated here from config word [14] (default 8).
extern AptValueVector* gpAptZombieVector;

void AptUpdateInitialize(const AptInitParmsT* lpInitParms, bool lbCreateTarget)
{
    gAptInitShutdownCheckMutex.Lock();

    AptSetSimulationThreadID();

    // The default block ARTIST builds before it tests the argument (stores 0x82B02D38..0x82B02DB0,
    // sp+0x50..): AptInitParmsT's constructor (DWARF Apt.h:962), used when no parameters are given.
    AptInitParmsT lDefaultParms;
    const AptInitParmsT* lpParams = lpInitParms ? lpInitParms : &lDefaultParms;

    // memcpy(&unk_82F733B8, params, 68).
    std::memcpy(&gAptInitParms, lpParams, sizeof(gAptInitParms));

    if (!gstrTempString.IsValid())
        gstrTempString.ClearConstantValue();

    // byte_8324E392 = 0; byte_8324E393 = params byte[0x3D].
    gAptDefaultTextMouseWheelEnabled = false;
    gbAptUpdateFlag393 = lpParams->bPrintZombieDump;

    if (gAptFuncs.pfnMemFreeSize == 0)
        gAptFuncs.pfnMemFreeSize = &AptDefaultMemFreeSize;

    // if (!dword_8324E6E0) AptCommonInitialize(&unk_82F733B8).
    if (!gbCommonInitialized)
        AptCommonInitialize(&gAptInitParms);

    if (lpParams->iZombieVectorSize)
        gpAptZombieVector = new AptValueVector(lpParams->iZombieVectorSize);
    else
        gpAptZombieVector = 0;

    // AptValueInitialize() -- the full AS value-singleton bootstrap (its body above).
    AptValueInitialize();

    // AptActionInterpreter::initialize(&dword_8324E760, params). The homed initialize
    // takes the AptInitParmsT record and reads +0x20/+0x24/+0x30/
    // +0x40 -- the SAME layout as the AptUpdateParams (iStackSize == word[8],
    // iCallStackDepth == word[9], iRegArraySize == word[12], skip-trace == byte[64]).
    gAptActionInterpreter.initialize(*lpParams);

    // dword_8324D810: the saved-input checkpoints, 28 bytes from the pool, with no file.
    gpAptSavedInputCheckpoints = new AptSavedInputCheckpoints();

    if (lbCreateTarget)
    {
        gpAptTargetTLS = gpAptTarget = gpAptTargetCurrent = new AptTarget(lpInitParms);   // 0x82B02F08 passes the argument itself
        SetTLSTarget(gpAptTargetCurrent);
    }
    else
    {
        gpAptTargetTLS = gpAptTarget = gpAptTargetCurrent = 0;
    }

    gbAptUpdateInitDone = 1;   // dword_8324E50C = 1

    gAptInitShutdownCheckMutex.Unlock();
}

// AptValueShutdown @82AF2BE0: destroy GC references before releasing each pinned
// singleton. The extension object is protected by the original reservation lock.
// ARTIST uses the size-mode hash deleting thunk at this release site.
void AptValueShutdown(int /*bQuiet*/)
{
    if (gpAptClassRegistry)
    {
        gpAptClassRegistry->DestroyGCPointers();
        delete gpAptClassRegistry;
        gpAptClassRegistry = 0;
    }

    AptLockNativeGlobals();
    gpAptNativeGlobals->DestroyGCPointers();
    gpAptNativeGlobals->Release();
    gpAptNativeGlobals = 0;
    AptUnlockNativeGlobals();

    gpAptGlobalFallback->DestroyGCPointers();
    gpAptGlobalFallback->Release();
    gpAptGlobalFallback = 0;
    gpAptKeyObject->DestroyGCPointers();
    gpAptKeyObject->Release();
    gpAptKeyObject = 0;
    gpAptStringObject->DestroyGCPointers();
    gpAptStringObject->Release();
    gpAptStringObject = 0;

    delete gpAptRenderingContext;

    gpAptFnSetInterval->DestroyGCPointers();
    gpAptFnSetInterval->Release();
    gpAptFnSetInterval = 0;
    gpAptFnClearInterval->DestroyGCPointers();
    gpAptFnClearInterval->Release();
    gpAptFnClearInterval = 0;
    gpAptFnIsNaN->DestroyGCPointers();
    gpAptFnIsNaN->Release();
    gpAptFnIsNaN = 0;
    gpAptFnUnescape->DestroyGCPointers();
    gpAptFnUnescape->Release();
    gpAptFnUnescape = 0;
    gpAptFnEscape->DestroyGCPointers();
    gpAptFnEscape->Release();
    gpAptFnEscape = 0;
    gpAptFnBoolean->DestroyGCPointers();
    gpAptFnBoolean->Release();
    gpAptFnBoolean = 0;
    gpAptFnASSetPropFlags->DestroyGCPointers();
    gpAptFnASSetPropFlags->Release();
    gpAptFnASSetPropFlags = 0;
    gpObjRegistrationFunc->DestroyGCPointers();
    gpObjRegistrationFunc->Release();
    gpObjRegistrationFunc = 0;
}

// ===========================================================================
// AptUpdateShutdown @0x82B0C170 -- tear down the Apt sim/update side (counterpart of
// AptUpdateInitialize): force the in-shutdown guard + drop the update latch, clean each
// value type's AS native-function table, predestroy the active target's animation
// director (as the current context), run the AS value-singleton teardown
// (AptValueShutdown), reap the zombie vector, free the saved-input-checkpoint vector
// node, run the GC's full clean, drain the deferred-release + zombie vectors, shut the
// interpreter down, and -- when the render side is already down -- run the shared common
// teardown.
//
// ARTIST forwards the quiet flag to the value teardown.
// ===========================================================================
void AptUpdateShutdown(int bQuiet)
{
    gAptActionInterpreter.bShutDown = true;
    gbAptUpdateInitDone = 0;   // dword_8324E50C = 0

    // Clean each value type's lazily-built AS native-function table (the console threads
    // r3 through the chain; each is a static void teardown).
    AptArray::CleanNativeFunctions();
    AptKey::CleanNativeFunctions();
    AptScriptColour::CleanNativeFunctions();
    AptCIH::CleanNativeFunctions();
    AptString::CleanNativeFunctions();
    AptError::CleanNativeFunctions();

    // Release what the first target's director owns, with that target as the current one on both sides.
    gpAptTargetTLS = gpAptTarget = gpAptTargetCurrent;
    if (gpAptTargetCurrent)
    {
        AptTarget* pSavedSim = gpAptTarget;
        gpAptTarget = gpAptTargetCurrent;
        SetTLSTarget(gpAptTargetCurrent);
        AptTarget* pSavedRender = gpAptTargetTLS;
        gpAptTargetTLS = gpAptTargetCurrent;
        SetTLSTarget(gpAptTargetCurrent);

        gpAptTargetCurrent->GetAnimationTarget()->PreDestroy();
        gpAptTargetCurrent->GetAnimationTarget()->CleanRemList();

        gpAptTargetTLS = pSavedRender;
        SetTLSTarget(pSavedRender);
        gpAptTarget = pSavedSim;
        SetTLSTarget(pSavedSim);
    }

    // The AS value-singleton teardown (mirror of AptValueInitialize).
    AptValueShutdown(bQuiet);

    // Reap every zombie this pass (the r3 result is the dead leftover carried into
    // AptGC::CleanAll below).
    AptUpdateZombieVector(true);

    // Destroy the saved-input checkpoints (dword_8324D810; the container's destructor 0x82AF83F8) and give the 28 bytes back.
    delete gpAptSavedInputCheckpoints;
    gpAptSavedInputCheckpoints = 0;   // dword_8324D810 = 0

    // The GC's full value-pool clean (the console r3 into it is the dead reap/Deallocate
    // leftover; CleanAll takes no args).
    AptGC::CleanAll();

    // Drain the shared common-init deferred-release vector (off_8324E51C), unconditional
    // (non-null on the live path).
    gpValuesToRelease->ReleaseValues();   // AptValueVector::ReleaseValues(off_8324E51C)

    // Free the per-target zombie vector (off_8324E528): item array (4*capacity) + 12-byte
    // header (family-(B) vector -- the +0 word / mnTop member holds the capacity).
    delete gpAptZombieVector;
    gpAptZombieVector = 0;   // off_8324E528 = 0

    // Shut the interpreter down once its values have been released.
    gAptActionInterpreter.shutdown();   // AptActionInterpreter::shutdown(&dword_8324E760)

    // When the render side is already down, run the shared common teardown too.
    if (!gbAptRenderInitDone)   // dword_8324E510
        AptCommonShutdown();
}

// ===========================================================================
// AptUpdateTarget @0x82B0DE80 -- tick ONE Apt target's movies as the current
// context, then restore the previous context.
//
// X360: v5 = off_8324E574 (save gpAptTarget); off_8324E574 = a1; TLS(unk_8324E814)
// = a1; AptUpdate(a2, a3, a4); off_8324E574 = v5; result = TLS(unk_8324E814) = v5.
// i.e. make pTarget the current context (the global slot + the per-thread TLS
// mirror GetTarget() reads), run the per-frame AptUpdate against it, then restore
// the previous context. Returns the EA TLS SetValue result (X360 r3).
//
// NB: only gpAptTarget (off_8324E574) + the TLS mirror are swapped here -- NOT the
// list head (off_8324E570) nor gpAptTargetTLS (off_8324E578); the asm touches only
// those two slots (unlike AptChangeTargetInstance, which sets ..E574 + ..E578). The
// console brackets nothing with a lock on this path.
//
// AptUpdate is the per-frame Apt sim tick, homed by its own (pending) TU; its
// recovered (a2,a3,a4) int args are forwarded verbatim. Declared extern here.
// ===========================================================================

// The per-thread current-target TLS mirror (unk_8324E814). Defined in
// AptGlobals.cpp; AptTarget.cpp publishes into the same slot.

// AptUpdateTarget @0x82B0DE80 (the context swap around the per-frame AptUpdate
// @0x82B0DB68) is homed in AptUpdate.cpp with the frame pacer; the duplicate body
// that briefly lived here is retired at the l2 merge.
