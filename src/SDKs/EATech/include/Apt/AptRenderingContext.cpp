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
    mCurrentVertexMatrix = *pMatrix;   // one memcpy of 24 bytes (0x82AEF27C..0x82AEF288)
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
    if (pCXForm != &gAptNullCXForm)
    {
        mCurrentColourTransform.scale.SetValuef(AptColorHelper::Alpha,
            pCXForm->scale.GetValuef(AptColorHelper::Alpha) * mCurrentColourTransform.scale.GetValuef(AptColorHelper::Alpha) * (1.0f / 255.0f));
        mCurrentColourTransform.scale.SetValuef(AptColorHelper::Red,
            pCXForm->scale.GetValuef(AptColorHelper::Red) * mCurrentColourTransform.scale.GetValuef(AptColorHelper::Red) * (1.0f / 255.0f));
        mCurrentColourTransform.scale.SetValuef(AptColorHelper::Green,
            pCXForm->scale.GetValuef(AptColorHelper::Green) * mCurrentColourTransform.scale.GetValuef(AptColorHelper::Green) * (1.0f / 255.0f));
        mCurrentColourTransform.scale.SetValuef(AptColorHelper::Blue,
            pCXForm->scale.GetValuef(AptColorHelper::Blue) * mCurrentColourTransform.scale.GetValuef(AptColorHelper::Blue) * (1.0f / 255.0f));

        mCurrentColourTransform.translate.SetValuef(AptColorHelper::Alpha,
            pCXForm->translate.GetValuef(AptColorHelper::Alpha) + mCurrentColourTransform.translate.GetValuef(AptColorHelper::Alpha));
        mCurrentColourTransform.translate.SetValuef(AptColorHelper::Red,
            pCXForm->translate.GetValuef(AptColorHelper::Red) + mCurrentColourTransform.translate.GetValuef(AptColorHelper::Red));
        mCurrentColourTransform.translate.SetValuef(AptColorHelper::Green,
            pCXForm->translate.GetValuef(AptColorHelper::Green) + mCurrentColourTransform.translate.GetValuef(AptColorHelper::Green));
        mCurrentColourTransform.translate.SetValuef(AptColorHelper::Blue,
            pCXForm->translate.GetValuef(AptColorHelper::Blue) + mCurrentColourTransform.translate.GetValuef(AptColorHelper::Blue));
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
    float afCornerX[4];
    float afCornerY[4];
    float afX[4];
    float afY[4];

    afCornerX[0] = pBounds->fLeft;
    afCornerY[0] = pBounds->fTop;
    afCornerX[1] = pBounds->fRight;
    afCornerY[1] = pBounds->fTop;
    afCornerX[2] = pBounds->fRight;
    afCornerY[2] = pBounds->fBottom;
    afCornerX[3] = pBounds->fLeft;
    afCornerY[3] = pBounds->fBottom;

    // Without a matrix ARTIST leaves both result arrays unset (0x82ADA6E4 branches past the two loops).
    if (pMatrix)
    {
        if (pMatrix == &gAptIdentityMatrix)
        {
            for (int i = 0; i < 4; ++i)
            {
                afX[i] = afCornerX[i] + pMatrix->tx;
                afY[i] = afCornerY[i] + pMatrix->ty;
            }
        }
        else
        {
            for (int i = 0; i < 4; ++i)
            {
                afX[i] = pMatrix->a * afCornerX[i] + pMatrix->c * afCornerY[i] + pMatrix->tx;
                afY[i] = pMatrix->b * afCornerX[i] + pMatrix->d * afCornerY[i] + pMatrix->ty;
            }
        }
    }

    for (int i = 0; i < 4; ++i)
    {
        if (afX[i] < pAccumulator->fLeft)
            pAccumulator->fLeft = afX[i];
        if (afX[i] > pAccumulator->fRight)
            pAccumulator->fRight = afX[i];
        if (afY[i] < pAccumulator->fTop)
            pAccumulator->fTop = afY[i];
        if (afY[i] > pAccumulator->fBottom)
            pAccumulator->fBottom = afY[i];
    }
}
