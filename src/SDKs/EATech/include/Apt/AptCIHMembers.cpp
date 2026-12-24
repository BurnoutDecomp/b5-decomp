// ===========================================================================
// EATech Apt -- AptCIH member recognizers: the built-in MovieClip / TextField
// property + method routes.   DECOMPILED from the X360 ARTIST.XEX:
//     AptCIH::objectMemberLookup @ 0x82B0DF70
//     AptCIH::objectMemberSet    @ 0x82B09E58
//
// These are the AptValue object-model overrides the interpreter consults on
// every member access against a placed clip (GetMember/SetMember/Get-Set-
// Property -> get/setVariable -> objectMemberLookup / objectMemberSet, BEFORE
// findChild / the property hash). They recognize the member NAME through the
// gperf indexes (TextMembersIndex for a dynamic-text instance, SpriteMembers-
// Index for the clip family) and route it to the real engine state:
//   * the procedural transform properties (_x/_y/_xscale/.../_visible) through
//     Get/SetProceduralProperty (AptCIHBehaviour.cpp),
//   * the TextField surface (text/variable/colors/flags/bounds) through the
//     AptRenderItemDynamicText tick-writable render item,
//   * the MovieClip methods (gotoAndPlay/stop/attachMovie/...) as lazily
//     created AptNativeFunction singletons over the AptCIHNativeFunctionHelper
//     natives,
//   * the AS event-handler members (onLoad/onPress/...) into the per-instance
//     property hash + its event mask (+ the director's input set for the
//     mouse-driven family).
//
// The X360 dispatches each recognized id through .rdata jump tables; every
// table was extracted from the ARTIST image and each case body verified
// against the asm:
//     objectMemberLookup: byte_82145578 (text ids 1..21, base loc_82B0DF94),
//                         word_82145470 (sprite ids 1..131, base loc_82B0E3E0)
//     objectMemberSet:    word_82145448 (text ids 1..20,  base loc_82B09EDC),
//                         word_82145428 (sprite ids 1..14, base loc_82B0A2A8),
//                         byte_82145410 (event ids 200..217, base loc_82B0A924)
// The switches below reproduce the exact id -> case mapping those tables
// encode; ids whose table slot is the default land on the shared fall-through.
//
// A case returning a value (lookup) / true (set) is HANDLED -- the interpreter
// stops there. The null / false fall-throughs continue the console resolution
// (findChild on the read side, the property-hash store on the write side) --
// several set cases (multiline / scroll / _renderflags) deliberately apply
// their state AND still return false, so the value ALSO lands in the hash,
// exactly as shipped.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API
// exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"   // mnGotoFrame / mnClipActionFlags
#include "SDKs/EATech/include/Apt/AptCharacterTextInst.h"          // the text-instance facade (mMaxScroll/mTextWidth/mTextHeight, SetText/UpdateText)
#include "SDKs/EATech/include/Apt/AptRenderItem.h"                 // mpCharacter / mpPositionMatrix
#include "SDKs/EATech/include/Apt/AptRenderItemSprite.h"           // mInstanceName (the _renderflags render-data hook name)
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"      // the TextField render-item surface
#include "SDKs/EATech/include/Apt/AptMovie.h"                      // mnFrameCount (_totalframes/_framesloaded)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"                 // Set/Unset + the event-handler mask
#include "SDKs/EATech/include/Apt/AptTextFormat.h"                 // TextFormat record (the textColor write-through)
#include "SDKs/EATech/include/Apt/AptTarget.h"                     // gpAptTarget (the director's input set)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"            // typed input set
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"          // getName/getName2/setVariable
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"           // multMatrix (the _xmouse/_ymouse world walk)
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"             // AptMatrix
#include "SDKs/EATech/include/Apt/AptExtObject.h"                  // CreateNewAptFunction (the lazy method singletons)
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"
#include "SDKs/EATech/include/Apt/AptCIHNativeFunctionHelper.h"    // the sMethod_* natives
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"      // GetBoxedString (the _renderflags string unwrap)
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"

#include "SDKs/Packages/Apt/2.00.00/source/AptValue/AptSprite.h"   // SpriteMembersIndex
#include "SDKs/EATech/Apt/AptTextMembersIndex.h"                   // TextMembersIndex

#include <cstring>   // stricmp (the console's vestigial "this" compare)

// ---------------------------------------------------------------------------
// Shared AS/runtime singletons (defined in AptGlobals.cpp / their owning TUs).
// ---------------------------------------------------------------------------
extern AptValue* gpUndefinedValue;                    // off_8324D814
extern AptActionInterpreter gAptActionInterpreter;    // &dword_8324E760
extern int32_t gAptMouseX;                            // dword_8324E534
extern int32_t gAptMouseY;                            // dword_8324E538
extern const AptMatrix gAptIdentityMatrix;            // flt_8324E2B0
// AS member index (200 and up, SpriteMembersIndex) -> clip event bit; -1 has none. ARTIST 0x82143BA8, 19 entries.
extern const int32_t gAptMemberIndexToEventBit[] = {
    /* 200 onData           */ 0x00000100,
    /* 201 onDragOut        */ 0x00010000,
    /* 202 onDragOver       */ 0x00008000,
    /* 203 onEnterFrame     */ 0x00000002,
    /* 204 onKeyDown        */ 0x00000040,
    /* 205 onKeyUp          */ 0x00000080,
    /* 206 onKillFocus      */ -1,
    /* 207 onLoad           */ 0x00000001,
    /* 208 onMouseDown      */ 0x00000010,
    /* 209 onMouseMove      */ 0x00000008,
    /* 210 onMouseUp        */ 0x00000020,
    /* 211 onPress          */ 0x00000400,
    /* 212 onRelease        */ 0x00000800,
    /* 213 onReleaseOutside */ 0x00001000,
    /* 214 onRollOut        */ 0x00004000,
    /* 215 onRollOver       */ 0x00002000,
    /* 216 onSetFocus       */ -1,
    /* 217 onUnload         */ 0x00000004,
    /* 218 onMouseWheel     */ 0x00080000,
};


// The AS global-function singletons (storage HOMED in AptGlobals.cpp; created by
// sub_82AF6B68's still-deferred un-named builtin-table slice -- that deferral is
// tracked at its home, AptInit.cpp): the console lookup returns these registered
// globals for the setInterval/clearInterval/isNaN/unescape/escape/Boolean member
// names. Null until that init slice lands (a null return simply continues the
// findChild resolution).
extern AptValue* gpAptFnSetInterval;     // off_8324D828
extern AptValue* gpAptFnClearInterval;   // off_8324D81C
extern AptValue* gpAptFnIsNaN;           // off_8324D824
extern AptValue* gpAptFnUnescape;        // off_8324E1FC
extern AptValue* gpAptFnEscape;          // off_8324D80C
extern AptValue* gpAptFnBoolean;         // off_8324D74C

static AptMovie* GetClipMovieEmbedded(const AptCharacterInst* pInst)
{
    AptCharacter* pCharacter = pInst->mpRenderItem->mpCharacter;
    return reinterpret_cast<AptMovie*>(reinterpret_cast<char*>(pCharacter) + KU_AptEmbeddedMovieOff);
}

// A native method: created on the first look-up and kept (ARTIST 0x82B0E724 and the arms after it).
#define APT_CIH_NATIVE_MEMBER(name)                                                                      \
    do                                                                                                   \
    {                                                                                                    \
        if (!AptCIHNativeFunctionHelper::psMethod_##name)                                                \
        {                                                                                                \
            AptCIHNativeFunctionHelper::psMethod_##name = new AptNativeFunction(                         \
                reinterpret_cast<AptExtFunctionPtr>(&AptCIHNativeFunctionHelper::sMethod_##name));       \
            AptCIHNativeFunctionHelper::psMethod_##name->setGCRoot(1);                                   \
            AptCIHNativeFunctionHelper::psMethod_##name->AddRef();                                       \
        }                                                                                                \
        return AptCIHNativeFunctionHelper::psMethod_##name;                                              \
    } while (0)

// ===========================================================================
// objectMemberLookup @0x82B0DF70 -- resolve a built-in member READ on a clip.
// ===========================================================================
AptValue* AptCIH::objectMemberLookup(AptValue* const pThis,
                                     const AptNativeString* const pName) const
{
    AptCIH* const pNode = static_cast<AptCIH*>(pThis);

    if (pNode->IsNone())
        return gpUndefinedValue;

    AptCharacterInst* const pInst    = pNode->GetCharacterInst();
    const int               nTypeTag = pInst->GetTypeTag();

    if (nTypeTag == 2)   // dynamic text
    {
        const TextMembersIndex::Entry* pEntry = TextMembersIndex::in_word_set(pName->GetBuffer(), pName->GetLength());
        if (pEntry)
        {
            AptCharacterTextInst* const pTextInst = static_cast<AptCharacterTextInst*>(pInst);
            switch (pEntry->miData)
            {
            case 8:   // "maxChars" is not supported
                return gpUndefinedValue;

            case 1:   // "autoSize"
            {
                AptString* pString = AptString::Create();
                switch (pTextInst->GetTextItemConst()->GetBoxAlignment())
                {
                case AptStringAlignment_Left:
                    *pString->GetInternalString() = StringPool::saConstant[46];   // "left"
                    break;
                case AptStringAlignment_Right:
                    *pString->GetInternalString() = StringPool::saConstant[73];   // "right"
                    break;
                case AptStringAlignment_Center:
                    *pString->GetInternalString() = StringPool::saConstant[35];   // "center"
                    break;
                default:
                    *pString->GetInternalString() = StringPool::saConstant[49];   // "none"
                    break;
                }
                return pString;
            }

            case 2:   // "background"
                return AptBoolean::Create(pTextInst->GetDrawsBackground());
            case 3:   // "backgroundColor"
                return AptInteger::Create(pTextInst->GetBackgroundColor() & 0x00FFFFFF);
            case 4:   // "border"
                return pTextInst->GetDrawsBorder() ? AptBoolean::Create(true) : AptBoolean::Create(false);
            case 5:   // "borderColor"
                return AptInteger::Create(pTextInst->GetBorderColor() & 0x00FFFFFF);

            case 7:   // "length"
                pTextInst->UpdateText(pNode);
                return AptInteger::Create(pTextInst->GetTextItemConst()->mTextValue.GetLength());

            case 9:   // "maxscroll"
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                return AptInteger::Create(pTextInst->mMaxScroll);

            case 10:   // "multiline"
                return AptBoolean::Create(pTextInst->GetMultiline());

            case 11:   // "scroll"
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                return AptInteger::Create(pTextInst->GetScroll());

            case 12:   // "text"
            {
                pTextInst->UpdateText(pNode);
                AptString* pString = AptString::Create();
                *pString->GetInternalString() = pTextInst->GetTextItemConst()->mTextValue;
                return pString;
            }

            case 13:   // "textColor"
                return AptInteger::Create(pTextInst->GetTextColor() & 0x00FFFFFF);

            case 14:   // "textHeight"
                if (pTextInst->GetTextItemConst()->mTextValue.IsEmpty())
                    return AptFloat::Create(0.0f);
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                return AptFloat::Create(pTextInst->GetTextHeight());

            case 15:   // "textWidth"
                if (pTextInst->GetTextItemConst()->mTextValue.IsEmpty())
                    return AptFloat::Create(0.0f);
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                return AptFloat::Create(pTextInst->GetTextWidth());

            case 16:   // "type"
            {
                AptString* pString = AptString::Create();
                *pString->GetInternalString() = EAStringC("dynamic");
                return pString;
            }

            case 17:   // "variable"
            {
                if (pTextInst->GetTextItemConst()->mVarValue.IsEmpty())
                    return gpUndefinedValue;
                AptString* pString = AptString::Create();
                *pString->GetInternalString() = pTextInst->GetTextItemConst()->mVarValue;
                return pString;
            }

            case 18:   // "wordWrap"
                return AptBoolean::Create(pTextInst->GetWordWrap());

            case 19:   // "_height": the text's own size plus the box border, or the clip's when the box decides it
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                if (pTextInst->GetTextItemConst()->GetBoxAlignment() != AptStringAlignment_None && !pTextInst->GetTextItemConst()->GetWordWrap())
                {
                    float fSize = pTextInst->GetTextHeight();
                    fSize += 4.0f;
                    return AptFloat::Create(fSize);
                }
                else
                {
                    AptRect rect;
                    pNode->GetBoundingRect(&rect);
                    const float fSize = rect.fBottom - rect.fTop;
                    return AptFloat::Create(fSize >= 0.0f ? fSize : 0.0f);
                }

            case 20:   // "_width": the text's own size plus the box border, or the clip's when the box decides it
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                if (pTextInst->GetTextItemConst()->GetBoxAlignment() != AptStringAlignment_None && !pTextInst->GetTextItemConst()->GetWordWrap())
                {
                    float fSize = pTextInst->GetTextWidth();
                    fSize += 4.0f;
                    return AptFloat::Create(fSize);
                }
                else
                {
                    AptRect rect;
                    pNode->GetBoundingRect(&rect);
                    const float fSize = rect.fRight - rect.fLeft;
                    return AptFloat::Create(fSize >= 0.0f ? fSize : 0.0f);
                }

            case 21:   // "mouseWheelEnabled"
                return AptBoolean::Create(pTextInst->GetMouseWheelEnabled());
            }
        }
    }

    const SpriteMembersIndex::Entry* pEntry = pNode->isCIH()
        ? SpriteMembersIndex::in_word_set(pName->GetBuffer(), pName->GetLength()) : 0;
    if (pEntry)
    {
        switch (pEntry->muMemberIndex)
        {
        case 1:
        {
            if (nTypeTag == 2 && static_cast<AptCharacterTextInst*>(pInst)->GetTextItemConst()->GetBoxAlignment() != AptStringAlignment_None
                && static_cast<AptCharacterTextInst*>(pInst)->GetTextItemConst()->GetBoxAlignment() != AptStringAlignment_Left && (static_cast<AptCharacterTextInst*>(pInst)->GetTextItemConst()->mStateFlags & 4))
                pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
            const float fValue = pNode->GetProceduralProperty(AptProceduralProperty_X);
            if (pNode->IsDynamicTextInst())
                return AptFloat::Create(static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextItemConst()->mBounds.fLeft + fValue);
            return AptFloat::Create(fValue);
        }
        case 2:
        {
            const float fValue = pNode->GetProceduralProperty(AptProceduralProperty_Y);
            if (pNode->IsDynamicTextInst())
                return AptFloat::Create(static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextItemConst()->mBounds.fTop + fValue);
            return AptFloat::Create(fValue);
        }
        case 131:   // "_renderflags"
        {
            AptRenderItemSprite* pSprite = static_cast<AptRenderItemSprite*>(pInst->GetRenderItemWritable());
            AptString* pString = AptString::Create();
            *pString->GetInternalString() = pSprite->mInstanceName;
            return pString;
        }
        case 7: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_Alpha));
        case 8:
            if (pNode->GetProceduralProperty(AptProceduralProperty_Visible) == 1.0f)
                return AptBoolean::Create(true);
            return AptBoolean::Create(false);
        case 5: return AptFloat::Create(static_cast<float>(static_cast<AptCharacterSpriteInstBase*>(pInst)->mnGotoFrame + 1));   // "_currentframe"
        case 24: return gpAptFnSetInterval;
        case 25: return gpAptFnClearInterval;
        case 26: return gpAptFnIsNaN;
        case 27: return gpAptFnUnescape;
        case 28: return gpAptFnEscape;
        case 29: return gpAptFnBoolean;
        case 12:   // "_target"
        {
            EAStringC strPath;
            AptActionInterpreter::getName2(pNode, &strPath);
            AptString* pString = AptString::Create();
            *pString->GetInternalString() = strPath;
            return pString;
        }
        case 9: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_Width));
        case 10: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_Height));
        case 3: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_XScale));
        case 4: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_YScale));
        case 11: return AptFloat::Create(pNode->GetProceduralProperty(AptProceduralProperty_Rotation));
        case 6: return AptFloat::Create(static_cast<float>(GetClipMovieEmbedded(pInst)->mnFrameCount));    // "_totalframes"
        case 13: return AptFloat::Create(static_cast<float>(GetClipMovieEmbedded(pInst)->mnFrameCount));   // "_framesloaded"
        case 21:
        {
            AptMatrix matrix = gAptIdentityMatrix;
            for (AptCIH* pCIH = pNode; pCIH; pCIH = pCIH->GetDisplayListParent())
            {
                AptRenderingContext::multMatrix(&matrix, pCIH->GetPositionMatrixConst(), &matrix);
            }
            return AptFloat::Create((AptAnimationTarget::GetXMousePos() - matrix.tx) * matrix.a
                                    - (AptAnimationTarget::GetYMousePos() - matrix.ty) * matrix.b);
        }
        case 22:
        {
            AptMatrix matrix = gAptIdentityMatrix;
            for (AptCIH* pCIH = pNode; pCIH; pCIH = pCIH->GetDisplayListParent())
            {
                AptRenderingContext::multMatrix(&matrix, pCIH->GetPositionMatrixConst(), &matrix);
            }
            return AptFloat::Create((AptAnimationTarget::GetXMousePos() - matrix.tx) * matrix.c
                                    + (AptAnimationTarget::GetYMousePos() - matrix.ty) * matrix.d);
        }
        case 118: APT_CIH_NATIVE_MEMBER(hitTest);
        case 126: APT_CIH_NATIVE_MEMBER(startDrag);
        case 106: APT_CIH_NATIVE_MEMBER(loadVariables);
        case 103: APT_CIH_NATIVE_MEMBER(gotoAndPlay);
        case 104: APT_CIH_NATIVE_MEMBER(gotoAndStop);
        case 100: APT_CIH_NATIVE_MEMBER(attachMovie);
        case 107: APT_CIH_NATIVE_MEMBER(play);
        case 110: APT_CIH_NATIVE_MEMBER(stop);
        case 108: APT_CIH_NATIVE_MEMBER(prevFrame);
        case 113: APT_CIH_NATIVE_MEMBER(nextFrame);
        case 112: APT_CIH_NATIVE_MEMBER(getBytesTotal);
        case 111: APT_CIH_NATIVE_MEMBER(getBytesLoaded);
        case 101: APT_CIH_NATIVE_MEMBER(duplicateMovieClip);
        case 109: APT_CIH_NATIVE_MEMBER(removeMovieClip);
        case 105: APT_CIH_NATIVE_MEMBER(loadMovie);
        case 121: APT_CIH_NATIVE_MEMBER(unloadMovie);
        case 114: APT_CIH_NATIVE_MEMBER(createTextField);
        case 119: APT_CIH_NATIVE_MEMBER(removeTextField);
        case 115: APT_CIH_NATIVE_MEMBER(getDepth);
        case 117: APT_CIH_NATIVE_MEMBER(getBounds);
        case 116: APT_CIH_NATIVE_MEMBER(createEmptyMovieClip);
        case 120: APT_CIH_NATIVE_MEMBER(swapDepths);
        case 122: APT_CIH_NATIVE_MEMBER(setMask);
        case 127: APT_CIH_NATIVE_MEMBER(localToGlobal);
        case 14:   // "_name"
        {
            AptString* pString = AptString::Create();
            *pString->GetInternalString() = pNode->GetInstanceName();
            return pString;
        }
        case 16:   // "_url"
        {
            AptString* pString = AptString::Create();
            EAStringC strPath;
            AptActionInterpreter::getName(pNode, &strPath);
            *pString->GetInternalString() = EAStringC(strPath.GetBuffer());
            return pString;
        }
        case 124: APT_CIH_NATIVE_MEMBER(getTextFormat);
        case 123: APT_CIH_NATIVE_MEMBER(getNewTextFormat);
        case 125: APT_CIH_NATIVE_MEMBER(setTextFormat);
        }
    }

    return 0;
}

#undef APT_CIH_NATIVE_MEMBER

// ===========================================================================
// objectMemberSet @0x82B09E58 -- a built-in member WRITE on a clip. True when the member was consumed; after false the
// value is stored in the property hash too ("multiline", "scroll" and "_renderflags" do both).
// ===========================================================================
bool AptCIH::objectMemberSet(AptValue* const pThis,
                             const AptNativeString* const pName,
                             AptValue* const pValue)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pThis);

    if (pNode->IsDynamicTextInst())
    {
        AptCharacterTextInst* const pTextInst = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst());
        const TextMembersIndex::Entry* pEntry = TextMembersIndex::in_word_set(pName->GetBuffer(), pName->GetLength());
        if (pEntry)
        {
            switch (pEntry->miData)
            {
            case 1:   // "autoSize"
            {
                EAStringC strValue;
                pValue->toString(&strValue);
                strValue.MakeLower();

                if (pTextInst->GetTextItemConst()->GetBoxAlignment() == AptStringAlignment_None
                    && (!(strValue == StringPool::saConstant[40]) || !(strValue == StringPool::saConstant[49])))   // "false", "none"
                    pTextInst->SetStateFlags(8);
                else
                    pTextInst->SetStateFlags(0x10);

                if (strValue == StringPool::saConstant[46] || strValue == StringPool::saConstant[81])        // "left", "true"
                    pTextInst->SetBoxAlignment(AptStringAlignment_Left);
                else if (strValue == StringPool::saConstant[35])                                             // "center"
                    pTextInst->SetBoxAlignment(AptStringAlignment_Center);
                else if (strValue == StringPool::saConstant[73])                                             // "right"
                    pTextInst->SetBoxAlignment(AptStringAlignment_Right);
                else if (strValue == StringPool::saConstant[40] || strValue == StringPool::saConstant[49])   // "false", "none"
                    pTextInst->SetBoxAlignment(AptStringAlignment_None);

                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(4);
                return true;
            }

            case 6:    // "hscroll", "maxChars", "type": accepted without an effect
            case 8:
            case 16:
                return true;

            case 2:   // "background"
                pTextInst->SetDrawsBackground(pValue->toBool());
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x20);
                return true;

            case 3:   // "backgroundColor"
                pTextInst->SetBackgroundColor(pValue->toInteger());
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x40);
                return true;

            case 4:   // "border"
                pTextInst->SetDrawsBorder(pValue->toBool());
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x80);
                return true;

            case 5:   // "borderColor"
                pTextInst->SetBorderColor(pValue->toInteger());
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x100);
                return true;

            case 10:   // "multiline"
                pTextInst->SetMultiline(pValue->toBool());
                break;

            case 11:   // "scroll": limited to 1..maxscroll
            {
                const int      nScroll    = pValue->toInteger();
                const uint32_t uOldScroll = pTextInst->GetScroll();
                if (pTextInst->GetTextItemConst()->mStateFlags & 4)
                    pNode->EnsureStringAllocated(pNode->GetDisplayListParent());
                pTextInst->SetScroll(nScroll);
                if (static_cast<uint32_t>(pTextInst->GetScroll()) > static_cast<uint32_t>(pTextInst->mMaxScroll))
                    pTextInst->SetScroll(pTextInst->mMaxScroll);
                if (static_cast<uint32_t>(pTextInst->GetScroll()) < 1)
                    pTextInst->SetScroll(1);
                if (uOldScroll != static_cast<uint32_t>(pTextInst->GetScroll()))
                {
                    pTextInst->ClearStateFlags(1);
                    pTextInst->SetStateFlags(0x204);
                }
                break;
            }

            case 12:   // "text"
            {
                EAStringC strValue;
                pValue->toString(&strValue);
                if (!(pTextInst->GetTextItemConst()->mTextValue == strValue))
                {
                    pTextInst->SetTextValue(strValue);

                    // A bound variable follows: it is set on the clip that holds the field.
                    if (!pTextInst->GetTextItemConst()->mVarValue.IsEmpty())
                    {
                        AptCIH* pOwner = pNode;
                        while (pOwner && !pOwner->IsSpriteInstBase())
                        {
                            if (!pOwner->GetDisplayListParent())
                                break;
                            pOwner = pOwner->GetDisplayListParent();
                        }
                        AptString* pString = AptString::Create();
                        *pString->GetInternalString() = strValue;
                        gAptActionInterpreter.setVariable(pOwner, 0, &pTextInst->GetTextItemConst()->mVarValue, pString, 1, 1, 0);
                    }
                    pTextInst->ClearStateFlags(1);
                    pTextInst->SetStateFlags(0x204);
                }
                return true;
            }

            case 13:   // "textColor", also in the field's text format
            {
                const uint32_t uColor = pValue->toInteger() | 0xFF000000;
                pTextInst->GetTextItemWritable()->mTextColor = uColor;
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x400);
                if (pTextInst->GetTextFormatConst())
                    reinterpret_cast<TextFormat*>(pTextInst->GetTextFormatWritable())->mnColor = pTextInst->GetTextColor() & 0x00FFFFFF;
                return true;
            }

            case 17:   // "variable"
            {
                EAStringC strValue;
                pValue->toString(&strValue);
                if (!(pTextInst->GetTextItemConst()->mVarValue == strValue))
                {
                    pTextInst->SetVarValue(strValue);
                    pTextInst->SetText(pNode);
                    pTextInst->ClearStateFlags(1);
                    pTextInst->SetStateFlags(0x204);
                }
                return true;
            }

            case 18:   // "wordWrap"
                pTextInst->SetWordWrap(pValue->toBool());
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x1004);
                return true;

            case 19:   // "_height"
            {
                if (!pValue->getIsDefined())
                    return false;
                const float fSize = pValue->toFloat();
                if (fSize < 0.0f)
                    return true;
                pTextInst->GetBoundsWritable()->fBottom = pTextInst->GetBoundsWritable()->fTop + fSize;
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x2004);
                return true;
            }

            case 20:   // "_width"
            {
                if (!pValue->getIsDefined())
                    return false;
                const float fSize = pValue->toFloat();
                if (fSize < 0.0f)
                    return true;
                pTextInst->GetBoundsWritable()->fRight = pTextInst->GetBoundsWritable()->fLeft + fSize;
                pTextInst->ClearStateFlags(1);
                pTextInst->SetStateFlags(0x4004);
                return true;
            }
            }
        }
    }

    AptCharacterInst* const pInst = pNode->GetCharacterInst();
    if (pNode->IsSpriteInstBase() || pInst->GetTypeTag() == 4 || pInst->IsDynamicTextInst() || pInst->IsLevelInst())
    {
        const char* const szName = pName->GetBuffer();
        const SpriteMembersIndex::Entry* pEntry = SpriteMembersIndex::in_word_set(szName, pName->GetLength());
        if (pEntry)
        {
            switch (static_cast<int>(pEntry->muMemberIndex))
            {
            case 1:   // "_x"
                if (pValue->getIsDefined())
                {
                    float fValue = pValue->toFloat();
                    if (pNode->IsDynamicTextInst())
                        fValue += 2.0f;
                    pNode->SetProceduralProperty(AptProceduralProperty_X, fValue, true);
                    return true;
                }
                break;

            case 2:   // "_y"
                if (pValue->getIsDefined())
                {
                    float fValue = pValue->toFloat();
                    if (pNode->IsDynamicTextInst())
                        fValue += 2.0f;
                    pNode->SetProceduralProperty(AptProceduralProperty_Y, fValue, true);
                    return true;
                }
                break;

            case 11:   // "_rotation"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_Rotation, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 7:   // "_alpha"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_Alpha, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 3:   // "_xscale"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_XScale, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 4:   // "_yscale"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_YScale, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 8:   // "_visible"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_Visible, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 9:   // "_width"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_Width, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 10:   // "_height"
                if (pValue->getIsDefined())
                {
                    pNode->SetProceduralProperty(AptProceduralProperty_Height, pValue->toFloat(), true);
                    return true;
                }
                break;

            case 14:   // "_name": the parent's hash follows the new name
                if (pValue->getIsDefined())
                {
                    AptCIH* pParent = pNode->GetDisplayListParent();
                    if (pParent)
                    {
                        pNode->AddRef();
                        pParent->GetCharacterInst()->GetNativeHash()->Unset(pNode->mInstanceName);
                        pValue->toString(&pNode->mInstanceName);
                        pParent->GetCharacterInst()->GetNativeHash()->Set(pNode->mInstanceName, pNode);
                        pNode->Release();
                    }
                    else
                    {
                        pValue->toString(&pNode->mInstanceName);
                    }
                    return true;
                }
                break;

            case 131:   // "_renderflags"
            {
                AptRenderItemSprite* pSprite = static_cast<AptRenderItemSprite*>(pInst->GetRenderItemWritable());
                if (pValue && pValue->isString())
                    pSprite->mInstanceName = *pValue->c_string()->GetInternalString();
                break;
            }

            case 200:   // onData, onEnterFrame, onLoad, onUnload
            case 203:
            case 207:
            case 217:
                if (!pInst->IsDynamicTextInst())
                {
                    const int32_t nEventBit = gAptMemberIndexToEventBit[pEntry->muMemberIndex - 200];
                    pNode->GetNativeHashVirtual()->Set(*pName, pValue);
                    if (pValue && pValue->getIsDefined())
                    {
                        pNode->SetEventHandler(nEventBit);
                        if (static_cast<int>(pEntry->muMemberIndex) == 203)
                            pNode->SetDirtyState(true, true);
                    }
                    else
                    {
                        pNode->RemoveEventHandler(nEventBit);
                    }
                    return true;
                }
                break;

            case 201:   // the mouse, key and drag handlers: the clip is in the target's input set while it has one
            case 202:
            case 204:
            case 205:
            case 208:
            case 209:
            case 210:
            case 211:
            case 212:
            case 213:
            case 214:
            case 215:
                if (!pInst->IsDynamicTextInst())
                {
                    const int32_t nEventBit = gAptMemberIndexToEventBit[pEntry->muMemberIndex - 200];
                    pNode->GetNativeHashVirtual()->Set(*pName, pValue);
                    if (pValue && pValue->getIsDefined())
                    {
                        pNode->SetEventHandler(nEventBit);
                        if (pNode->IsSpriteInst() || pNode->IsAnimationInst())
                        {
                            if (!GetTargetSim()->GetAnimationTarget()->GetInputSet()->has(pNode))
                                GetTargetSim()->GetAnimationTarget()->GetInputSet()->add(pNode);
                        }
                    }
                    else
                    {
                        pNode->RemoveEventHandler(nEventBit);
                        if (pNode->IsSpriteInst() && !pNode->HasEvent(0x200C0))
                        {
                            if (GetTargetSim()->GetAnimationTarget()->GetInputSet()->has(pNode))
                                GetTargetSim()->GetAnimationTarget()->GetInputSet()->remove(pNode);
                        }
                    }
                    return true;
                }
                break;
            }
        }
        else
        {
            _stricmp(szName, "this");   // the result is not used (0x82B0ABF0)
        }
    }

    return false;
}
