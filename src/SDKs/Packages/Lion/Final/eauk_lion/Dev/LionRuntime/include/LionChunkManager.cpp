// cLionChunkManager / cLionChunk -- effect-chunk hierarchy teardown.
//
// Vendor code (eauk_lion), reconstructed from the X360 asm/pseudocode at
//   0x829086E8 cLionChunk::UnLink
//   0x8290ECE0 cLionChunkManager::AppDeInit
//   0x8290ABA0 cLionChunkManager::ChunkGroupDeAlloc
// against the DWARF layouts in LionChunkManager.h. Store-for-store faithful; members by
// name. These three functions are this TU's full recon ledger.

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionChunkManager.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

void cLionChunk::UnLink()
{
    if (mpParent)
    {
        if (mpParent->mpChild)
        {
            cLionChunk** lppSlot = &mpParent->mpChild;
            cLionChunk* lpItem = *lppSlot;
            while (lpItem)
            {
                if (lpItem == this)
                    break;
                lppSlot = &lpItem->mpNext;
                lpItem = *lppSlot;
            }
            if (lpItem)
            {
                *lppSlot = lpItem->mpNext;
                lpItem->mpNext = 0;
            }
        }
        mpParent = 0;
    }
}

void cLionChunkManager::ChunkGroupDeAlloc(cLionChunk* apChunk)
{
    if (apChunk)
    {
        cLionChunk* lpChunk = apChunk;
        do
        {
            cLionChunk* lpNext = lpChunk->mpNext;

            // Recurse into children first, then detach and free this node.
            ChunkGroupDeAlloc(lpChunk->mpChild);
            lpChunk->UnLink();

            lpChunk->mType    = 0;
            lpChunk->mpData   = 0;
            lpChunk->mpParent = 0;
            lpChunk->mpChild  = 0;
            lpChunk->mpNext   = 0;
            GetMe()->GetpAllocator()->Free(lpChunk, 0);

            lpChunk = lpNext;
        }
        while (lpChunk);
    }
}

void cLionChunkManager::AppDeInit()
{
    cLionChunk* lpChunk = mpChunks;
    while (lpChunk)
    {
        cLionChunk* lpNext = lpChunk->mpNext;

        // Free the chunk's child group, then detach the chunk from its parent (inlined
        // UnLink) and free it.
        ChunkGroupDeAlloc(lpChunk->mpChild);

        lpChunk->UnLink();

        lpChunk->mType    = 0;
        lpChunk->mpData   = 0;
        lpChunk->mpParent = 0;
        lpChunk->mpChild  = 0;
        lpChunk->mpNext   = 0;
        GetMe()->GetpAllocator()->Free(lpChunk, 0);

        lpChunk = lpNext;
    }
}

// ------------------------------------------------------------------------------------------------
// cLionChunkManager::GetMe / ::AppInit  (DWARF LionChunkManager.h:123 / h:15)
//
// NEITHER HAS A STANDALONE X360 BODY. GetMe is inlined at every call site (which is why
// cParticleSystem::AppDeInit @0x82911DF0 passes the literal `&off_83121DC8` as `this`), and
// AppInit is inlined into cParticleSystem::AppInit @0x82913810, where it is two stores:
//     off_83121DC8   = apAllocator   ; mpAllocator
//     dword_83121DCC = 0             ; mpChunks
//
// A file-scope object, NOT a function-local static: the console has no magic-static guard word
// beside it (the next .bss datum is 8 bytes later).
// ------------------------------------------------------------------------------------------------
cLionChunkManager cLionChunkManager::mSingleton; // ARTIST 0x83121DC8.

void cLionChunkManager::AppInit(EA::Allocator::ITaggedAllocator* apAllocator)
{
    mpAllocator = apAllocator;
    mpChunks    = 0;
}

// ----------------------------------------------------------------------------
// The chunk-type names (DWARF LionChunkManager.cpp:143 / :189; static, so internal linkage).
// ARTIST .data: sKeyString[33] @0x82F348D0, cKeyStringTable {33, 0x82F348D0} @0x82F369AC; the start-up
// initialiser 0x82C70470 (_cinit slot 0x82CD30A4) is `b cKeyStringTable::BuildHashes`.
// ----------------------------------------------------------------------------
// LionChunkManager.cpp:143
static sKeyString gLionChunkTypeStrings[33] =
{
    { 0, "unknown", 0 },
    { 1, "LION_EFFECT", 0 },
    { 2, "LION_GEOM", 0 },
    { 3, "LION_FORCES", 0 },
    { 4, "LION_PARTICLES", 0 },
    { 5, "LION_POSTPRO", 0 },
    { 6, "LION_LIGHTS", 0 },
    { 7, "LION_TRAILS", 0 },
    { 8, "DESCRIPTOR", 0 },
    { 9, "BEHAVIOUR", 0 },
    { 10, "MATERIAL", 0 },
    { 11, "WAVEFORM_ALPHA", 0 },
    { 12, "WAVEFORM_RGB", 0 },
    { 13, "WAVEFORM_X", 0 },
    { 14, "WAVEFORM_Y", 0 },
    { 15, "WAVEFORM_Z", 0 },
    { 16, "POSTPRO_BEHAVIOUR", 0 },
    { 17, "POSTPRO_DESCRIPTOR", 0 },
    { 18, "LIGHT_BEHAVIOUR", 0 },
    { 19, "LIGHT_DESCRIPTOR", 0 },
    { 20, "GROPER", 0 },
    { 21, "GROPER_PASS", 0 },
    { 22, "GROPER_UV", 0 },
    { 23, "GROPER_BINDGROUP", 0 },
    { 24, "GROPER_BINDING", 0 },
    { 25, "GROPER_STATE", 0 },
    { 26, "GROPER_WAVEFORM_ALPHA", 0 },
    { 27, "GROPER_WAVEFORM_ALPHATEST", 0 },
    { 28, "GROPER_WAVEFORM_MIPMAPBIAS", 0 },
    { 29, "GROPER_WAVEFORM_RGB", 0 },
    { 30, "GROPER_WAVEFORM_UV", 0 },
    { 32, "GEOM_BEHAVIOUR", 0 },
    { 31, "GEOM_DESCRIPTOR", 0 },
};

// LionChunkManager.cpp:189
static cKeyStringTable gLionChunkTypeTable(gLionChunkTypeStrings, 33);
