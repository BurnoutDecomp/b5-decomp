// ===========================================================================
// EATech Apt -- AptValueVector method bodies.
//
// Reconstructed store-for-store from the X360 ARTIST.XEX pseudocode/asm.
//
// Family (A) -- the `AptValue>` operand-stack template (top@+0, capacity@+4):
//     PopAndPush  @ 0x82ADBAB8   SafePop  @ 0x82ADBB58   pop @ 0x82ADBBD0
//     Shutdown    @ 0x82AE14F0   shutdown @ 0x82AE15A0
//
// Family (B) -- the real `AptValueVector::*` symbols (capacity@+0, top@+4):
//     ctor @ 0x82AE32F0   GetAt   @ 0x82ADBFD0
//     SetAt          @ 0x82ADBFE0                    RemoveAt@ 0x82ADBFF0
//     ReleaseValues  @ 0x82ADCF60
//   (GetNumValues @0x82AD5228 / IsVectorFull @0x82ADC130 are inline in the .h.)
//
// The two families share this 12-byte storage but swap the role of +0/+4; see
// the layout-collision NOTE in AptValueVector.h. No reference/DWARF body exists for
// either class.
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82ADBFF0.
#if defined(_XBOX) && defined(_MSC_VER)
#endif

#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValuePtrStack.h"

#include <cstring>   // memmove (RemoveAt tail shift)

// PopAndPush @ 0x82ADBAB8. The replacement can already be in the stack.
void AptValueVector::PopAndPush(int32_t nCount, AptValue* pValue)
{
    if (mnTop >= nCount)
    {
        pValue->AddRef();
        for (int32_t i = 1; i <= nCount; ++i)
            mppItems[mnTop - i]->Release();
        mppItems[mnTop - nCount] = pValue;
        mnTop = mnTop - nCount + 1;
    }
}

// ---------------------------------------------------------------------------
// SafePop @ 0x82ADBB58
//
// asm:
//   r30=this r29=nCount
//   if (nCount <= 0)         skip
//   if (mnTop < nCount)      skip
//   for (i=1; i<=nCount; ++i)
//       item = mppItems[mnTop - i]
//       item->vtbl[+4](item)                     // Release
//   mnTop -= nCount
// ---------------------------------------------------------------------------
void AptValueVector::SafePop(int32_t nCount)
{
    if (nCount > 0 && mnTop >= nCount)
    {
        for (int32_t i = 1; i <= nCount; ++i)
        {
            AptValue* pItem = mppItems[mnTop - i];
            pItem->Release();
        }

        mnTop -= nCount;
    }
}

// ---------------------------------------------------------------------------
// pop @ 0x82ADBBD0 -- release the top value before decrementing.
// The virtual Release is void. The ARTIST callers, including
// AptIntervalTimer::CleanParams at 0x82ADF148, discard r3 after the call.
// ---------------------------------------------------------------------------
void AptValueVector::pop()
{
    mppItems[mnTop - 1]->Release();
    --mnTop;
}

// ---------------------------------------------------------------------------
// PopValue -- the x64 export's pop-WITHOUT-Release twin of pop @0x82ADBBD0
// (phase-0 signature-parity item): pre-decrement the live top and hand the
// popped value to the caller, who now owns the reference (no vtbl Release call
// -- the ONE difference from pop()). No bounds check, matching pop().
// ---------------------------------------------------------------------------
AptValue* AptValueVector::PopValue()
{
    return mppItems[--mnTop];
}

// ---------------------------------------------------------------------------
// Shutdown @ 0x82AE14F0
//
// asm:
//   r31=this
//   r4 = mppItems (+8)
//   if (r4) Deallocate(off_8324D808, mppItems, 4 * mnCapacity)
//   mnCapacity = 0 (+4); mnTop = 0 (+0); mppItems = 0 (+8)
// Store order matches the binary: free first, then clear capacity, top, items.
// ---------------------------------------------------------------------------
void AptValueVector::Shutdown()
{
    if (mppItems)
    {
        gpAptOperandStackPool->Deallocate(mppItems, sizeof(AptValue*) * mnCapacity);
    }

    mnCapacity = 0;
    mnTop = 0;
    mppItems = 0;
}

// ARTIST 0x82AE1548. An empty stack with room for nCapacity values.
template<>
AptValuePtrStack<AptValue>::AptValuePtrStack(int32_t nCapacity)
    : mnTop(0), mnCapacity(nCapacity), mppItems(0)
{
    mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCapacity));
}

// ARTIST 0x82AE15A0. Release a scoped interpreter stack's backing slots.
template<>
void AptValuePtrStack<AptValue>::shutdown()
{
    if (mppItems)
        gpNonGCPoolManager->Deallocate(mppItems, sizeof(AptValue*) * mnCapacity);

    mnCapacity = 0;
    mnTop = 0;
    mppItems = 0;
}

template<>
void AptValuePtrStack<AptValue>::pop()
{
    mppItems[mnTop - 1]->Release();
    --mnTop;
}

// ---------------------------------------------------------------------------
// ARTIST 0x82AE32F0. Deferred vectors store capacity at +0 and count at +4.
AptValueVector::AptValueVector(int32_t nCapacity)
    : mnTop(nCapacity), mnCapacity(0)
{
    mppItems = static_cast<AptValue**>(
        gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCapacity));
}

// ---------------------------------------------------------------------------
// AptValueVector::GetAt  @0x82ADBFD0
//
// asm:
//   r11 = *(+8) (items); r10 = 4*nIndex; r3 = items[nIndex]
// ---------------------------------------------------------------------------
AptValue* AptValueVector::GetAt(int32_t nIndex)
{
    return mppItems[nIndex];   // [c:+0x08]
}

// ---------------------------------------------------------------------------
// AptValueVector::SetAt  @0x82ADBFE0
//
// asm:
//   r11 = *(+8) (items); r10 = 4*nIndex; items[nIndex] = pValue
// ---------------------------------------------------------------------------
void AptValueVector::SetAt(int32_t nIndex, AptValue* pValue)
{
    mppItems[nIndex] = pValue;   // [c:+0x08]
}

// (IsVectorFull @0x82ADC130 is header-inline: AptValueVector.h; ARTIST expands it in ClearCIH 0x82AF6450 and keeps the copy.)

// ---------------------------------------------------------------------------
// ReleaseValues @0x82ADCF60 uses the deferred-release count at +4. A live
// reference clears the release marker; an unreferenced value is force-deleted.
// ---------------------------------------------------------------------------
void AptValueVector::ReleaseValues()
{
    while (mnCapacity != 0)
    {
        AptValue** pItems = mppItems;
        const int32_t nIndex = mnCapacity - 1;
        mnCapacity = nIndex;
        AptValue* pValue = pItems[nIndex];
        if (pValue->getRefCount() != 0)
        {
            pValue->ClearReleaseAtEnd();
            continue;
        }
        pValue->ForceDelete();
    }
}

// ---------------------------------------------------------------------------
// AptValueVector::RemoveAt  @0x82ADBFF0
//
// asm (family-(B): live count at +0x04 == mnCapacity member):
//   r11 = *(+4); addic. r11, -1; *(+4) = r11        // top -= 1, CR0 = (top==0)
//   beq skip                                         // if (top == 0) skip memmove
//   cmpw nIndex, top; beq skip                       // if (nIndex == top) skip
//   items = *(+8);
//   memmove(items + 4*nIndex, items + 4*nIndex + 4, 4*(top - nIndex))
// skip:
//   items = *(+8); items[*(+4)] = 0                  // clear vacated top slot
//
// Does not Release the removed value -- the caller owns it (matches X360).
// Family-(B) live count is +0x04 (mnCapacity member), not +0x00.
// ---------------------------------------------------------------------------
void AptValueVector::RemoveAt(int32_t nIndex)
{
    // Drop one element; the live count (+0x04) shrinks by one first.
    const int32_t nNewTop = mnCapacity - 1;   // [c:+0x04]
    mnCapacity = nNewTop;

    // Shift the tail (nIndex .. nNewTop) down by one slot, unless we removed the
    // (new) last element or the vector is now empty -- in those cases the
    // memmove would be a no-op / out of range, so it is skipped (the asm's two
    // early branches).
    if (nNewTop != 0 && nIndex != nNewTop)
    {
        memmove(&mppItems[nIndex],          // [c:+0x08]
                &mppItems[nIndex + 1],
                sizeof(AptValue*) * (nNewTop - nIndex));
    }

    // Clear the now-vacated top slot (items[live count]).
    mppItems[mnCapacity] = 0;   // [c:+0x08]
}
