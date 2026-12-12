// ============================================================================
//  SDKs/EATech/Apt/Apt.cpp -- the EA APT middleware PUBLIC ENTRY POINTS.
//
//  This TU homes the Apt public C API entries the X360
//  build keeps out-of-line. Currently homed here:
//
//    AptLoadAnimation @ 0x82B07AC8  -- "load a movie onto a target path", the
//      entry CgsGui::AptAux::LoadFlashAnimation @0x82849080 calls with the
//      "_level%d" target. (The old BrnGuiAptRuntime PC stand-in that parsed the
//      level back out of the path and drove host movie slots is RETIRED; this
//      is the faithful engine body.)
// ============================================================================

#include "SDKs/EATech/include/Apt/Apt.h"

#include "SDKs/EATech/include/Apt/AptString/EAString.h"   // EAStringC (RAII string nodes)
#include "SDKs/EATech/include/Apt/AptTarget.h"            // gpAptTarget (the live target context)
#include "SDKs/EATech/include/Apt/AptLinker.h"            // AptLinker::Load (the per-target file linker)
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"    // AptValue (the call's arguments, toString)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h" // gAptActionInterpreter (stackPush, getVariable, callFunction)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h" // PushStaticData / PopStaticData (the call's register frame)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"   // _AptGetAnimationAtLevel (the _level0 root)
#include "SDKs/EATech/include/Apt/AptCIH.h"               // AptCIH (the root's AptValue base)

extern AptActionInterpreter gAptActionInterpreter;   // AptGlobals.cpp (&dword_8324E760)

// The BackgroundColour once-per-load latch (byte_8324D807; defined in
// SDKs/EATech/AptGlobals.cpp; set by the doFrameControls tag-5 arm).
extern unsigned char gbAptBackgroundColourSet;

// ----------------------------------------------------------------------------
// AptLoadAnimation @0x82B07AC8 -- queue a movie load onto a target path.
//
// X360 body, in order:
//   1. build the target-path string           (EAStringC::InitFromBuffer)
//   2. reset the BackgroundColour latch       (byte_8324D807 = 0)
//   3. build the movie-name string and STRIP a ".swf" suffix
//      (EAStringC::EndWithRemoveIgnoreCase -- Paradise movie names carry no
//      extension -- the X360 asm strips, so strip)
//   4. gpAptTarget->mpLinker->Load(&name, &target) -- the linker resolves the
//      target path ("_level%d") as an AS variable to the level's CIH
//      placeholder and links the (loading) AptFile onto it; AptUpdate's
//      per-frame mpLinker->Update() mounts it when the load completes.
//
// The X360's explicit EAStringC refcount choreography (an extra
// IncreaseInternalRefCount on the target before Load, manual
// DecreaseInternalRefCount on both nodes at the tail) balances Load's internal
// drop of the target node; this reconstruction keeps Load non-consuming (see
// the note at AptLinker::Load's tail), so plain RAII locals reproduce the same
// net refcounts. The console returns its final DecreaseInternalRefCount result
// (meaningless; every caller ignores it) -- returned as 1.
// ----------------------------------------------------------------------------
int AptLoadAnimation(const char* pName, const char* pTargetPath)
{
    EAStringC lTarget(pTargetPath);

    gbAptBackgroundColourSet = 0;

    EAStringC lName(pName);
    lName.EndWithRemoveIgnoreCase(".swf");

    gpAptTarget->mpLinker->Load(&lName, &lTarget);
    return 1;
}

// ----------------------------------------------------------------------------
// The C++ -> ActionScript call chain, ARTIST 0x82B07B80 .. 0x82B07DF8 (the four functions follow
// AptLoadAnimation 0x82B07AC8 in the image, in this order). The two Internal functions are
// file-local; VOpti is called out of line by Opti, and Internal out of line by VOpti.
// ARTIST takes no lock around the chain and asserts nothing in it.
//
// LINKAGE (D12 record, gui r51): the reference Apt source declares both Internal functions `static`
// (reference Apt.cpp:2066 / :2105), and in it each has more than one caller (the string variants
// AptCallFunctionV / AptCallFunction and AptCallMemberFunctionV are further callers; ARTIST's image has no
// other caller of either, so those would be unreferenced functions the linker dropped). ARTIST's two Internal functions are called
// out of line (0x82B07DA0 from VOpti, 0x82B07D48 from AptCallFunctionInternal) with one caller each. With
// `static` and a single caller the XDK inlines Internal into VOpti (200 B, VOpti 92 B exact -> 32.9), so
// the extern form stays as the verified baseline (FAKEMATCH: records the conflict, grants no exception).
// Round 52 wrote the four dead callers from the reference (AptCallFunctionV / AptCallFunction /
// AptCallMemberFunctionV / AptCallMemberFunction, string and member variants, no lock, no assert as in
// ARTIST's chain) with both Internal functions `static`, once before VOpti and once after Opti: VOpti stayed
// at 200 B / 32.9 in both placements (the XDK still inlines the static Internal into VOpti, and keeps its own
// copy for the other callers). The extra callers do not restore ARTIST's call, so they were not kept: they
// would be four unreferenced public functions with no ARTIST bytes.
// ----------------------------------------------------------------------------

// AptCallMemberFunctionInternal @0x82B07B80 -- push the arguments (last first) onto the
// interpreter's operand stack, look szName up on pThis (0 = the _level0 root), run it in a
// fresh register frame, hand back its result as a string when szReturnValue asks for it, and
// drop the result from the stack.
void AptCallMemberFunctionInternal(const char* szName, char* szReturnValue, AptValue* pThis, int nNumParams, AptValue** apArguments)
{
    if (pThis == 0)
    {
        pThis = static_cast<AptValue*>(_AptGetAnimationAtLevel(0));
    }

    for (int i = nNumParams - 1; i >= 0; --i)
    {
        gAptActionInterpreter.stackPush(apArguments[i]);
    }

    EAStringC strName(szName);
    AptValue* pFuncValue = gAptActionInterpreter.getVariable(pThis, 0, &strName, 1, 1, 0);

    AptValue** pFuncState = AptScriptFunctionBase::PushStaticData();
    gAptActionInterpreter.callFunction(pThis, pFuncValue, nNumParams, 0, 0);
    AptScriptFunctionBase::PopStaticData(pFuncState);

    if (szReturnValue != 0)
    {
        gAptActionInterpreter.stackAt(0)->toString(szReturnValue);
    }
    gAptActionInterpreter.stackPop();
}

// AptCallFunctionInternal @0x82B07CC0 -- resolve the object path szThisObject under the
// _level0 root (0 stays 0), then call szName on it.
void AptCallFunctionInternal(const char* szName, char* szReturnValue, const char* szThisObject, int nNumParams, AptValue** apArguments)
{
    AptValue* pThis = 0;

    if (szThisObject != 0)
    {
        EAStringC strObject(szThisObject);
        pThis = gAptActionInterpreter.getVariable(static_cast<AptValue*>(_AptGetAnimationAtLevel(0)), 0, &strObject, 1, 1, 0);
    }

    AptCallMemberFunctionInternal(szName, szReturnValue, pThis, nNumParams, apArguments);
}

// AptCallFunctionVOpti @0x82B07D58 -- read the nNumParams AptValue* arguments out of the
// va_list into a local array of up to 32 slots (ARTIST's frame holds 32), then call.
void AptCallFunctionVOpti(const char* szName, char* szReturnValue, const char* szThisObject, int nNumParams, va_list& varargs)
{
    AptValue* apValues[32];

    for (int i = 0; i < nNumParams; i++)
    {
        apValues[i] = va_arg(varargs, AptValue*);
    }

    AptCallFunctionInternal(szName, szReturnValue, szThisObject, nNumParams, apValues);
}

// AptCallFunctionOpti @0x82B07DB8 -- the variadic entry: start a va_list after nNumParams
// and forward to VOpti.
void AptCallFunctionOpti(const char* szName, char* szReturnValue, const char* szThisObject, int nNumParams, ...)
{
    va_list varargs;
    va_start(varargs, nNumParams);
    AptCallFunctionVOpti(szName, szReturnValue, szThisObject, nNumParams, varargs);
    va_end(varargs);
}
