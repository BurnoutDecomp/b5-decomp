#pragma once

// ===========================================================================
// EATech Apt -- AptCharacterTextInst: the per-instance character data for a
// DYNAMIC text field. One of the type-tagged leaves of the AptCharacterInst family
// (AptCharacterInst::CreateCharacterInst builds it for a text-field character). It
// is the text-layout / formatting facade in the render spine:
//   AptCIH -> AptCharacterTextInst -> AptRenderItemDynamicText.
//
// Like the base AptCharacterInst, the const reads go straight through the owned
// render item (mpRenderItem, the inherited [1] slot, which for this leaf is always
// an AptRenderItemDynamicText) and the writes go through the tick-writable render
// item (GetRenderItemWritable, the AptRenderItem double-buffering). The bulk of the
// state therefore lives on the render item; this class adds only four cached layout
// scalars of its own.
//
// LAYOUT recovered from the X360 ARTIST (the accessors expose the offsets, and the
// scalar deleting destructor @0x82AF7F78 deallocates console size 32 = base 16 + 16
// of own data):
//   AptCharacterInst base (console 16 bytes / 4 dwords: vtable / mpRenderItem /
//   mTypeFlags / mpProperties), then --
//   [c:0x10] mMaxScroll    i32   (SetMaxScroll)
//   [c:0x14] mTextWidth    f32   (Get/SetTextWidth)
//   [c:0x18] mTextHeight   f32   (Get/SetTextHeight)
//   [c:0x1C] mLength       f32   (Get/SetLength)
//
// VTABLE: the binary's vtable for this leaf (off_82145F84, whose one slot is the scalar deleting
// destructor 0x82AF7F78) is the compiler's vptr over the base's virtual destructor; the four scalars
// follow the base. The compiler-generated deleting-destructor thunk (the vtable
// rewrite + the pool Deallocate(size 32)) is DROPPED per project policy; the base
// teardown runs via the implicit chained ~AptCharacterInst() and the sized operator delete below.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptCharacterInst.h"             // base AptCharacterInst (16 bytes)
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"      // the owned render item subtype

class EAStringC;          // SetTextValue / SetVarValue operands (string assignment)
class AptValue;           // text-format object pass-through
struct AptCIH;             // SetText / UpdateText scope node (the display-list node)

struct AptCharacterTextInst : public AptCharacterInst
{
    int32_t mMaxScroll;    // [c:0x10]
    float   mTextWidth;    // [c:0x14]
    float   mTextHeight;   // [c:0x18]
    float   mLength;       // [c:0x1C]

    // CreateCharacterInst 0x82AFFF70 allocates 32 bytes from the pool (off_8324D808) and runs the
    // base constructor only (no member is initialised there); the deleting destructor 0x82AF7F78
    // returns them with Deallocate(pool, this, 32).
    explicit AptCharacterTextInst(AptCharacter* pCharacter) : AptCharacterInst(pCharacter) {}

    // The reference declares its own virtual destructor for this leaf (AptCharacterInst.h:623); ARTIST's
    // deleting destructor 0x82AF7F78 stamps the leaf's vtable (0x82145F84) before chaining 0x82AF45C0,
    // as an own destructor does.
    virtual ~AptCharacterTextInst() {}
    static void* operator new(size_t size) { return gpAptSharedPtrPool->Allocate(size); }
    static void  operator delete(void* p, size_t size) { gpAptSharedPtrPool->Deallocate(p, size); }

    // ---- own cached layout scalars (read/written directly on the instance) ----
    APT_EXPORT float GetTextWidth() const { return mTextWidth; }            // @0x82AD58D0
    APT_EXPORT void  SetTextWidth(float fWidth) { mTextWidth = fWidth; }    // @0x82AD58D8
    APT_EXPORT float GetTextHeight() const { return mTextHeight; }          // @0x82AD58E0
    APT_EXPORT void  SetTextHeight(float fHeight) { mTextHeight = fHeight; }// @0x82AD58E8
    APT_EXPORT float GetLength() const { return mLength; }                  // @0x82AD58F0
    APT_EXPORT void  SetLength(float fLength) { mLength = fLength; }        // @0x82AD58F8
    APT_EXPORT void  SetMaxScroll(int nMaxScroll) { mMaxScroll = nMaxScroll; }  // @0x82AD5858

    // ---- const reads (straight through the render item) -----------------------
    APT_EXPORT int  GetTextColor() const;                  // @0x82AD5840
    APT_EXPORT uint32_t GetBackgroundColor() const;        // @0x82AD5870
    APT_EXPORT uint32_t GetBorderColor() const;            // @0x82AD5888
    APT_EXPORT int  GetAlignment() const;                  // @0x82AD58B8
    APT_EXPORT int GetBoxAlignment() const { return GetTextItemConst()->GetBoxAlignment(); }      // @0x82AD58A0
    // The flags word at +0x6C, whose setters are SetStateFlags and ClearStateFlags (export 0x0E6, between GetSize and GetString).
    APT_EXPORT uint32_t GetStateFlags() const { return GetTextItemConst()->GetStateFlags(); }     // @0x82AD5940
    APT_EXPORT int  GetScroll() const;                     // @0x82AD5860
    APT_EXPORT AptAssetString GetZID() const;                    // @0x82AD5830 (pointer-width handle on x64; XB1-verified)
    APT_EXPORT int  GetFontID() const;                     // @0x82AD5920
    APT_EXPORT float GetFontSize() const;                  // @0x82AD5910
    APT_EXPORT bool GetCreatedDynamic() const;             // @0x82AD5950
    APT_EXPORT bool GetDrawsBackground() const;            // @0x82AD5970
    APT_EXPORT bool GetDrawsBorder() const;                // @0x82AD5960
    APT_EXPORT bool GetMouseWheelEnabled() const;          // @0x82AD5980
    APT_EXPORT bool GetMultiline() const;                  // @0x82AD59A0
    APT_EXPORT bool GetWordWrap() const;                   // @0x82AD5990

    APT_EXPORT const EAStringC* GetTextValueConst() const; // @0x82AD5810
    APT_EXPORT EAStringC*       GetTextValueWritable();     // @0x82AE1DD0
    APT_EXPORT const EAStringC* GetVarValueConst() const;  // @0x82AD5820
    APT_EXPORT EAStringC*       GetVarValueWritable();      // @0x82AE1DF8

    APT_EXPORT const AptRect* GetBoundsConst() const;      // @0x82AD5900
    APT_EXPORT AptRect*       GetBoundsWritable();          // @0x82AE1FA8

    APT_EXPORT AptValue* GetTextFormatConst() const;       // @0x82AD5930
    APT_EXPORT AptValue* GetTextFormatWritable();          // @0x82AE2050

    // ---- writes (through the writable render item) ----------------------------
    APT_EXPORT void SetTextColor(int nColor);              // @0x82AE1E58
    APT_EXPORT void SetBackgroundColor(int nColor);        // @0x82AE1EB8
    APT_EXPORT void SetBorderColor(int nColor);            // @0x82AE1EF8
    APT_EXPORT void SetAlignment(int nAlignment);          // @0x82AE1F70
    APT_EXPORT void SetBoxAlignment(int nBoxAlignment);    // @0x82AE1F38
    APT_EXPORT void SetScroll(int nScroll);                // @0x82AE1E88
    APT_EXPORT void SetFontSize(float fSize);              // @0x82AE2020
    APT_EXPORT void SetDrawsBackground(bool bDraw);        // @0x82AE2170
    APT_EXPORT void SetDrawsBorder(bool bDraw);            // @0x82AE2130
    APT_EXPORT void SetMouseWheelEnabled(bool bEnabled);   // @0x82AE21B0
    APT_EXPORT void SetMultiline(bool bMultiline);         // @0x82AE2230
    APT_EXPORT void SetWordWrap(bool bWrap);               // @0x82AE21F0

    APT_EXPORT void       SetTextValue(const EAStringC& strText);   // @0x82AE66C0
    APT_EXPORT void       SetVarValue(const EAStringC& strVar);     // @0x82AE66F8
    APT_EXPORT void       SetBounds(const AptRect& rBounds);        // @0x82AE1FD0

    // Header-inline in the reference (AptCharacterInst.inl:1753: GetRenderItemDynamicTextWritable()->
    // SetCreatedDynamic); ARTIST expands it into createTextField (0x82B0BB64: GetRenderItemWritable, then the
    // created-dynamic bit, mFlags bit 27).
    APT_EXPORT void SetCreatedDynamic(bool bDynamic) { GetTextItemWritable()->SetCreatedDynamic(bDynamic); }
    APT_EXPORT void SetStateFlags(uint32_t uFlags);        // @0x82AE20B0
    APT_EXPORT void ClearStateFlags(uint32_t uFlags);      // @0x82AE2078

    APT_EXPORT void SetTextFormat(AptValue* pTextFormat);  // @0x82AECE08
    APT_EXPORT void SetZID(AptAssetString lpZID);                 // @0x82AE1E20

    // ---- bound-variable text resolution ---------------------------------------
    // SetText: bind/store the field text from the AS variable named by mVarValue,
    // resolved against the display-list scope node pScope. @0x82B05EF0
    void SetText(AptCIH* pScope);
    // UpdateText: like SetText but only restamps the render item (and marks it
    // dirty) when the resolved text actually changed. @0x82B06068
    void UpdateText(AptCIH* pScope);

    // The owned render item is always an AptRenderItemDynamicText for this leaf.
    AptRenderItemDynamicText* GetTextItemConst() const
    {
        return static_cast<AptRenderItemDynamicText*>(mpRenderItem);
    }
    AptRenderItemDynamicText* GetTextItemWritable()
    {
        return static_cast<AptRenderItemDynamicText*>(GetRenderItemWritable());
    }
};
