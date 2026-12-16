#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptComponentList.h"  // AptComponentList (complete type)

#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT, Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (dynamic assert messages)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h" // CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Containers/CgsHash.h"         // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Core/CgsStringUtils.h"        // CgsCore::StrnCpy (SendAptSoundEvent's three fixed names)
#include "SDKs/EATech/include/Apt/Apt.h"                       // AptCallFunctionOpti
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
//   AptCallFunctionOpti(...)                     - the Apt library's own (Apt.cpp, ARTIST 0x82B07DB8).
// gbLogGuiAudioTriggers (X360 byte_82FB5098) - GUI-audio debug log gate. This TU is its
// only reader, so the byte is HOMED here (default false == the X360 cold-boot .data
// value); a debug TU that later claims ownership can extern this definition.
// ============================================================================

class AptArray;
bool gbLogGuiAudioTriggers = false;   // X360 byte_82FB5098 (cold-boot default 0)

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
        if (mbCircleButtonAsSelect == true)
        {
            return AptBoolean::Create(true);
        }
        return AptBoolean::Create(false);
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

        // The PS3 line table (CgsAptCommunicator.cpp:624) opens with the loop itself: its one test of
        // muNumActivecomponents skips to line 651, there is no outer `!= 0` guard around it.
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
            // AptCallFunctionOpti: the Apt library's own function (Apt.cpp, ARTIST 0x82B07DB8).
            AptCallFunctionOpti("UpdateAll", 0, "gAptCommunicator", 1, lpUpdateArray);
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
        // DWARF CgsAptCommunicator.cpp:408..:410 lStrStream (the three streamed argument asserts, ARTIST 0x828509B4 /
        // 0x82850A14 / 0x82850A74), :413 lnComponent, :422 luHashedKey, :440 lNumKeyValues / :441 lpKeyValue (the search
        // loop), :458 lStrStream (capacity assert, ARTIST 0x82850BA4), :462 luComponents / :463 liKeyValue (the dump
        // loops), :483 lStrStream, :489 luUsedData, :492 lpKeyValue. The accessors' own asserts (CgsAptCommunicator.h:158 /
        // :159, :166 / :167, :174 / :175, :199 / :200, :216 / :217) are the only checks inside the loops.
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 408);
        CGS_ASSERT_STREAM_AT(lpacKey != 0, "Invalid key sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 409);
        CGS_ASSERT_STREAM_AT(lpacValue != 0, "Invalid value sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 410);

        s32 lnComponent = FindAptComponent(lpacName);
        if (lnComponent >= 0 && mAptComponentList.GetAptValue(lnComponent)->getIsDefined())
        {
            // Hash the key string (DWARF CgsHash.h:47, header-inline over the string length).
            u32 luHashedKey = CgsContainers::CgsHash::CalculateHash(lpacKey);

            // Search this component's existing keys for a hash match and overwrite its value.
            KeyValue* lpKeyValue = 0;
            for (s32 lNumKeyValues = 0; lNumKeyValues < mAptComponentList.GetUsedData(lnComponent); ++lNumKeyValues)
            {
                lpKeyValue = mAptComponentList.GetKeyValue(lnComponent, lNumKeyValues);
                // ARTIST 0x82850B68 compares `cmplw r27,r11`: the searched hash is the left operand.
                if (luHashedKey == lpKeyValue->mHashedKey)
                {
                    CgsCore::StrnCpy(lpKeyValue->macValue, lpacValue, KeyValue::KI_MAX_VALUE_LENGTH);
                    lpKeyValue->macValue[KeyValue::KI_MAX_VALUE_LENGTH - 1] = 0;
                    return;
                }
            }

            CGS_ASSERT_STREAM_AT(mAptComponentList.GetUsedData(lnComponent) < AptComponentList::KI_MAX_DATA_PER_COMPONENT,
                                 "Trying to add too much data to a component in AptCommunicator::UpdateComponent",
                                 CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 458);

            // ARTIST lays the pool-exhausted block out first (0x82850C10 blt to the add at 0x828512B8) and the block
            // ends in the function's epilogue (0x828512B0): the original is `if (full) { dump; fail } else { add }`.
            if (miNumUsedKeyValues >= KI_MAX_KEYVALUES)
            {
                // Pool exhausted: dump the whole component/key table (debug), then assert.
                for (u32 luComponents = 0; luComponents < muNumActivecomponents; ++luComponents)
                {
                    if (mAptComponentList.GetUsedData(luComponents) != 0)
                    {
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                        {
                            *CgsDev::Log::gpDebugPrint
                                << "Component -> \""
                                << mAptComponentList.GetName(luComponents)
                                << "\"\n";
                        }

                        for (s32 liKeyValue = 0; liKeyValue < mAptComponentList.GetUsedData(luComponents); ++liKeyValue)
                        {
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                *CgsDev::Log::gpDebugPrint
                                    << "  KeyValue["
                                    << liKeyValue
                                    << "]";
                            }
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                *CgsDev::Log::gpDebugPrint
                                    << " : "
                                    << mAptComponentList.GetKeyValue(luComponents, liKeyValue)->mHashedKey;
                            }
                            if (CgsDev::Message::gxMessageFilterFlags & 1)
                            {
                                *CgsDev::Log::gpDebugPrint
                                    << " : "
                                    << mAptComponentList.GetKeyValue(luComponents, liKeyValue)->macValue
                                    << "\n";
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

                CGS_FAIL_STREAM_AT("Sending too many update messages to the AptCommunicator",
                                   CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 483);
            }
            else
            {
                u8 luUsedData = mAptComponentList.GetUsedData(lnComponent);
                if (luUsedData < AptComponentList::KI_MAX_DATA_PER_COMPONENT)
                {
                    lpKeyValue = &maKeyValuePool[miNumUsedKeyValues++];
                    mAptComponentList.SetKeyValue(lnComponent, luUsedData, lpKeyValue);
                    mAptComponentList.SetUsedData(lnComponent, static_cast<u8>(luUsedData + 1));
                    lpKeyValue->mHashedKey = luHashedKey;
                    CgsCore::StrnCpy(lpKeyValue->macValue, lpacValue, KeyValue::KI_MAX_VALUE_LENGTH);
                    lpKeyValue->macValue[KeyValue::KI_MAX_VALUE_LENGTH - 1] = 0;

                    if (miNumUsedKeyValues > miMaxNumUsedKeyValues)
                    {
                        miMaxNumUsedKeyValues = miNumUsedKeyValues;
                    }
                }
            }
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
        // DWARF CgsAptCommunicator.cpp:527..:529 lStrStream (the three streamed argument asserts, ARTIST 0x8285144C /
        // 0x828514AC / 0x8285150C), :532 lnComponent, :558 lStrStream (ARTIST 0x828515AC), :560 luHashValue, :561 liIndex,
        // :565 lAptNativeString (inside the table scan), :597 lStrStream (ARTIST 0x82851780). ARTIST stops at a key that
        // is not in the table (0x82851640 is the epilogue) and ends each switch arm with the string's destructor.
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 527);
        CGS_ASSERT_STREAM_AT(lpacKey != 0, "Invalid key sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 528);
        CGS_ASSERT_STREAM_AT(lpacValue != 0, "Invalid value sent to AptCommunicator::UpdateComponent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 529);

        s32 lnComponent = FindAptComponent(lpacName);
        if (lnComponent >= 0 && mAptComponentList.GetAptValue(lnComponent)->getIsDefined())
        {
            CGS_ASSERT_STREAM_AT(!AptIsDeferredVectorFull(),
                                 "Trying to add too many reserved values to the AptCommunicator. "
                                 "This has been known to cause memory leaks. Increase the "
                                 "iDeferedVectorSize value in CgsAptAux to stop this problem.",
                                 CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 558);

            u32 luHashValue = CgsContainers::CgsHash::CalculateHash(lpacKey);
            for (s32 liIndex = 0; liIndex < KI_NUM_RESERVED_VARIABLES; ++liIndex)
            {
                if (luHashValue == mauReservedVariablesHashes[liIndex])
                {
                    AptNativeString lAptNativeString(lpacKey);
                    switch (liIndex)
                    {
                    case 0:
                    case 1:
                    case 2:
                    case 3:
                    case 5:
                    case 6:
                    case 7:
                    case 8:
                        AptExtObject::SetVariable(mAptComponentList.GetAptValue(lnComponent), &lAptNativeString,
                                                  AptFloat::Create(static_cast<float>(atof(lpacValue))));
                        break;

                    case 4:
                        if (strcmp(lpacValue, "true") == 0)
                        {
                            AptExtObject::SetVariable(mAptComponentList.GetAptValue(lnComponent), &lAptNativeString,
                                                      AptInteger::Create(1));
                        }
                        else
                        {
                            AptExtObject::SetVariable(mAptComponentList.GetAptValue(lnComponent), &lAptNativeString,
                                                      AptInteger::Create(0));
                        }
                        break;

                    default:
                        CGS_FAIL_STREAM_AT("Unhandled reserved variable type: " << lpacKey,
                                           CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 597);
                        break;
                    }
                    break;
                }
            }
        }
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

        // PS3 line table: :153 the string local, :155 / :156 the two integer conversions, :157 the string fill.
        EAStringC lComponentNameString;
        s32 liEventId  = lEventId->toInteger();
        s32 liUniqueId = lUniqueId->toInteger();
        lComponentName->toString(&lComponentNameString);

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

        // DWARF lAptTrigger (CgsAptCommunicator.cpp:195): the record is DWARF's GuiEventAptTrigger, filled in the PS3
        // line table's order (lines 196 type, 197 unique id, 198 name, 199 component reference, 201 name hash) and
        // queued through the header-inline AddGuiEvent<GuiEventAptTrigger> (CgsGuiEvent.h:378).
        GuiEventAptTrigger lAptTrigger;
        lAptTrigger.meEventType       = static_cast<GuiEventAptTrigger::AptEventType>(liEventId);
        lAptTrigger.miUniqueId        = liUniqueId;
        lAptTrigger.mpacComponentName = lComponentNameString.GetBuffer();
        lAptTrigger.mpComponentRef    = lpComponentReference;
        {
            const char* lpacName = lComponentNameString.GetBuffer();
            const char* lpcNameEnd = lpacName;
            while (*lpcNameEnd++)
            {
            }
            lAptTrigger.muComponentNameHash = CgsContainers::CgsHash::CalculateHash(
                const_cast<char*>(lpacName), static_cast<int>(lpcNameEnd - lpacName - 1));
        }

        if (liEventId == GuiEventAptTrigger::E_APT_EVENT_ONLOAD
            || liEventId == GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE
            || liEventId == GuiEventAptTrigger::E_APT_EVENT_FRAME_TRIGGER)
        {
            mOutAptTriggerEvents.AddGuiEvent(lAptTrigger);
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
    AptValue* AptCommunicator::sMethod_SendAptSoundEvent(AptValue* /*pThis*/, int /*nParams*/)
    {
        // DWARF CgsAptCommunicator.cpp:222..225 lTypeId / lActionId / lLabel / lComponentName, :227..:230 lStrStream (the four
        // streamed argument asserts, ARTIST 0x8285CA5C / 0x8285CAF8 / 0x8285CB94 / 0x8285CBF4), :232..:235 the four
        // AptNativeString locals (the fills are :237..:240), :243 lpComponentName, :253 liLevel, :255 / :277 lStrStream,
        // :259 lAptTrigger (GuiEventSoundTrigger), :260..:262 CgsCore::StrnCpy (DWARF call list), :263 AddGuiEvent.
        AptValue* lTypeId        = AptExtObject::GetParam(0);   // homed: AptExtObject.cpp @0x82ADC270
        AptValue* lActionId      = AptExtObject::GetParam(1);
        AptValue* lLabel         = AptExtObject::GetParam(2);
        AptValue* lComponentName = AptExtObject::GetParam(3);

        CGS_ASSERT_STREAM_AT(lTypeId != 0 && lTypeId->isString(),
                             "Invalid sound event id sent to AptCommunicator::SendAptSoundEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 227);
        CGS_ASSERT_STREAM_AT(lActionId != 0 && lActionId->isString(),
                             "Invalid unique id sent to AptCommunicator::SendAptSoundEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 228);
        CGS_ASSERT_STREAM_AT(lLabel != 0 && lLabel->isString(),
                             "Invalid description label sent to AptCommunicator::SendAptSoundEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 229);
        CGS_ASSERT_STREAM_AT(lComponentName != 0,
                             "Invalid component name sent to AptCommunicator::SendAptEvent",
                             CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 230);

        EAStringC lTypeString;
        EAStringC lActionString;
        EAStringC lLabelString;
        EAStringC lComponentNameString;
        lTypeId->toString(&lTypeString);
        lActionId->toString(&lActionString);
        lLabel->toString(&lLabelString);
        lComponentName->toString(&lComponentNameString);

        const char* lpComponentName = lComponentNameString.GetBuffer();

        if (gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1))   // gbLogGuiAudioTriggers homed at the top of this TU
        {
            *CgsDev::Log::gpDebugPrint
                << "\nGUI AUDIO TRIGGERS: "
                << "AptCommunicator::SendAptSoundEvent() - received msg from "
                << lComponentNameString.GetBuffer()
                << "\n";
        }

        if (lpComponentName != 0 && lpComponentName[0] != 0)
        {
            // The layer is the digit at name[6] ('0'..'9'); name[7] must be '.' or NUL.
            s32 liLevel = lpComponentName[6] - '0';
            CGS_ASSERT_STREAM_AT(lpComponentName[7] == '.' || lpComponentName[7] == 0,
                                 "Currently only up to 10 layers are handled" << lpComponentName << "\n",
                                 CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 255);
            CGS_ASSERT_AT((liLevel >= 0) && (liLevel <= 9), "(liLevel >= 0) && (liLevel <= 9)",
                          CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 256);

            GuiEventSoundTrigger lAptTrigger;
            CgsCore::StrnCpy(lAptTrigger.macTypeName, lTypeString.GetBuffer(), GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            CgsCore::StrnCpy(lAptTrigger.macActionName, lActionString.GetBuffer(), GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            CgsCore::StrnCpy(lAptTrigger.macLabel, lLabelString.GetBuffer(), GuiEventSoundTrigger::KI_EVENT_NAME_LENGTH);
            lAptTrigger.miLayer = liLevel;
            mOutAptTriggerEvents.AddGuiEvent(lAptTrigger);

            if (gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1))
            {
                *CgsDev::Log::gpDebugPrint
                    << "\nGUI AUDIO TRIGGERS: "
                    << "Received sound call from flash. Triggered message to gui.\n Component: "
                    << lpComponentName
                    << "\n Action: "
                    << lAptTrigger.macActionName
                    << "\n Label: "
                    << lAptTrigger.macLabel
                    << "\n"
                    << "\n";
            }
        }
        else
        {
            CGS_FAIL_STREAM_AT("Should never receive audio trigger without a component name defined.\n Came with action:"
                               << lActionString.GetBuffer()
                               << "\n Label: "
                               << lLabelString.GetBuffer()
                               << "\n",
                               CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP, 277);
        }

        return AptInteger::Create(0);
    }
}

#undef CGS_ARTIST_FILE_CGSAPTCOMMUNICATOR_CPP
