// ===========================================================================
// EATech Apt -- AptValue::findChild, the ActionScript child/property/special-name
// resolver.   DECOMPILED from the X360 ARTIST @0x82B01298 (asm only, 358 insns).
//
// Resolve a name against this value:
//   1. SPECIAL NAMES -- ObjectIndex::in_word_set recognises the AS global-object /
//      navigation names and returns an entry whose data is the AptVFT object-type
//      id; findChild switches on it (a u16 jump table @ word_821453C0, EXTRACTED
//      from the XEX) to the matching resolver. The extracted name -> id map
//      (ObjectIndex wordlist @ off_82F79C20, also extracted):
//        2=this  3=_root  16=_parent  6..15/21..35=_level0.._level24
//        19=_global  4=Key  5/20/37=Math/Mouse/Stage  36=String  17=extern
//        18=super  1=_target  (38=AlternateInput / unknown -> default)
//      These arms walk the interpreter's TARGET state (current target + the
//      CIH/level stacks @ the dword_8324E760 globals) and the global-object
//      singletons.
//   2. GENERIC -- otherwise, if the scope (the target, or this value without one)
//      is defined, look the name up in its native hash (GetNativeHashVirtual),
//      then walk the __proto__ chain (each proto's native hash), then the
//      global-extension object, then the global object when the scope is not the
//      target itself (0x82B0180C). The console reads the embedded hash at value+8; here that is
//      GetNativeHashVirtual() (returns the same &mHash) -- x64-correct, no offset.
//
// EXTRACTION NOTE: the jump table (word_821453C0) and ObjectIndex's name->id
// wordlist were recovered from the decrypted XEX (the rodata technique).
// ObjectIndex's gperf data tables are filled in AptObjectIndex.cpp (the same
// rodata extraction), so in_word_set recognises the special names live.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptGlobal.h"   // Native and fallback hashes
#include "SDKs/EATech/include/Apt/AptPrototype.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/Apt/AptObjectIndex.h"
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"   // gAptActionInterpreter (the AS target stacks)
#include "SDKs/EATech/include/Apt/AptCIH.h"                 // AptCIH (mpDisplayListParent @+0x1C)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"     // _AptGetAnimationAtLevel (the _level<N> resolver)

#include <cstdlib>   // atoi (the _level<N> index parse)

// The AS interpreter the special-name arms read their current-target / CIH-call
// stacks from (console &dword_8324E760).
extern AptActionInterpreter gAptActionInterpreter;

// ---------------------------------------------------------------------------
// The special-name target singletons the resolver hands back directly. Each is a
// permanent runtime AptValue* the AS VM exposes by name -- defined in
// AptGlobals.cpp and built by AptValueInitialize (AptInit.cpp @0x82B02800).
// Console addresses noted. gpAptGlobalFallback (off_8324E380) already covers the
// _global arm above.
extern AptValue* gpGlobalKeyObject;        // off_8324E2A8  (Key)
extern AptValue* gpGlobalStringObject;     // off_8324D82C  (String)
extern AptValue* gpExternValue;     // off_8324E2CC  (extern)
extern AptValue* gpUndefinedValue;      // off_8324D814  (the shared AS `undefined`)

AptValue* AptValue::findChild(const EAStringC* pName, AptValue* pTarget)
{
    AptValue* pScope = pTarget ? pTarget : this;   // r29

    const ObjectIndex::Entry* pEntry =
        ObjectIndex::in_word_set(pName->GetBuffer(), pName->GetLength());
    if (pEntry)
    {
        // The jump table word_821453C0. Id 1 (_target) and the unlisted ids land on the null return.
        switch (pEntry->miData)
        {
        case 2:   // this (loc_82B01314)
        {
            AptValue* pThisValue = gAptActionInterpreter.thisStack.mppItems[gAptActionInterpreter.thisStack.mnTop - 1];
            if (pThisValue == this)
                return this;

            // The "with" object, when the current target is that object or on its __proto__ chain.
            if (gAptActionInterpreter.withStack.mnTop > 0)
            {
                AptValue* pWith = gAptActionInterpreter.withStack.mppItems[gAptActionInterpreter.withStack.mnTop - 1];
                if (pWith->getIsDefined())
                {
                    if (pThisValue == pWith)
                        return pThisValue;
                    for (AptNativeHash* pHash = pWith->GetNativeHashVirtual(); pHash; )
                    {
                        AptValue* pProto = pHash->mp__Proto__;
                        if (pProto == 0)
                            break;
                        if (pProto == pThisValue)
                            return pWith;
                        pHash = pProto->GetNativeHashVirtual();
                    }
                }
            }

            // This value, when the current target is on its chain.
            for (AptNativeHash* pHash = GetNativeHashVirtual(); pHash; )
            {
                AptValue* pProto = pHash->mp__Proto__;
                if (pProto == 0)
                    break;
                if (pProto == pThisValue)
                    return this;
                pHash = pProto->GetNativeHashVirtual();
            }
            return gAptActionInterpreter.thisStack.mppItems[gAptActionInterpreter.thisStack.mnTop - 1];
        }

        case 3:   // _root (loc_82B01408)
            if (!pScope->isCIH())
            {
                // The animation the running function was made on; no null test on the function (0x82B01448).
                AptCIH* pNode = static_cast<AptCIH*>(gAptActionInterpreter.mpCurrentFunction->GetParentAnim());
                if (pNode && pNode->isCIH())
                {
                    while (pNode->GetDisplayListParent())
                        pNode = pNode->GetDisplayListParent();
                    return pNode;
                }
                return _AptGetAnimationAtLevel(0);
            }
            if (pScope->isCIH())
            {
                AptCIH* pNode = static_cast<AptCIH*>(pScope);
                while (pNode->GetDisplayListParent())
                    pNode = pNode->GetDisplayListParent();
                return pNode;
            }
            break;

        case 19:   // _global
            return gpAptGlobalFallback;

        case 4:    // Key
            return gpGlobalKeyObject;

        case 36:   // String
            return gpGlobalStringObject;

        case 17:   // extern
            return gpExternValue;

        case 18:   // super (loc_82B01520)
        {
            AptValue* pThisValue = gAptActionInterpreter.thisStack.mppItems[gAptActionInterpreter.thisStack.mnTop - 1];
            AptNativeHash* pHash = pThisValue->GetNativeHashVirtual();
            if (pHash)
            {
                AptValue* pProto = pHash->mp__Proto__;
                if (pProto)
                {
                    if (pThisValue != this && !pThisValue->isCIH() && pThisValue->isMCInParentChain())
                    {
                        // One link further only while the object is marked as the main instance (0x82B015D8).
                        if (pThisValue->isObject() && static_cast<AptObject*>(pThisValue)->GetIsInMainInst())
                        {
                            AptNativeHash* pProtoHash = pProto->GetNativeHashVirtual();
                            if (pProtoHash)
                                pProto = pProtoHash->mp__Proto__;
                        }
                        return pProto;
                    }

                    if (pThisValue->isPrototype())
                        return pProto;

                    if (pProto->isPrototype() && static_cast<AptPrototype*>(pProto)->GetSuperConstructor() != 0)
                    {
                        // Inside the "with" object's constructor the prototype itself is the answer; a finished clip, or an
                        // object that carries a class, goes one link further (0x82B01668..0x82B01718).
                        if (gAptActionInterpreter.withStack.mnTop > 0
                            && gAptActionInterpreter.withStack.mppItems[gAptActionInterpreter.withStack.mnTop - 1] == pThisValue)
                        {
                            if (pThisValue->isCIH())
                            {
                                if (!static_cast<AptCIH*>(pThisValue)->IsInCtor())
                                    return pProto->GetNativeHashVirtual()->mp__Proto__;
                            }
                            else if (pThisValue->isObject() && pThisValue->GetHasClass())
                            {
                                return pProto->GetNativeHashVirtual()->mp__Proto__;
                            }
                        }
                        return pProto;
                    }

                    AptNativeHash* pProtoHash = pProto->GetNativeHashVirtual();
                    if (pProtoHash && pProtoHash->mp__Proto__)
                        return pProtoHash->mp__Proto__;
                }
            }
            return gpUndefinedValue;
        }

        case 5:    // Mouse, Stage and AlternateInput
        case 20:
        case 37:
            return gpUndefinedValue;

        case 16:   // _parent
            if (pScope->isCIH())
                return static_cast<AptCIH*>(pScope)->GetDisplayListParent();
            return 0;

        case 1:   // _target
            return 0;

        case 6:  case 7:  case 8:  case 9:  case 10: case 11: case 12: case 13:
        case 14: case 15: case 21: case 22: case 23: case 24: case 25: case 26:
        case 27: case 28: case 29: case 30: case 31: case 32: case 33: case 34:
        case 35:   // _level0 .. _level24: the level number follows "_level"
            return _AptGetAnimationAtLevel(atoi(pName->GetBuffer() + 6));
        }
        return 0;
    }

    if (!pScope->getIsDefined())
        return 0;

    AptValue* pFound;
    for (AptNativeHash* pHash = pScope->GetNativeHashVirtual(); pHash; )
    {
        pFound = pHash->Lookup(*pName);
        if (pFound)
            return pFound;
        AptValue* pProto = pHash->mp__Proto__;
        if (pProto == 0)
            break;
        pHash = pProto->GetNativeHashVirtual();
    }

    pFound = gpAptNativeGlobals->Lookup(*pName);
    if (pFound == 0 && this != pTarget)
        pFound = gpAptGlobalFallback->Lookup(*pName);
    return pFound;
}
