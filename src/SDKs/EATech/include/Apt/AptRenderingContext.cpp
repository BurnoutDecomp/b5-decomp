#include "SDKs/EATech/include/Apt/AptRenderingContext.h"

#include <cstring>   // memcpy

// ===========================================================================
//  AptRenderingContext member functions.
//
//  Store-for-store reconstruction from BURNOUT_X360_ARTIST.XEX; the X360 asm is
//  authoritative. See AptRenderingContext.h for the recovered member layout and
//  the address of each function.
//
//  The render hooks gAptFuncs.pfnSetVertexMatrix (X360 dword_8324E880) and
//  gAptFuncs.pfnSetColourTransform (X360 dword_8324E884) are the indirect calls
//  the X360 makes through the global Apt user-function table. The identity
//  singletons gAptIdentityMatrix (flt_8324E2B0) / gAptNullCXForm (off_82F73388)
//  reproduce the X360's pointer-identity short-circuits.
// ===========================================================================

// ---- AptRenderingContext @ 0x82AEB808 ------------------------------------
// Reset to the rendering identity: identity 2D vertex matrix, opaque-white
// (scale = 255) / zero-translate colour transform, both stack-top pointers at
// slot 0, and every colour-stack slot default-constructed (the X360 loop writes
// each slot's two helper vtable pointers and zeroes its eight channels -- that
// is exactly the AptCXForm default constructor). The vertex stack region is left
// uninitialised by the X360 ctor, so it is not touched here either.
AptRenderingContext::AptRenderingContext()
{
    AptColorHelperScale& rScale = mCurrentColourTransform.scale;
    AptColorHelperTranslate& rTranslate = mCurrentColourTransform.translate;
    const f32 kWhite = 255.0f;

    // ARTIST 0x82AEB8A4 sets RGB and alpha before the zero translations.
    rScale.SetValuef(AptColorHelper::Red, kWhite);
    rScale.SetValuef(AptColorHelper::Green, kWhite);
    rScale.SetValuef(AptColorHelper::Blue, kWhite);
    rScale.SetValuef(AptColorHelper::Alpha, kWhite);
    rTranslate.SetValuef(AptColorHelper::Red, 0.0f);
    rTranslate.SetValuef(AptColorHelper::Green, 0.0f);
    rTranslate.SetValuef(AptColorHelper::Blue, 0.0f);
    rTranslate.SetValuef(AptColorHelper::Alpha, 0.0f);

    mpVertexMatrixStackTop = mVertexStack;
    mpColourStackTop = mColourStack;

    mCurrentVertexMatrix.a = 1.0f;
    mCurrentVertexMatrix.b = 0.0f;
    mCurrentVertexMatrix.c = 0.0f;
    mCurrentVertexMatrix.d = 1.0f;
    mCurrentVertexMatrix.tx = 0.0f;
    mCurrentVertexMatrix.ty = 0.0f;
}

// ---- multMatrix @ 0x82ADA550 ---------------------------------------------
// 2D affine concatenation pDst = pSrc concatenated with pAppend. Either operand
// being the identity singleton short-circuits to a plain 24-byte copy of the
// other; otherwise the standard SWF 2x3 matrix product is written into pDst.
void AptRenderingContext::multMatrix(const AptMatrix* pSrc, const AptMatrix* pAppend,
                                     AptMatrix* pDst)
{
    if (pSrc != &gAptIdentityMatrix && pAppend != &gAptIdentityMatrix)
    {
        // Both inputs are copied before pDst can alias either input.
        const AptMatrix src = *pSrc;
        const AptMatrix append = *pAppend;

        pDst->a  = append.a * src.a + append.b * src.c;
        pDst->b  = append.a * src.b + append.b * src.d;
        pDst->c  = append.c * src.a + append.d * src.c;
        pDst->d  = append.c * src.b + append.d * src.d;
        pDst->tx = append.tx * src.a + append.ty * src.c + src.tx;
        pDst->ty = append.tx * src.b + append.ty * src.d + src.ty;
    }
    else
    {
        memcpy(pDst, pSrc == &gAptIdentityMatrix ? pAppend : pSrc, sizeof(AptMatrix));
    }
}

// ---- appendVertexMatrix @ 0x82ADA658 -------------------------------------
// Concatenate pMatrix onto the current vertex matrix in place (unless pMatrix is
// the identity singleton, which leaves the current matrix unchanged), then push
// the current matrix to the host renderer.
void AptRenderingContext::appendVertexMatrix(AptMatrix* pMatrix)
{
    if (pMatrix != &gAptIdentityMatrix)
    {
        multMatrix(&mCurrentVertexMatrix, pMatrix, &mCurrentVertexMatrix);
    }
    gAptFuncs.pfnSetVertexMatrix(&mCurrentVertexMatrix);   // dword_8324E880(this)
}

// ---- pushVertexMatrix (PS3 External @0x7E4650) ---------------------------
// Save the current vertex matrix onto the stack and advance the stack-top
// pointer (the matching save for popVertexMatrix). Recovered from the PS3
// External ELF, where it is a distinct entry point.
void AptRenderingContext::pushVertexMatrix()
{
    *mpVertexMatrixStackTop = mCurrentVertexMatrix;       // memcpy(top, this, 24)
    ++mpVertexMatrixStackTop;                             // *(this+24) += 24 bytes
}

// ---- popVertexMatrix @ 0x82ADA4F8 ----------------------------------------
// Pop one entry off the vertex stack and restore the now-top entry into the
// current vertex matrix, then push it to the renderer.
void AptRenderingContext::popVertexMatrix()
{
    --mpVertexMatrixStackTop;                              // *(this+24) -= 24 bytes
    mCurrentVertexMatrix = *mpVertexMatrixStackTop;        // memcpy(this, top, 24)
    gAptFuncs.pfnSetVertexMatrix(&mCurrentVertexMatrix);   // dword_8324E880(this)
}

// ---- setVertexMatrix (PS3 External @0x7E4690) ----------------------------
// Overwrite the current vertex matrix with pMatrix's six affine floats (store-for
// -store: a,b,c,d,tx,ty). A plain copy -- unlike append/pop it does NOT flush to
// the renderer; the caller (PushMatricesAbsolute) seats the world-space identity
// here, then appends the item's mask position matrix which performs the flush.
void AptRenderingContext::setVertexMatrix(const AptMatrix* pMatrix)
{
    mCurrentVertexMatrix.a  = pMatrix->a;
    mCurrentVertexMatrix.b  = pMatrix->b;
    mCurrentVertexMatrix.c  = pMatrix->c;
    mCurrentVertexMatrix.d  = pMatrix->d;
    mCurrentVertexMatrix.tx = pMatrix->tx;
    mCurrentVertexMatrix.ty = pMatrix->ty;
}

// ---- appendColourTransform @ 0x82AE0558 ----------------------------------
// Fold pCXForm into the current colour transform: the four scale channels are
// multiplied (and re-normalised by 1/255), the four translate channels are
// added, each result clamped to [-255, 255]. The null singleton leaves the
// current transform untouched. Finally push the current transform to the
// renderer. (flt_82010C1C * flt_82010C20 == (1/255) -- the X360 multiplies the
// scaled product by 1/255 via two constants.)
void AptRenderingContext::appendColourTransform(AptCXForm* pCXForm)
{
    static const f32 KF_CXFORM_CHANNEL_MIN = -255.0f;   // flt_821455F4
    static const f32 KF_CXFORM_CHANNEL_MAX =  255.0f;   // flt_82010C20
    static const f32 KF_INV_255            = 1.0f / 255.0f;  // flt_82010C1C

    if (pCXForm != &gAptNullCXForm)
    {
        // Scale channels: current[i] = clamp(append[i] * current[i] / 255).
        for (int liChannel = AptColorHelper::Alpha; liChannel <= AptColorHelper::Blue; ++liChannel)
        {
            const AptColorHelper::AptColorValue eChannel =
                static_cast<AptColorHelper::AptColorValue>(liChannel);

            f32 lfValue = pCXForm->scale.GetValuef(eChannel)
                        * mCurrentColourTransform.scale.GetValuef(eChannel)
                        * KF_INV_255;
            if (lfValue < KF_CXFORM_CHANNEL_MIN) { lfValue = KF_CXFORM_CHANNEL_MIN; }
            if (lfValue > KF_CXFORM_CHANNEL_MAX) { lfValue = KF_CXFORM_CHANNEL_MAX; }
            mCurrentColourTransform.scale.SetValuef(eChannel, lfValue);
        }

        // Translate channels: current[i] = clamp(append[i] + current[i]).
        for (int liChannel = AptColorHelper::Alpha; liChannel <= AptColorHelper::Blue; ++liChannel)
        {
            const AptColorHelper::AptColorValue eChannel =
                static_cast<AptColorHelper::AptColorValue>(liChannel);

            f32 lfValue = pCXForm->translate.GetValuef(eChannel)
                        + mCurrentColourTransform.translate.GetValuef(eChannel);
            if (lfValue < KF_CXFORM_CHANNEL_MIN) { lfValue = KF_CXFORM_CHANNEL_MIN; }
            if (lfValue > KF_CXFORM_CHANNEL_MAX) { lfValue = KF_CXFORM_CHANNEL_MAX; }
            mCurrentColourTransform.translate.SetValuef(eChannel, lfValue);
        }
    }

    gAptFuncs.pfnSetColourTransform(&mCurrentColourTransform);   // dword_8324E884(this+0x19C)
}

// ARTIST 0x82AEF0F0 saves the current colour transform and advances the stack.
void AptRenderingContext::pushColourTransform()
{
    *mpColourStackTop++ = mCurrentColourTransform;
}

// ARTIST 0x82AEB8F0 restores the transform from the popped stack entry.
void AptRenderingContext::popColourTransform()
{
    mCurrentColourTransform = *--mpColourStackTop;
}

// ---------------------------------------------------------------------------
// expandBoundingRect @0x82ADA6B0 (body recovered from the PS3 External ELF
// @0x7E1EF8; the X360 form is not in the exports). Transform pBounds' four corners
// by the 2D affine pMatrix (x' = a*x + c*y + tx, y' = b*x + d*y + ty) and grow
// pAccumulator (left/top = min, right/bottom = max) to include them. The console
// keeps a pMatrix==identity-singleton fast-path; it is folded into the general
// affine here (which yields the identical result for the identity matrix).
// ---------------------------------------------------------------------------
void AptRenderingContext::expandBoundingRect(const AptRect* pBounds, const AptMatrix* pMatrix, AptRect* pAccumulator)
{
    const float afCornerX[4] = { pBounds->fLeft,  pBounds->fRight, pBounds->fRight,  pBounds->fLeft };
    const float afCornerY[4] = { pBounds->fTop,   pBounds->fTop,   pBounds->fBottom, pBounds->fBottom };

    for (int i = 0; i < 4; ++i)
    {
        const float fX = pMatrix->a * afCornerX[i] + (pMatrix->c * afCornerY[i] + pMatrix->tx);
        const float fY = pMatrix->b * afCornerX[i] + (pMatrix->d * afCornerY[i] + pMatrix->ty);
        if (fX < pAccumulator->fLeft)   pAccumulator->fLeft   = fX;
        if (fX > pAccumulator->fRight)  pAccumulator->fRight  = fX;
        if (fY < pAccumulator->fTop)    pAccumulator->fTop    = fY;
        if (fY > pAccumulator->fBottom) pAccumulator->fBottom = fY;
    }
}
