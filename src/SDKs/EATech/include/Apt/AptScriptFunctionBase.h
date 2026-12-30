#pragma once

// ===========================================================================
// EATech Apt (ActionScript / Flash player) -- AptScriptFunctionBase.
//
// The shared base of the three ActionScript user-function value types:
//     AptScriptFunction1               (DefineFunction,  AptVFT_ScriptFunction1 = 34)
//     AptScriptFunction2               (DefineFunction2, AptVFT_ScriptFunction2 = 35)
//     AptScriptFunctionByteCodeBlock   (AptVFT_ScriptFunctionByteCodeBlock = 36)
//
// A script function is an AS *object* (it has named members + a prototype) that
// also carries the lexical/scope state needed to execute its compiled body: the
// character-instance handle it is bound to (mpCIH), the timeline animation it was
// defined on (mpParentAnim), and a snapshot of the enclosing call frame
// (mpCreatorScope) so closures resolve free variables. The compiled body itself
// (name / argument names / bytecode / constant pool) is supplied by the concrete
// subclass; this base owns only the scope machinery and the static frame-stack /
// register-array execution state.
//
// SHAPE recovered from the X360 ARTIST.XEX (no DecFIGS header is in
// scope for this class):
//     AptScriptFunctionBase::AptScriptFunctionBase   @ 0x82AF1030
//     AptScriptFunctionBase::CreateFrameStack        @ 0x82AF1260
//     AptScriptFunctionBase::RegisterReferences      @ 0x82AE27B0
//     AptScriptFunctionBase::DestroyGCPointers       @ 0x82AF1508
//     AptScriptFunctionBase::SetRegisterValue        @ 0x82AD6690
//     AptScriptFunctionBase::`scalar deleting destructor' @ 0x82AF5B08
//     ...(SetupBeforeExecution / CleanupAfterExecution / GetInScopeChain /
//        SetInLocalScope / ExistsInLocalScope / SetWhereExistsInScopeChain /
//        CreatingNestedFunction / InitializeStaticData / ShutdownStaticData are
//        the base's own TU; declared here so the subclasses + the interpreter can
//        call them by name -- their bodies land with class:AptScriptFunctionBase.)
//
// BASE: the ctor forwards to AptValueWithHash::AptValueWithHash(eType, 8) and then
// clears the AptObject class-flags word at +0x1C (rlwinm r10,r10,0,10,7 -- the same
// hasClass bitfield family AptObject owns); the `scalar deleting destructor' tears
// down through AptObject::~AptObject. So this derives from AptObject (a scriptable
// value), and the ctor's direct AptValueWithHash call is AptObject's trivial ctor
// inlined by the X360 compiler.
//
// LAYOUT (sizeof = 48 / 0x30, pinned by `operator delete(this, 48)` in the thunk):
//   AptObject base .................... 32 bytes (vtable + bitfield + AptNativeHash
//                                       + mClassFlags), ends at +0x20
//   mpCIH         AptValue* .......... +0x20  the bound character-instance handle
//                                              value ("CIH" in RegisterReferences)
//   mpParentAnim  AptValue* .......... +0x24  the timeline animation it was defined
//                                              on ("ParentAnim")
//   mpCreatorScope AptValue* .......... +0x28  the captured enclosing call frame
//                                              (an AptFrameStack value, "ParentScope")
//   mnFrameStackReserve uint16_t  +0x2C  set while a nested DefineFunction is
//                                              being built (read by CreateFrameStack)
//
// vtable object-type index is supplied by the subclass (li r4, 34/35/36 to the ctor).
//
// The execution state (the current frame stack + the flat register array) is PROCESS-WIDE, not
// per-instance: the X360 keeps it in .data globals (off_8324E3DC / off_8324E3D0 / dword_8324E3D4),
// modelled here as static members.
//
// This is vendor/SDK code reconstructed in its canonical home. Per
// CXX_NAMING_CONVENTIONS.md the EA SDK identifiers (AptScriptFunctionBase, the
// AptVFT_* index, GetRegisterValue, ...) are an external/middleware API and kept
// verbatim.
// ===========================================================================

#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptExport.h"

#include "SDKs/EATech/include/Apt/AptObject.h"             // AptObject base + AptVFT_*
#include "SDKs/EATech/include/Apt/AptString/EAString.h"    // EAStringC keys

class AptValue;
struct AptFrameStack;   // SDKs/EATech/include/Apt/AptFrameStack.h (the captured-scope value)

// The small {entries, count} pair AptScriptFunction*::GetConstantPool returns from
// the compiled-function record (the X360 returns it via a hidden two-dword result
// pointer; modelled here as a by-value POD).
struct AptConstantPool
{
    int32_t      mnCount;      // ARTIST first return word
    AptValue** mppEntries;   // ARTIST second return word
};

struct AptInitParmsT;

struct AptScriptFunctionBase : public AptObject
{
public:
    // The per-call execution state SetupBeforeExecution snapshots and
    // CleanupAfterExecution restores: the frame stack + flat register window that
    // were current before this function was entered. The interpreter stack-allocates
    // one of these per call (the X360 passes its address to both methods).
    struct SavedExecutionState
    {
        AptFrameStack* mpSavedFrameStack;   // +0x00  previous spFrameStack
        AptValue**     mpSavedRegisters;    // +0x04  previous spRegBlockCurrentFrameBase (the caller's window)
    };

    // ---- shared overridable script-function interface --------------------------
    // The three concrete function types each install their own vtable and override
    // these; the interpreter calls them through the AptScriptFunctionBase* it gets
    // back from a DefineFunction handler. Declared virtual here (the subclass
    // vtables differ only in these slots + the GC/teardown slots); the pseudocode
    // renders the calls direct, but three distinct overriding vtables prove they are
    // virtual. Bodies live in each subclass TU.
    // Duplicate the compiled function under a new character scope.
    virtual AptScriptFunctionBase* Duplicate(AptValue* pCIH) const = 0;
    virtual const char* GetName() const = 0;
    virtual int32_t GetNumArguments() const = 0;
    virtual void* GetByteCodeBase() const = 0;
    virtual int32_t GetByteCodeSize() const = 0;
    virtual AptConstantPool GetConstantPool() const = 0;

    // ---- per-call execution scaffolding (bodies in class:AptScriptFunctionBase) -
    // SetupBeforeExecution: snapshot the current frame stack + register window into
    // pSaved, install a fresh window, and pre-bind the registers this function's
    // declaration requests (the DefineFunction2 preload flags resolve this / super /
    // arguments / _root / _parent / _global). pArgScope is the path scope used to
    // resolve "arguments"; pPreloadThis / pPreloadArgs are pre-resolved overrides
    // (null -> resolve via findChild). The base version (@0x82AD6618) only does the
    // save/clear; AptScriptFunction2 (@0x82B02558) overrides with the full preload.
    // (The trailing args default so a plain save/clear caller -- e.g. the byte-code
    // block -- can invoke it with just the saved-state out parameter.)
    virtual void SetupBeforeExecution(SavedExecutionState* pSaved,
                                      AptValue* pArgScope = 0,
                                      AptValue* pPreloadThis = 0,
                                      AptValue* pPreloadArgs = 0);   // @0x82AD6618
    virtual void SetArgument(AptValue* pValue, int32_t nArgIndex) = 0;
    // CleanupAfterExecution: restore the frame stack (base @0x82AD6630) -- and, in
    // the AptScriptFunction2 override (@0x82AD6708), release this call's registers
    // and restore the saved register window -- from pSaved.
    virtual void CleanupAfterExecution(SavedExecutionState* pSaved);  // @0x82AD6630
    virtual void CreatingNestedFunction();  // @0x82AF12F0

    // ---- GC virtual overrides (this TU's base owns the scope-pointer marks) -----
    virtual void RegisterReferences();        // @0x82AE27B0
    virtual void DestroyGCPointers();         // @0x82AF1508

    // ---- scope / local-variable machinery (class:AptScriptFunctionBase) ---------
    // The current activation's local-variable frame: create it lazily (CreateFrameStack)
    // and query / mutate the lexical scope chain. SetArgument (in the subclasses)
    // calls CreateFrameStack when no frame is live yet.
    void      CreateFrameStack();             // @0x82AF1260
    APT_EXPORT bool      ExistsInLocalScope(const EAStringC& key);          // @0x82AE1938
    // GetInScopeChain -- the innermost frame's scope-chain lookup (the live frame stack, else the captured
    // creator scope). ARTIST holds no standalone copy: getVariable expands it (0x82B03544..0x82B03570).
    AptValue* GetInScopeChain(const EAStringC* pName);
    // SetWhereExistsInScopeChain -- overwrite the binding of pName in the innermost frame chain that already holds it
    // (the live frame stack, else the captured creator scope); expanded in setVariable (0x82B031xx).
    bool      SetWhereExistsInScopeChain(const EAStringC* pName, AptValue* pValue);
    APT_EXPORT AptValue* GetInScopeChain(const EAStringC& key);            // @0x82AE1990
    APT_EXPORT void      SetInLocalScope(const EAStringC& key, AptValue* pValue);  // @0x82AF52C0
    APT_EXPORT bool      SetWhereExistsInScopeChain(const EAStringC& key, AptValue* pValue);  // @0x82AF5308

    // Store pValue into flat register slot nRegister (the AS "register" file the
    // bytecode addresses), growing the live-register high-water mark. @0x82AD6690
    static void SetRegisterValue(int32_t nRegister, AptValue* pValue);

    // Read flat register slot nRegister (the symmetric read side of SetRegisterValue;
    // the tiny indexed accessor the console inlines -- stackPushIndirect resolves an
    // AptVFT_Register value through it). No bounds check (matches the console).
    static AptValue* GetRegisterValue(int32_t nRegister);

    // ---- static execution-state lifetime ---------------------------------------
    // Allocate (nRegisterCount) the flat register window from the operand-stack pool
    // (the console reads the count from the AptInitParmsT it is passed).
    static void InitializeStaticData(const AptInitParmsT& rParms);   // @0x82AE26C0
    static void ShutdownStaticData();         // @0x82AE2758

    // PopStaticData (PS3 @0x7E0AB8) -- pop the current register-block frame back to
    // pSavedBase (the saved arg-heap pointer): Release each slot in the current frame +
    // reset it to undefined, then move the base to pSavedBase and set the count to span
    // [pSavedBase, oldBase). Verified from the PS3 asm: the base is the console method's
    // `this` (the void* arg is unused); the per-slot call is Release (vtable slot 1).
    static void PopStaticData(void* pSavedBase);

    // PushStaticData (PS3 @0x7E0A90) -- start a new (empty) register-block frame: return
    // the current base as the restore point, advance the base past the current frame
    // (base += count), and zero the count. The caller saves the returned base and later
    // hands it to PopStaticData to pop back. (The inverse of PopStaticData.)
    static AptValue** PushStaticData();

    AptValue* GetCIH() const          { return mpCIH; }
    // Raw mpCIH write (no ref-count change) -- the console callFunction reduced path drops a
    // dead-bound function's CIH via an explicit Release + this raw store to the pinned EmptyCIH.
    void      SetCIH(AptValue* pCIH)  { mpCIH = pCIH; }
    AptFrameStack* GetParentScope() const  { return mpCreatorScope; }
    // +0x24 ParentAnim accessor (the global-object frame the interpreter's variable
    // fallback resolves _level / global members through -- getVariable @0x82B03430
    // reads it as *(mpCurrentFunction+36)).
    AptValue* GetParentAnim() const   { return mpParentAnim; }
    // Raw write; the callers move the zombie count and the reference (ARTIST 0x82B01E50, 0x82AF279C).
    void      SetParentAnim(AptValue* pParentAnim) { mpParentAnim = pParentAnim; }

    // The current live local-variable frame stack (off_8324E3DC); the interpreter's
    // scope-chain walkers consult it before falling back to mpCreatorScope.
    static AptFrameStack* GetActiveFrameStack() { return spFrameStack; }

protected:
    // ctor @0x82AF1030 -- chain to AptObject(eType, 8), bind to pCIH, derive the
    // owning animation, and (when pCallContext is non-null) snapshot the live frame
    // stack as the enclosing scope. bMakePrototype builds + installs a fresh
    // AptPrototype object member.
    AptScriptFunctionBase(AptVirtualFunctionTable_Indices eType,
                          AptValue* pCallContext,
                          AptValue* pCIH,
                          bool      bMakePrototype);

    // copy ctor @0x82B00E90 -- duplicate rOther's scope state (proto / __proto__ /
    // parent scope) while re-binding to pCIH. Used by the subclass Duplicate paths.
    AptScriptFunctionBase(AptVirtualFunctionTable_Indices eType,
                          const AptScriptFunctionBase& rOther,
                          AptValue* pCIH);

    // Empty and header-inline: ARTIST has no out-of-line copy, its own deleting destructor
    // (0x82AF5B08) and AptScriptFunction2's (0x82AF5BF0) go straight to ~AptObject.
    virtual ~AptScriptFunctionBase() {}

    // Its own, as every class of the family has one: ARTIST 0x82AF1208 stands between the constructor (0x82AF1030) and
    // CreateFrameStack (0x82AF1260), and only this class's deleting destructor (0x82AF5B08) calls it.
    static void  operator delete(void* p, size_t size);

    friend class AptActionInterpreter;   // reads mpParentAnim directly (ARTIST 0x82B03310, 0x82B0361C)
    friend class AptCIH;                 // queueClipEvents takes the address of mpCIH (ARTIST 0x82AF26E8)

    // +0x20 -- the bound character-instance-handle value (AddRef'd; "CIH").
    AptValue* mpCIH;
    // +0x24 -- the timeline animation this function was defined on ("ParentAnim").
    AptValue* mpParentAnim;
    // +0x28 -- the captured enclosing call frame ("ParentScope"); null at top level.
    AptFrameStack* mpCreatorScope;
    // +0x2C -- reusable hash capacity from the last activation.
    uint16_t  mnFrameStackReserve;

public:
    // ARTIST 0x82AF1058..0x82AF1080 stores the native scope fields at these offsets.
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(AptScriptFunctionBase, mpCIH) == 0x20), "ARTIST CIH");
        CGS_STATIC_ASSERT((offsetof(AptScriptFunctionBase, mpParentAnim) == 0x24), "ARTIST parent animation");
        CGS_STATIC_ASSERT((offsetof(AptScriptFunctionBase, mpCreatorScope) == 0x28), "ARTIST parent scope");
        CGS_STATIC_ASSERT((offsetof(AptScriptFunctionBase, mnFrameStackReserve) == 0x2C), "ARTIST frame stack reserve");
        CGS_STATIC_ASSERT((sizeof(AptScriptFunctionBase) == 0x30), "ARTIST script function base");
    }

protected:

    // ---- process-wide AS execution state (X360 .data globals) ------------------
    // The current local-variable frame stack (off_8324E3DC); CreateFrameStack
    // installs it and SetArgument inserts into its locals.
    static AptFrameStack* spFrameStack;
    // The AS register BLOCK (names are the PS3-authoritative statics of this class):
    //   spRegBlockBase             (dword_8324E3CC) -- the fixed heap anchor: the start
    //                              of the one flat block InitializeStaticData allocates
    //                              (ShutdownStaticData frees through it).
    //   spRegBlockCurrentFrameBase (off_8324E3D0)   -- the MOVING current-frame window
    //                              base into that block. SetRegisterValue/GetRegisterValue
    //                              index the current window through it; PushStaticData
    //                              advances it past the live window; PopStaticData pops it
    //                              back to a saved base (releasing the window's values).
    //   snRegBlockCurrentFrameCount(dword_8324E3D4) -- the live slot count of the current
    //                              window (SetRegisterValue's high-water mark).
    //   snRegisterBlockSize        (dword_8324E3D8) -- the allocated slot capacity.
    // NOTE (reconciliation 2026-07-01): earlier reconstructions carried the SAME two
    // console globals under invented names -- `spRegisters`/`snRegisterCount` here and
    // `gAptParseArgHeapPtr`/`gAptParseArgHeapCount` in AptGlobals (both commented
    // off_8324E3D0/dword_8324E3D4) -- so the register writes and the frame push/pop
    // operated on DIFFERENT C++ variables. Unified under the PS3 symbol names.
    static AptValue**     spRegBlockBase;
    static AptValue**     spRegBlockCurrentFrameBase;
    static int32_t        snRegBlockCurrentFrameCount;
    static int32_t        snRegisterBlockSize;
};
