#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptComponentList.h"  // AptComponentList (complete type)

#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT, Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (dynamic assert messages)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h" // CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Containers/CgsHash.h"         // CgsContainers::CgsHash::CalculateHash
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"        // AptString::Create
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"       // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"         // AptFloat::Create
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"       // AptBoolean::Create
#include "SDKs/EATech/include/Apt/AptValueFactory.h"           // AptValueFactory::CreateArray
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"         // AptNativeFunction (Initialize's psMethod_* wrappers)
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h" // AptIsDeferredVectorFull
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"       // gAptActionInterpreter (getVariable/callFunction)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"      // Push/PopStaticData (the call register frame)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"         // AptGetAnimationAtLevel (root-scope object resolve)
#include "SDKs/EATech/include/Apt/AptCIH.h"                     // AptGetAnimationAtLevel's AptCIH -> AptValue

extern AptActionInterpreter gAptActionInterpreter;   // AptGlobals.cpp (&dword_8324E760)

#include <cstring>   // strncpy
#include <cstdlib>   // atof
#define CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptCommunicator.cpp"

// ============================================================================
// CgsGui::AptCommunicator - reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// De-optimization notes (applied throughout):
//   * The Begin/Fire/EndAssert + BasePriorityQueue::Clear + indirect-call triplet the
//     X360 emits for each assert is the inlined CGS_ASSERT machinery (the indirect
//     call through off_82000D08 is the StrStreamBase::operator<< the buffered message
//     flows through). Plain-string asserts fold to CGS_ASSERT(cond,"msg"); the asserts
//     that stream a value are kept as an explicit CgsDev::StrStream build, matching the
//     X360 dynamic-message form.
//   * `EAStringC lScratch;  pValue->toString(&lScratch);  ...  /*dtor*/` is the codegen
//     the X360 shows as `v[0]=&unk_82F72FF8 (the empty-string sentinel); toString(v);
//     ...; EAStringC::DecreaseInternalRefCount(v[0])`. Reconstructed as a plain local.
//   * The `while(*p++) ; len = p-s-1; CalculateHash(s,len)` strlen-then-hash idiom is
//     kept as CalculateHash with an explicit length (CalculateHash takes char*,len).
//   * The packed AptValue type/flag tests `(w & 0x7F)==N`, `((w<<25)>>25)==N`,
//     `(w>>27)&1` read getVtblIndex()/getIsDefined() through the named bitfield, not
//     raw offsets.
//   * Per-frame debug logging gated on `CgsDev::Message::gxMessageFilterFlags & 1`
//     streams through CgsDev::Log::gpDebugPrint (`*gpDebugPrint << ...`).
//
// Callee homes (2026-07-05: the whole TU is now self-contained bar one debug gate):
//   AptExtObject::GetParam(int)                  - HOMED (AptExtObject.cpp @0x82ADC270).
//   FindAptComponent(AptValue*)                  - HOMED below (X360 sub_8284A0B8).
//   AddNewAptComponent(AptValue*, const char*)   - HOMED below (X360 0x82849B88).
//   Initialize / CalculateReservedVariableHashes - HOMED below (0x8285F0D8 / 0x8284A1F8).
//   AptCallFunctionOpti(...)                     - HOMED below (anonymous namespace).
// gbLogGuiAudioTriggers (X360 byte_82FB5098) - GUI-audio debug log gate. This TU is its
// only reader, so the byte is HOMED here (default false == the X360 cold-boot .data
// value); a debug TU that later claims ownership can extern this definition.
// ============================================================================

class AptArray;
bool gbLogGuiAudioTriggers = false;   // X360 byte_82FB5098 (cold-boot default 0)

namespace
{
    // The C++->AS call chain the X360 reaches as
    // AptCallFunctionOpti("UpdateAll", 0, "gAptCommunicator", 1, lpArray). HOMED 2026-07-04
    // from the console chain Opti @0x82B07DB8 -> VOpti @0x82B07D58 -> Internal @0x82B07CC0 ->
    // MemberFunctionInternal @0x82B07B80, now that AptActionInterpreter::callFunction executes
    // real script functions (AptInterp_ExecuteScriptFunction). Opti is the console varargs
    // entry; VOpti is its PPC va_list marshalling layer (both homed below as their own
    // functions, preserving the real Opti -> VOpti -> Internal chain). This build's sole call
    // is numArgs=1 with one already-resolved AptArray, so VOpti's va_list walk reduces to
    // packing that single slot (see its note).

    // AptCallMemberFunctionInternal @0x82B07B80 -- push the numArgs args onto the interpreter's
    // operand stack, resolve lpacFunction as a member of lpObject, invoke it via callFunction,
    // pop the register frame + discard the result.
    void AptCallMemberFunctionInternal(const char* lpacFunction, int liThisArg,
                                       AptValue* lpObject, int liNumArgs, AptValue** lppArgs)
    {
        if (lpObject == 0)
            lpObject = static_cast<AptValue*>(AptGetAnimationAtLevel(0));

        // Push the call arguments (console loops i = numArgs-1 .. 0, AddRef'ing each).
        for (int liArg = liNumArgs - 1; liArg >= 0; --liArg)
        {
            gAptActionInterpreter.stackPush(lppArgs[liArg]);
        }

        // Resolve the named method on the object, run it through a fresh register frame.
        EAStringC   lFuncName(lpacFunction);   // InitFromBuffer; dtor = DecreaseInternalRefCount
        AptValue*   lpFunc      = gAptActionInterpreter.getVariable(lpObject, 0, &lFuncName, 1, 1, 0);
        AptValue**  lpSavedBase = AptScriptFunctionBase::PushStaticData();
        gAptActionInterpreter.callFunction(lpObject, lpFunc, liNumArgs, 0, 0);
        AptScriptFunctionBase::PopStaticData(lpSavedBase);
        // (liThisArg != 0 -> the console sub_82AFCFC8 this-arg cleanup; not taken for the
        //  UpdateAll call, whose thisArg is 0 -- left un-homed until a thisArg!=0 caller needs it.)
        (void)liThisArg;
        gAptActionInterpreter.stackSafePop(1);   // AptValue::_Pop -- discard the call result
    }

    // AptCallFunctionInternal @0x82B07CC0 -- resolve lpacObject (a name) to an AS value in the
    // level-0 root scope, then invoke lpacFunction on it.
    void AptCallFunctionInternal(const char* lpacFunction, int liThisArg,
                                 const char* lpacObject, int liNumArgs, AptValue** lppArgs)
    {
        AptValue* lpObject = 0;
        if (lpacObject != 0)
        {
            EAStringC lObjName(lpacObject);
            AptValue* lpRoot = static_cast<AptValue*>(AptGetAnimationAtLevel(0));
            lpObject = gAptActionInterpreter.getVariable(lpRoot, 0, &lObjName, 1, 1, 0);
        }
        AptCallMemberFunctionInternal(lpacFunction, liThisArg, lpObject, liNumArgs, lppArgs);
    }

    // AptCallFunctionVOpti @0x82B07D58 -- the console's PPC va_list marshalling layer: walk
    // the variadic argument list, pack liNumArgs AptValue* into a local array, and forward to
    // AptCallFunctionInternal. The raw-PPC va_list pointer math (align-to-8 slot walk + low-
    // word read) is untranslatable ABI on x64 and is NOT transcribed; this build's sole caller
    // (AptCallFunctionOpti below) passes numArgs==1 with one already-resolved AptArray, so the
    // marshalling reduces to packing that single pre-resolved slot -- the faithful x64
    // reduction of the console array build. (No <cstdarg> va_arg: the one arg is already in
    // hand.)
    void AptCallFunctionVOpti(const char* lpacFunction, int liThisArg,
                              const char* lpacObject, int liNumArgs, AptArray* lpArgs)
    {
        AptValue* lapArgSlot[1];
        lapArgSlot[0] = reinterpret_cast<AptValue*>(lpArgs);
        AptCallFunctionInternal(lpacFunction, liThisArg, lpacObject, liNumArgs, lapArgSlot);
    }

    // AptCallFunctionOpti @0x82B07DB8 -- the console varargs entry that builds the va_list and
    // tail-calls VOpti. This build takes the single AptArray directly (numArgs==1), so it
    // forwards straight to AptCallFunctionVOpti (the real console Opti -> VOpti chain).
    void AptCallFunctionOpti(const char* lpacFunction, int liThisArg,
                             const char* lpacObject, int liNumArgs, AptArray* lpArgs)
    {
        AptCallFunctionVOpti(lpacFunction, liThisArg, lpacObject, liNumArgs, lpArgs);
    }
}

namespace CgsGui
{
    // ----- static-data definitions (the X360 file-static class members) -----
    AptComponentList AptCommunicator::mAptComponentList;
    s32              AptCommunicator::miNumUsedKeyValues    = 0;
    u32              AptCommunicator::muNumActivecomponents = 0;
    s32              AptCommunicator::miMaxNumUsedKeyValues = 0;
    KeyValue         AptCommunicator::maKeyValuePool[AptCommunicator::KI_MAX_KEYVALUES];
    AptValue*        AptCommunicator::mpAptInternalCommunicator = 0;
    bool             AptCommunicator::mbCircleButtonAsSelect    = false;
    GuiEventQueueBase<18432, 16> AptCommunicator::mOutAptTriggerEvents;
    // ⭐ RECOVERED FROM THE IMAGE 2026-08-29 (was `{ 0 }` -- see the corrected banner in
    // the header). CalculateReservedVariableHashes @0x8284A1F8 walks a 9-entry POINTER
    // table at .rodata 0x82F33144 (`lis r11,0x82F3 / addi r29,r11,0x3144 / lwzx r11,r31,r29`,
    // loop bound `cmpwi r31,36` == 9 * 4). Each pointer and its string were read out of the
    // unpacked image; entry 9 is 0xFFFFFFFF, i.e. the table really is 9 long:
    //   0x82052198 "_x"        0x820522A8 "_y"        0x820E0574 "_width"
    //   0x820E056C "_height"   0x8204F668 "_visible"  0x820E0560 "_rotation"
    //   0x820E0558 "_alpha"    0x82073494 "_xscale"   0x8207348C "_yscale"
    // ⭐ INDEPENDENT CORROBORATION: index 4 is "_visible", and 4 is exactly the one
    // BOOLEAN arm of UpdateComponentReserved's switch (every other index creates an
    // AptFloat). The order also matches the LegacySrc RESERVEDAPTVARIABLES enum
    // (X, Y, WIDTH, HEIGHT, VISIBLE, ROTATION, ALPHA + the two BP-era additions, which
    // this table names as _xscale / _yscale).
    const char* AptCommunicator::mpacReservedVariableNames[AptCommunicator::KI_NUM_RESERVED_VARIABLES] =
    {
        "_x", "_y", "_width", "_height", "_visible", "_rotation", "_alpha", "_xscale", "_yscale",
    };
    u32         AptCommunicator::mauReservedVariablesHashes[AptCommunicator::KI_NUM_RESERVED_VARIABLES] = { 0 };

    // @ dword_8305A6E0..8305A6F4 - the cached native-function wrappers Initialize fills.
    AptValue* AptCommunicator::psMethod_SendAptEvent            = 0;
    AptValue* AptCommunicator::psMethod_SendAptSoundEvent       = 0;
    AptValue* AptCommunicator::psMethod_SetCommunicationObject  = 0;
    AptValue* AptCommunicator::psMethod_GetComponentData        = 0;
    AptValue* AptCommunicator::psMethod_GetPlatformString       = 0;
    AptValue* AptCommunicator::psMethod_GetCircleButtonAsSelect = 0;

    // The packed AptValue type/flag word bit the apt value tests use (mbIsDefined,
    // bit 4 from the MSB of mValueBitfield == `>> 27 & 1`).
    static const u32 KU_APT_DEFINED_FLAG_MASK = 1u << 27;

    // DWARF CgsAptCommunicator.cpp:96; the body is empty (ARTIST has no standalone copy, the deleting destructor
    // 0x8284E370 expands it: vtable store, then ~AptExtObject).
    AptCommunicator::~AptCommunicator()
    {
    }

    // ========================================================================
    // GetName  @ 0x82849860
    // ========================================================================
    const char* AptCommunicator::GetName()
    {
        return "CAptCommunicator";
    }

    // ========================================================================
    // Initialize  @ 0x8285F0D8  (AptExtObject::Initialize override)
    //
    // AptRegisterExtension @0x82AF7330 virtual-calls this right after GetName():
    // wrap each of the 6 sMethod_* natives in an AptNativeFunction (cached in the
    // psMethod_* globals, dword_8305A6E0..F4) and SetFunction it onto this
    // extension's member hash under its ActionScript name; then Construct the
    // out-trigger queue (unk_8305A960) and precompute the reserved-name hashes.
    // ========================================================================
    void AptCommunicator::Initialize()
    {
        psMethod_SendAptEvent = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_SendAptEvent));
        SetFunction("SendAptEvent", psMethod_SendAptEvent);

        psMethod_SendAptSoundEvent = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_SendAptSoundEvent));
        SetFunction("SendAptSoundEvent", psMethod_SendAptSoundEvent);

        psMethod_SetCommunicationObject = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_SetCommunicationObject));
        SetFunction("SetCommunicationObject", psMethod_SetCommunicationObject);

        psMethod_GetComponentData = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_GetComponentData));
        SetFunction("GetComponentData", psMethod_GetComponentData);

        psMethod_GetPlatformString = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_GetPlatformString));
        SetFunction("GetPlatformString", psMethod_GetPlatformString);

        psMethod_GetCircleButtonAsSelect = AptExtObject::CreateNewAptFunction(
            reinterpret_cast<AptExtFunctionPtr>(&sMethod_GetCircleButtonAsSelect));
        SetFunction("GetCircleButtonAsSelect", psMethod_GetCircleButtonAsSelect);

        // ARTIST 0x8285F0D8 ends here: it pins nothing against the Apt GC (no setGCRoot call between the last
        // SetFunction at 0x8285F1D8 and the queue's Construct); the PC-era pins of this extension and its six
        // wrappers are not part of the console's body.
        mOutAptTriggerEvents.Construct();
        CalculateReservedVariableHashes();
    }

    // ========================================================================
    // CalculateReservedVariableHashes  @ 0x8284A1F8
    //
    // Precompute the reserved-variable name hashes. The literal name table is now
    // recovered from the image (0x82F33144, 9 entries -- see the definition above), so
    // this loop produces the console's nine live hashes rather than nine zeros.
    // The console asserts on a null entry (CgsAptCommunicator.cpp:934, `li r5,0x3A6` at
    // 0x8284A238) and then hashes it anyway; the null branch below cannot be taken with
    // the real table and is kept only as the same tripwire.
    // ========================================================================
    void AptCommunicator::CalculateReservedVariableHashes()
    {
        // DWARF CgsAptCommunicator.cpp:931 liIndex is the only local; ARTIST asserts the entry (0x8284A234, line 934)
        // and then hashes it with no null arm (0x8284A24C..0x8284A278), reloading the table slot for the hash.
        for (s32 liIndex = 0; liIndex < KI_NUM_RESERVED_VARIABLES; ++liIndex)
        {
            CGS_ASSERT_AT(mpacReservedVariableNames[liIndex] != 0, "mpacReservedVariableNames[liIndex]",
                          CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 934);
            mauReservedVariablesHashes[liIndex] = CgsContainers::CgsHash::CalculateHash(
                mpacReservedVariableNames[liIndex], static_cast<int>(std::strlen(mpacReservedVariableNames[liIndex])));
        }
    }

    // ========================================================================
    // FindAptComponent(AptValue*)  @ sub_8284A0B8  (DWARF cpp:808)
    //
    // The movieclip-ref overload: linear-scan the registered components' bound
    // references (mapComponentReference) for POINTER equality; -1 on miss.
    // ========================================================================
    s32 AptCommunicator::FindAptComponent(AptValue* lpComponentReference)
    {
        // DWARF CgsAptCommunicator.cpp:810 lStrStream (streamed assert, ARTIST 0x8284A0D0 / line 810), :812
        // lnComponent, :814 luIndex; GetAptValue's asserts are CgsAptCommunicator.h:166 / :167.
        CGS_ASSERT_STREAM_AT(lpComponentReference != 0,
                             "Invalid component reference sent to AptCommunicator::FindAptComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 810);

        s32 lnComponent = -1;
        for (u32 luIndex = 0; luIndex < muNumActivecomponents; ++luIndex)
        {
            if (mAptComponentList.GetAptValue(luIndex) == lpComponentReference)
            {
                lnComponent = luIndex;
                break;
            }
        }
        return lnComponent;
    }

    // ========================================================================
    // AddNewAptComponent  @ 0x82849B88  (DWARF cpp:721)
    //
    // Register a new component (an ONLOAD event's movieclip + name): seed the next
    // slot's hashed name (from the component name) + hashed reference name (from the
    // movieclip's toString rendering), clear its used-data count, bind the reference,
    // duplicate-check the hashed-name table (debug log on a match), store the name
    // text, and bump the active count.
    // ========================================================================
    s32 AptCommunicator::AddNewAptComponent(AptValue* lpComponentReference, const char* lpcName)
    {
        // DWARF CgsAptCommunicator.cpp:723 / :724 / :725 lStrStream (the three streamed asserts, ARTIST 0x82849BD0 /
        // 0x82849C30 / 0x82849C90), :727 lReferenceName (AptNativeString), :730 luHashedName, :731 luHashedRefName,
        // :740 luIndex; the loop's only asserts are GetHashedName's own (CgsAptCommunicator.h:182 / :183).
        CGS_ASSERT_STREAM_AT(muNumActivecomponents < static_cast<u32>(AptComponentList::KU_MAX_COMPONENTS),
                             "Trying to add too many components in AptCommunicator::AddNewAptComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 723);
        CGS_ASSERT_STREAM_AT(lpComponentReference != 0,
                             "Invalid component reference in AptCommunicator::AddNewAptComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 724);
        CGS_ASSERT_STREAM_AT(lpcName != 0, "Invalid name sent to AptCommunicator::AddNewAptComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 725);

        // Render the movieclip reference to text (its AS path) for the reference hash.
        EAStringC lReferenceName;
        lpComponentReference->toString(&lReferenceName);

        u32 luHashedName = CgsContainers::CgsHash::CalculateHash(lpcName, static_cast<int>(std::strlen(lpcName)));
        u32 luHashedRefName = CgsContainers::CgsHash::CalculateHash(
            lReferenceName.GetBuffer(), static_cast<int>(std::strlen(lReferenceName.GetBuffer())));

        mAptComponentList.SetHashedName(muNumActivecomponents, luHashedName);
        mAptComponentList.SetHashedReferenceName(muNumActivecomponents, luHashedRefName);
        mAptComponentList.SetUsedData(muNumActivecomponents, 0);
        mAptComponentList.SetAptValue(muNumActivecomponents, lpComponentReference);

        // Duplicate-name debug check against the already-registered components.
        for (u32 luIndex = 0; luIndex < muNumActivecomponents; ++luIndex)
        {
            if (mAptComponentList.GetHashedName(luIndex) == mAptComponentList.GetHashedName(muNumActivecomponents)
                && (CgsDev::Message::gxMessageFilterFlags & 1))
            {
                *CgsDev::Log::gpDebugPrint
                    << "Component "
                    << lpcName
                    << " is being added but already exists in our List\n";
            }
        }

        mAptComponentList.SetName(muNumActivecomponents, lpcName);
        return muNumActivecomponents++;
    }

    // ========================================================================
    // FindAptComponent(const char*)  @ 0x82849F48
    //
    // Hash the name and scan the registered components' hashed-name table for a match.
    // ========================================================================
    s32 AptCommunicator::FindAptComponent(const char* lpacName)
    {
        // DWARF CgsAptCommunicator.cpp:781 lStrStream (the streamed assert, ARTIST 0x82849F60), :783 lnComponent,
        // :785 luHashedNameKey, :786 luIndex; GetHashedName's own asserts are CgsAptCommunicator.h:182 / :183.
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name sent to AptCommunicator::FindAptComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 781);

        s32 lnComponent = -1;
        const u32 luHashedNameKey = CgsContainers::CgsHash::CalculateHash(
            lpacName, static_cast<int>(std::strlen(lpacName)));

        for (u32 luIndex = 0; luIndex < muNumActivecomponents; ++luIndex)
        {
            if (mAptComponentList.GetHashedName(luIndex) == luHashedNameKey)
            {
                lnComponent = luIndex;
                break;
            }
        }
        return lnComponent;
    }

    // ========================================================================
    // GetComponentNameForHash  @ 0x824EAD38
    //
    // Debug helper (BrnGui::GuiCacheDebugComponent::ShowAptComponentGuiCacheStatus
    // calls it): linear-scan the registered components' hashed-name table for luHash
    // and return that component's stored name text; "Unknown" on a miss. Reads only
    // the static mAptComponentList -- the X360 walks mauHashedName (@dword_830419A0,
    // the instance's +0x8400) against the array end (@dword_83041DA0) and, on a match
    // at index i, returns maacName[i] (@unk_830422A0 + 256*i). The per-iteration
    // component-index bounds asserts are the inlined CgsAptCommunicator.h:182/183 pair.
    // ========================================================================
    const char* AptCommunicator::GetComponentNameForHash(u32 luHash)
    {
        for (s32 liComponent = 0; liComponent < AptComponentList::KU_MAX_COMPONENTS; ++liComponent)
        {
            // GetHashedName carries the CgsAptCommunicator.h:182 / :183 asserts itself (header-inline).
            if (mAptComponentList.GetHashedName(liComponent) == luHash)
            {
                return mAptComponentList.GetName(liComponent);
            }
        }
        return "Unknown";
    }

    // ========================================================================
    // sMethod_GetPlatformString  @ 0x82849950
    // ========================================================================
    AptValue* AptCommunicator::sMethod_GetPlatformString(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        return AptString::Create("xbox");
    }

    // ========================================================================
    // sMethod_GetCircleButtonAsSelect  @ 0x82849960
    // ========================================================================
    AptValue* AptCommunicator::sMethod_GetCircleButtonAsSelect(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Calling Get Circle Button as Select\n";
        }
        return AptBoolean::Create(mbCircleButtonAsSelect == true);
    }

    // ========================================================================
    // sMethod_SetCommunicationObject  @ 0x82849870
    //
    // Param 0 must be an apt Object value (getVtblIndex()==AptVFT_Object==19) and be
    // defined; bind it as the internal communicator.
    // ========================================================================
    AptValue* AptCommunicator::sMethod_SetCommunicationObject(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        // DWARF CgsAptCommunicator.cpp:297 lpFirstParam, :299 lStrStream; the streamed assert is ARTIST 0x828498C0
        // and the validity test is DWARF's AptValue::isObject call.
        AptValue* lpFirstParam = AptExtObject::GetParam(0);   // homed: AptExtObject.cpp @0x82ADC270

        CGS_ASSERT_STREAM_AT(lpFirstParam != 0 && lpFirstParam->isObject(),
                             "Invalid Communicator sent to SetCommunicationObject",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 299);

        mpAptInternalCommunicator = lpFirstParam;
        return AptInteger::Create(0);
    }

    // ========================================================================
    // UpdateAllComponents  @ 0x828499D0
    //
    // Collect each dirty component's bound reference into a temporary vector, hand it
    // to Flash via AptCallFunctionOpti("UpdateAll"), then clear the per-frame dirty
    // flags and reset the key/value pool counter.
    // ========================================================================
    void AptCommunicator::UpdateAllComponents()
    {
        // DWARF CgsAptCommunicator.cpp:619..638 lists exactly these four locals and the three AptComponentList
        // calls; the only asserts of ARTIST 0x828499D0 are the accessors' own (CgsAptCommunicator.h:174 / :175,
        // :166 / :167, :215 / :216), so the loops carry none of their own.
        AptValue* lapComponentsToUpdate[AptComponentList::KU_MAX_COMPONENTS];
        u32       luNumComponentsToUpdate = 0;
        u32       luIndex = 0;

        if (muNumActivecomponents != 0)
        {
            // maiNumUsedData doubles as the per-frame "dirty" flag (non-zero == dirty).
            for (; luIndex < muNumActivecomponents; ++luIndex)
            {
                if (mAptComponentList.GetUsedData(luIndex) != 0)
                {
                    lapComponentsToUpdate[luNumComponentsToUpdate++] = mAptComponentList.GetAptValue(luIndex);
                }
            }

            if (luNumComponentsToUpdate != 0)
            {
                AptArray* lpUpdateArray = AptValueFactory::CreateArray(luNumComponentsToUpdate, lapComponentsToUpdate);
                // AptCallFunctionOpti -- homed above (the Opti -> VOpti -> Internal chain).
                AptCallFunctionOpti("UpdateAll", 0, "gAptCommunicator", 1, lpUpdateArray);
            }
        }

        // Clear the per-frame dirty flags on every active component.
        for (luIndex = 0; luIndex < muNumActivecomponents; ++luIndex)
        {
            mAptComponentList.SetUsedData(luIndex, 0);
        }

        miNumUsedKeyValues = 0;
    }

    // ========================================================================
    // RemoveExpiredAptComponent  @ 0x82851818
    //
    // The Apt OnUnload callback passes the movieclip value that is leaving the display
    // tree. Remove the matching component registration by compacting the last active
    // component into its slot, preserving the fixed-size component list semantics.
    // ========================================================================
    void AptCommunicator::RemoveExpiredAptComponent(AptValue* lpAptValue)
    {
        // DWARF CgsAptCommunicator.cpp:841 luIndex; the only asserts of ARTIST 0x82851818 are GetAptValue's own
        // (CgsAptCommunicator.h:166 / :167, 0x82851864 / 0x82851888).
        for (u32 luIndex = 0; luIndex < muNumActivecomponents; ++luIndex)
        {
            if (mAptComponentList.GetAptValue(luIndex) == lpAptValue)
            {
                mAptComponentList.MoveComponent(muNumActivecomponents - 1, luIndex);
                --muNumActivecomponents;
                return;
            }
        }
    }

    // ========================================================================
    // UpdateComponent  @ 0x82850958
    //
    // Mirror one (key,value) text pair onto the named component's bound reference:
    //   - find the component by name; require its bound AptValue to be defined.
    //   - hash the key; if the component already stores that key, overwrite its value.
    //   - otherwise allocate a fresh KeyValue from the pool (asserting capacity).
    // The large gxMessageFilterFlags-gated block is the X360 debug dump emitted when
    // the pool is exhausted; reconstructed faithfully as logging + the capacity assert.
    // ========================================================================
    void AptCommunicator::UpdateComponent(const char* lpacName, const char* lpacKey, const char* lpacValue)
    {
        CGS_ASSERT(lpacName  != 0, "Invalid name sent to AptCommunicator::UpdateComponent");
        CGS_ASSERT(lpacKey   != 0, "Invalid key sent to AptCommunicator::UpdateComponent");
        CGS_ASSERT(lpacValue != 0, "Invalid value sent to AptCommunicator::UpdateComponent");

        const s32 liComponent = FindAptComponent(lpacName);
        if (liComponent < 0)
        {
            return;
        }

        AptValue* lpReference = mAptComponentList.GetAptValue(liComponent);
        if ((lpReference->mnValueData & KU_APT_DEFINED_FLAG_MASK) == 0)
        {
            return;
        }

        // Hash the key string.
        const char* lpcKeyEnd = lpacKey;
        while (*lpcKeyEnd++)
        {
        }
        const u32 luKeyHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpacKey), static_cast<int>(lpcKeyEnd - lpacKey - 1));

        // Search this component's existing keys for a hash match.
        KeyValue* lpKeyValue = 0;
        const u8  lu8Used = mAptComponentList.GetUsedData(liComponent);
        if (lu8Used != 0)
        {
            for (s32 liKey = 0; liKey < mAptComponentList.GetUsedData(liComponent); ++liKey)
            {
                KeyValue* lpCandidate = mAptComponentList.GetKeyValue(liComponent, liKey);
                if (lpCandidate->mHashedKey == luKeyHash)
                {
                    lpKeyValue = lpCandidate;
                    break;
                }
            }
        }

        if (lpKeyValue != 0)
        {
            // Overwrite the existing value (CgsStringUtils copy guard: <128 chars).
            const char* lpcValEnd = lpacValue;
            while (*lpcValEnd++)
            {
            }
            CGS_ASSERT((lpcValEnd - lpacValue - 1) < KeyValue::KI_MAX_VALUE_LENGTH,
                       "String too long: ");
            strncpy(lpKeyValue->macValue, lpacValue, KeyValue::KI_MAX_VALUE_LENGTH);
            lpKeyValue->macValue[KeyValue::KI_MAX_VALUE_LENGTH - 1] = 0;
            return;
        }

        // No existing key -> need to add one.
        CGS_ASSERT(mAptComponentList.GetUsedData(liComponent) < AptComponentList::KI_MAX_DATA_PER_COMPONENT,
                   "Trying to add too much data to a component in AptCommunicator::UpdateComponent");

        if (miNumUsedKeyValues < KI_MAX_KEYVALUES)
        {
            const u8 lu8Slot = mAptComponentList.GetUsedData(liComponent);
            if (lu8Slot < AptComponentList::KI_MAX_DATA_PER_COMPONENT)
            {
                KeyValue* lpNew = &maKeyValuePool[miNumUsedKeyValues++];
                mAptComponentList.SetKeyValue(liComponent, lu8Slot, lpNew);
                mAptComponentList.SetUsedData(liComponent, static_cast<u8>(lu8Slot + 1));
                lpNew->mHashedKey = luKeyHash;

                const char* lpcValEnd = lpacValue;
                while (*lpcValEnd++)
                {
                }
                CGS_ASSERT((lpcValEnd - lpacValue - 1) < KeyValue::KI_MAX_VALUE_LENGTH,
                           "String too long: ");
                strncpy(lpNew->macValue, lpacValue, KeyValue::KI_MAX_VALUE_LENGTH);
                lpNew->macValue[KeyValue::KI_MAX_VALUE_LENGTH - 1] = 0;

                if (miNumUsedKeyValues > miMaxNumUsedKeyValues)
                {
                    miMaxNumUsedKeyValues = miNumUsedKeyValues;
                }
            }
        }
        else
        {
            // Pool exhausted: dump the whole component/key table (debug), then assert.
            if (muNumActivecomponents != 0)
            {
                for (s32 liComp = 0; liComp < static_cast<s32>(muNumActivecomponents); ++liComp)
                {
                    CGS_ASSERT(liComp >= 0, "Invalid Component Index");
                    CGS_ASSERT(liComp < AptComponentList::KU_MAX_COMPONENTS, "Invalid Component Index");

                    if (mAptComponentList.GetUsedData(liComp) != 0)
                    {
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                        {
                            *CgsDev::Log::gpDebugPrint
                                << "Component -> \""
                                << mAptComponentList.GetName(liComp)
                                << "\"\n";
                        }

                        for (s32 liKey = 0; liKey < mAptComponentList.GetUsedData(liComp); ++liKey)
                        {
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                *CgsDev::Log::gpDebugPrint
                                    << "  KeyValue["
                                    << liKey
                                    << "]";
                            }
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                KeyValue* lpKv = mAptComponentList.GetKeyValue(liComp, liKey);
                                *CgsDev::Log::gpDebugPrint
                                    << " : "
                                    << lpKv->mHashedKey;
                            }
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                KeyValue* lpKv = mAptComponentList.GetKeyValue(liComp, liKey);
                                *CgsDev::Log::gpDebugPrint
                                    << " : "
                                    << lpKv->macValue
                                    << "\n";
                            }
                        }
                    }
                }
            }

            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "NEW Data to send -> \"" << lpacName << "\"\n";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "  KeyValue";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << " : " << lpacKey;
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << " : " << lpacValue << "\n";
            }

            CGS_FAIL("Sending too many update messages to the AptCommunicator");
        }
    }

    // ========================================================================
    // UpdateComponentReserved  @ 0x82851408
    //
    // Mirror a reserved (typed) variable onto a component's bound reference: look the
    // key up in the reserved-variable hash table, then set the apt variable as a float
    // (most reserved keys) or as a boolean (the one boolean reserved key, table index 4).
    // ========================================================================
    void AptCommunicator::UpdateComponentReserved(const char* lpacName, const char* lpacKey, const char* lpacValue)
    {
        CGS_ASSERT_AT(lpacName  != 0, "Invalid name sent to AptCommunicator::UpdateComponent", CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 527);
        CGS_ASSERT_AT(lpacKey   != 0, "Invalid key sent to AptCommunicator::UpdateComponent", CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 528);
        CGS_ASSERT_AT(lpacValue != 0, "Invalid value sent to AptCommunicator::UpdateComponent", CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 529);

        const s32 liComponent = FindAptComponent(lpacName);
        if (liComponent < 0)
        {
            return;
        }

        AptValue* lpReference = mAptComponentList.GetAptValue(liComponent);
        if ((lpReference->mnValueData & KU_APT_DEFINED_FLAG_MASK) == 0)
        {
            return;
        }

        if (AptIsDeferredVectorFull())
        {
            char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStrStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStrStream << "Trying to add too many reserved values to the AptCommunicator. "
                          "This has been known to cause memory leaks. Increase the "
                          "iDeferedVectorSize value in CgsAptAux to stop this problem.";
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lStrStream.GetBuffer(), __FILE__, __LINE__);
            CgsDev::Assert::EndAssert();
        }

        // Hash the key and find it in the reserved-variable table.
        const char* lpcKeyEnd = lpacKey;
        while (*lpcKeyEnd++)
        {
        }
        const u32 luKeyHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpacKey), static_cast<int>(lpcKeyEnd - lpacKey - 1));

        s32 liReserved = 0;
        while (luKeyHash != mauReservedVariablesHashes[liReserved])
        {
            ++liReserved;
            if (liReserved >= KI_NUM_RESERVED_VARIABLES)
            {
                return;   // not a reserved variable.
            }
        }

        // Build the key EAStringC (its lifetime is the X360's InitFromBuffer/Decrease pair).
        EAStringC lKey(lpacKey);

        switch (liReserved)
        {
        case 0:
        case 1:
        case 2:
        case 3:
        case 5:
        case 6:
        case 7:
        case 8:
            {
                AptFloat* lpFloat = AptFloat::Create(static_cast<float>(atof(lpacValue)));
                AptExtObject::SetVariable(mAptComponentList.GetAptValue(liComponent), &lKey, lpFloat);
            }
            break;

        case 4:
            {
                AptInteger* lpBool;
                if (strcmp(lpacValue, "true") == 0)
                {
                    lpBool = AptInteger::Create(1);
                }
                else
                {
                    lpBool = AptInteger::Create(0);
                }
                AptExtObject::SetVariable(mAptComponentList.GetAptValue(liComponent), &lKey, lpBool);
            }
            break;

        default:
            {
                char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
                CgsDev::StrStream lStrStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
                lStrStream << "Unhandled reserved variable type: " << lpacKey;
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert(lStrStream.GetBuffer(), __FILE__, __LINE__);
                CgsDev::Assert::EndAssert();
            }
            break;
        }
        // lKey's internal refcount is dropped by its destructor here (X360 DecreaseInternalRefCount).
    }

    // ========================================================================
    // sMethod_GetComponentData  @ 0x82850618
    //
    // Param 0: the requesting movieclip; Param 1: the data key (a string value).
    // Resolve the movieclip's registered component index, hash the key, scan that
    // component's stored keys and return the matching value text as a new AptString
    // (or the empty-string sentinel if not found).
    // ========================================================================
    AptValue* AptCommunicator::sMethod_GetComponentData(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        // DWARF CgsAptCommunicator.cpp:315 lComponentReference, :316 lDataKey, :318 / :319 / :325 lStrStream (the
        // three streamed asserts, ARTIST 0x82850668 / 0x82850704 / 0x8285077C), :321 lpcReturnString, :324
        // lnComponentIndex, :327 lDataKeyString (AptNativeString), :332 luHashedDataKey, :334 liIndex; the loop's
        // asserts are GetUsedData's and GetKeyValue's own (CgsAptCommunicator.h:174 / :175, :158 / :159).
        AptValue* lComponentReference = AptExtObject::GetParam(0);   // homed: AptExtObject.cpp @0x82ADC270
        AptValue* lDataKey            = AptExtObject::GetParam(1);

        CGS_ASSERT_STREAM_AT(lComponentReference != 0, "Invalid Movieclip sent to AptCommunicator::GetComponentData",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 318);
        CGS_ASSERT_STREAM_AT(lDataKey != 0 && lDataKey->isString(),
                             "Invalid data key sent to AptCommunicator::SendAptEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 319);

        // The default result is the empty string (ARTIST 0x820046A7).
        const char* lpcReturnString = "";

        // FindAptComponent(AptValue*) is the movieclip-ref overload (ARTIST sub_8284A0B8 / DWARF cpp:808);
        // distinct from FindAptComponent(const char*).
        s32 lnComponentIndex = FindAptComponent(lComponentReference);
        CGS_ASSERT_STREAM_AT(lnComponentIndex >= 0,
                             "An unregistered component is looking for data in AptCommunicator::GetComponentData",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 325);

        // Render the key value to text and hash it.
        EAStringC lDataKeyString;
        lDataKey->toString(&lDataKeyString);
        u32 luHashedDataKey = CgsContainers::CgsHash::CalculateHash(
            lDataKeyString.GetBuffer(), static_cast<int>(std::strlen(lDataKeyString.GetBuffer())));

        for (s32 liIndex = 0; liIndex < mAptComponentList.GetUsedData(lnComponentIndex); ++liIndex)
        {
            if (luHashedDataKey == mAptComponentList.GetKeyValue(lnComponentIndex, liIndex)->mHashedKey)
            {
                lpcReturnString = mAptComponentList.GetKeyValue(lnComponentIndex, liIndex)->macValue;
            }
        }

        return AptString::Create(lpcReturnString);
    }

    // ========================================================================
    // sMethod_SendAptEvent  @ 0x8285C360
    //
    // Params: 0 = event id (int), 1 = unique id (int), 2 = component name (string).
    // For an ONLOAD event (id 1) also fetches Param 3 (the movieclip) and registers a
    // new component. Pushes a GuiEventAptTrigger for the start/onload/transition kinds.
    // ========================================================================
    AptValue* AptCommunicator::sMethod_SendAptEvent(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        // DWARF CgsAptCommunicator.cpp:145..147 lEventId / lUniqueId / lComponentName, :149..:151 lStrStream (the
        // three streamed argument asserts, ARTIST 0x8285C3EC / 0x8285C47C / 0x8285C518), :153 lComponentNameString
        // (AptNativeString), :155 / :156 liEventId / liUniqueId, :159 lStrStream (range assert, line 160), :162
        // lpComponentReference, :172 luComponents, :183 / :187 lStrStream (ARTIST 0x8285C774 / 0x8285C8A8).
        AptValue* lEventId       = AptExtObject::GetParam(0);   // homed: AptExtObject.cpp @0x82ADC270
        AptValue* lUniqueId      = AptExtObject::GetParam(1);
        AptValue* lComponentName = AptExtObject::GetParam(2);

        CGS_ASSERT_STREAM_AT(lEventId != 0 && lEventId->isInteger(),
                             "Invalid event id sent to AptCommunicator::SendAptEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 149);
        CGS_ASSERT_STREAM_AT(lUniqueId != 0 && lUniqueId->isInteger(),
                             "Invalid unique id sent to AptCommunicator::SendAptEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 150);
        CGS_ASSERT_STREAM_AT(lComponentName != 0 && lComponentName->isString(),
                             "Invalid component name sent to AptCommunicator::SendAptEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 151);

        EAStringC lComponentNameString;
        lComponentName->toString(&lComponentNameString);
        s32 liEventId  = lEventId->toInteger();
        s32 liUniqueId = lUniqueId->toInteger();

        CGS_ASSERT_STREAM_AT((liEventId > 0) && (liEventId < GuiEventAptTrigger::E_APT_EVENT_NUM),
                             "Event id sent to AptCommunicator::SendAptEvent is out of range",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 160);

        AptValue* lpComponentReference = 0;
        if (liEventId == GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
        {
            lpComponentReference = AptExtObject::GetParam(3);

            u32 luComponents = muNumActivecomponents;
            if (luComponents >= static_cast<u32>(AptComponentList::KU_MAX_COMPONENTS))
            {
                // Capacity overflow: dump the component table (debug) then assert.
                for (s32 liComp = 0; liComp < static_cast<s32>(muNumActivecomponents); ++liComp)
                {
                    if (mAptComponentList.GetUsedData(liComp) != 0
                        && (CgsDev::Message::gxMessageFilterFlags & 1))
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "Component -> \""
                            << mAptComponentList.GetName(liComp)
                            << "\"\n";
                    }
                }

                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "NEW Component to add -> \""
                        << lComponentNameString.GetBuffer()
                        << "\"\n";
                }

                CGS_FAIL_STREAM_AT("Invalid number of components in AptCommunicator::SendAptEvent: "
                                   << luComponents << " max: "
                                   << static_cast<s32>(AptComponentList::KU_MAX_COMPONENTS) << "\n",
                                   CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 183);
            }

            CGS_ASSERT_STREAM_AT(lpComponentReference != 0,
                                 "Invalid movieclip sent to AptCommunicator::SendAptEvent",
                                 CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 187);

            AddNewAptComponent(lpComponentReference, lComponentNameString.GetBuffer());   // homed above @0x82849B88
        }

        // Build and (for the queued kinds) push the trigger record.
        GuiEventAptTriggerPayload lTrigger;
        lTrigger.meEventType       = static_cast<GuiEventAptTrigger::AptEventType>(liEventId);
        lTrigger.miUniqueId        = liUniqueId;
        lTrigger.mpacComponentName = lComponentNameString.GetBuffer();
        lTrigger.mpComponentRef    = lpComponentReference;
        {
            const char* lpacName = lComponentNameString.GetBuffer();
            const char* lpcNameEnd = lpacName;
            while (*lpcNameEnd++)
            {
            }
            lTrigger.muComponentNameHash = CgsContainers::CgsHash::CalculateHash(
                const_cast<char*>(lpacName), static_cast<int>(lpcNameEnd - lpacName - 1));
        }

        if (liEventId == GuiEventAptTrigger::E_APT_EVENT_ONLOAD
            || liEventId == GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE
            || liEventId == GuiEventAptTrigger::E_APT_EVENT_FRAME_TRIGGER)
        {
            mOutAptTriggerEvents.AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lTrigger), 21,
                static_cast<s32>(sizeof(lTrigger)));
        }

        AptValue* lpReturn = AptInteger::Create(0);
        // lName's internal refcount drops here.
        return lpReturn;
    }

    // ========================================================================
    // sMethod_SendAptSoundEvent  @ 0x8285C9B8
    //
    // Params: 0 = type name, 1 = action name, 2 = label, 3 = component name (all string
    // values). Builds a GuiEventSoundTrigger (three 32-char fields + the layer derived
    // from the component name's 7th character) and pushes it onto the out queue.
    // ========================================================================
    AptValue* AptCommunicator::sMethod_SendAptSoundEvent(AptValue* /*pContext*/, int /*iNumParams*/)
    {
        AptValue* lpTypeVal   = AptExtObject::GetParam(0);   // homed: AptExtObject.cpp @0x82ADC270
        AptValue* lpActionVal = AptExtObject::GetParam(1);
        AptValue* lpLabelVal  = AptExtObject::GetParam(2);
        AptValue* lpNameVal   = AptExtObject::GetParam(3);

        const bool lbTypeOk = (lpTypeVal != 0)
            && ((lpTypeVal->getVtblIndex() == AptVFT_StringValue)
                || (lpTypeVal->getVtblIndex() == AptVFT_StringObject))
            && lpTypeVal->getIsDefined();
        const bool lbActionOk = (lpActionVal != 0)
            && ((lpActionVal->getVtblIndex() == AptVFT_StringValue)
                || (lpActionVal->getVtblIndex() == AptVFT_StringObject))
            && lpActionVal->getIsDefined();
        const bool lbLabelOk = (lpLabelVal != 0)
            && ((lpLabelVal->getVtblIndex() == AptVFT_StringValue)
                || (lpLabelVal->getVtblIndex() == AptVFT_StringObject))
            && lpLabelVal->getIsDefined();
        CGS_ASSERT(lbTypeOk, "Invalid sound event id sent to AptCommunicator::SendAptSoundEvent");
        CGS_ASSERT(lbActionOk, "Invalid unique id sent to AptCommunicator::SendAptSoundEvent");
        CGS_ASSERT(lbLabelOk,
                   "Invalid description label sent to AptCommunicator::SendAptSoundEvent");
        CGS_ASSERT(lpNameVal != 0, "Invalid component name sent to AptCommunicator::SendAptEvent");

        EAStringC lTypeText;
        EAStringC lActionText;
        EAStringC lLabelText;
        EAStringC lNameText;
        lpTypeVal->toString(&lTypeText);
        lpActionVal->toString(&lActionText);
        lpLabelVal->toString(&lLabelText);
        lpNameVal->toString(&lNameText);

        const char* lpacName = lNameText.GetBuffer();

        if (gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1))   // gbLogGuiAudioTriggers homed at the top of this TU
        {
            const char* lpacNameLog = lNameText.GetBuffer();
            *CgsDev::Log::gpDebugPrint
                << "\nGUI AUDIO TRIGGERS: "
                << "AptCommunicator::SendAptSoundEvent() - received msg from "
                << lpacNameLog
                << "\n";
        }

        if (lpacName != 0 && *lpacName != 0)
        {
            // The layer is the digit at name[6] ('0'..'9'); name[7] must be '.' or NUL.
            const s32 liLevel = static_cast<s32>(static_cast<signed char>(lpacName[6])) - '0';
            const signed char lcNext = static_cast<signed char>(lpacName[7]);
            if (lcNext != '.' && lcNext != 0)
            {
                char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
                CgsDev::StrStream lStrStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
                lStrStream << "Currently only up to 10 layers are handled" << lpacName << "\n";
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert(lStrStream.GetBuffer(), __FILE__, __LINE__);
                CgsDev::Assert::EndAssert();
            }
            CGS_ASSERT_AT((liLevel >= 0) && (liLevel <= 9), "(liLevel >= 0) && (liLevel <= 9)", CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 256);

            GuiEventSoundTrigger lSound;

            // Copy the three names into the fixed fields (CgsStringUtils <32 guard each).
            {
                const char* lpacType = lTypeText.GetBuffer();
                const char* lpcEnd = lpacType;
                while (*lpcEnd++)
                {
                }
                CGS_ASSERT((lpcEnd - lpacType - 1) < GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH,
                           "String too long: ");
                strncpy(lSound.macTypeName, lpacType, GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            }
            {
                const char* lpacAction = lActionText.GetBuffer();
                const char* lpcEnd = lpacAction;
                while (*lpcEnd++)
                {
                }
                CGS_ASSERT((lpcEnd - lpacAction - 1) < GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH,
                           "String too long: ");
                strncpy(lSound.macActionName, lpacAction, GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            }
            {
                const char* lpacLabel = lLabelText.GetBuffer();
                const char* lpcEnd = lpacLabel;
                while (*lpcEnd++)
                {
                }
                CGS_ASSERT((lpcEnd - lpacLabel - 1) < GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH,
                           "String too long: ");
                strncpy(lSound.macLabel, lpacLabel, GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            }
            lSound.miLayer = liLevel;

            mOutAptTriggerEvents.AddEvent(
                reinterpret_cast<const CgsModule::Event*>(lSound.macTypeName), 22, 100);

            if (gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1))
            {
                *CgsDev::Log::gpDebugPrint
                    << "\nGUI AUDIO TRIGGERS: "
                    << "Received sound call from flash. Triggered message to gui.\n Component: "
                    << lpacName
                    << "\n Action: "
                    << lSound.macActionName
                    << "\n Label: "
                    << lSound.macLabel
                    << "\n"
                    << "\n";
            }
        }
        else
        {
            char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStrStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStrStream << "Should never receive audio trigger without a component name defined.\n Came with action:"
                       << lActionText.GetBuffer()
                       << "\n Label: "
                       << lLabelText.GetBuffer()
                       << "\n";
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lStrStream.GetBuffer(), __FILE__, __LINE__);
            CgsDev::Assert::EndAssert();
        }

        AptValue* lpReturn = AptInteger::Create(0);
        // lNameText / lLabelText / lActionText / lTypeText drop their refcounts here
        // (X360 DecreaseInternalRefCount order: name, label, action, type).
        return lpReturn;
    }
}

#undef CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP
