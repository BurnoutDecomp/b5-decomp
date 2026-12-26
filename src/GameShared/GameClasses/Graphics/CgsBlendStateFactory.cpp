#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
// Reconstructed from the shipped console build of
//   CgsBlendStateFactory::Construct  (2248 bytes, 562 instructions)
//
// Builds the fixed set of nine blend states the renderer, the post-fx chain and the
// dispatch interpreter select between. GetState is inlined into its readers.
//
// BrnRendererModule initializes this factory before dispatch. Slots 7/8 are
// the original depth-only states at 83010F8C/83010F90, selected by the mesh
// interpreter's alpha-test flag (ARTIST 827F5E64..5E80).
// =============================================================================

// The definition of the private static table declared in the header. The console's
// saBlendStates[0..8] are nine consecutive words; all nine read zero in the shipped
// image, i.e. the table is zero-initialised storage and Construct is what fills it.
// The initialiser is explicit: ARTIST keeps the table (0x83010F70) among the .bss objects that have one, after mgStateLibrary
// (0x83010F20) and before sbIsDuringInstanceCollection (0x83010F94); without it the compiler places it before the instance buffer.
renderengine::BlendMaterialState* CgsBlendStateFactory::saBlendStates[E_FACTORY_BLEND_STATE_COUNT] = { 0 };

#define CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsBlendStateFactory.cpp"

// CgsBlendStateFactory.cpp:44, ARTIST 0x827EB2D8. Clears the table and builds the nine states. DWARF: one resource (:46), the
// counter (:47) and one parameter block per state (:60 .. :208); slot 5 names its render target (:151). A member function: the
// allocator arrives in the second argument register.
void CgsBlendStateFactory::Construct(rw::IResourceAllocator* lpAllocator)
{
    rw::Resource lResource;
    u32 i;
    for (i = 0; i < E_FACTORY_BLEND_STATE_COUNT; ++i)
    {
        saBlendStates[i] = 0;
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Opaque_Modulate_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 71);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Transparent_Modulate_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 89);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Transparent_Additive_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 107);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_SUBTRACT);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_SUBTRACTIVE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_SUBTRACTIVE_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Transparent_Subtractive_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 125);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_ALPHA_ONE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_ALPHA_ONE_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Transparent_AdditiveAlphaOne_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 143);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        renderengine::RenderTargetState::TargetID lTargetID = renderengine::RenderTargetState::TARGETID_COLOR0;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(lTargetID, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(lTargetID, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(lTargetID, D3DBLENDOP_ADD);
        lBlendStateParams.SetSourceAlpha(lTargetID, D3DBLEND_ZERO);
        lBlendStateParams.SetDestinationAlpha(lTargetID, D3DBLEND_ONE);
        lBlendStateParams.SetOperationAlpha(lTargetID, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(lTargetID, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_RGB_NO_ALPHA_TEST_DEST_RGB] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_RGB_NO_ALPHA_TEST_DEST_RGB],
            "saBlendStates[ eFactoryBlendState_Transparent_AdditiveRGB_NoAlphaTest_DestRGB ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 165);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVDESTCOLOR);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_INV_DEST_COLOR_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_INV_DEST_COLOR_NO_ALPHA_TEST_DEST_RGBA],
            "saBlendStates[ eFactoryBlendState_Transparent_AdditiveInvDestColor_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 183);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, false, false, false, false);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST],
            "saBlendStates[ eFactoryBlendState_NoColourWrite_NoAlphaTest ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 201);
    }

    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(true);
        lBlendStateParams.SetAlphaTestReference(0x80);
        lBlendStateParams.SetAlphaTestFunction(D3DCMP_GREATER);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, false, false, false, false);
        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_ALPHA_TEST] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_ALPHA_TEST],
            "saBlendStates[ eFactoryBlendState_NoColourWrite_AlphaTest ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 221);
    }
}

// ARTIST vtable 0x820CDC1C, slot +0x04 targets the shared return at 0x8284CB38.
void CgsBlendStateFactory::Destruct()
{
}

// ARTIST vtable slot +0x08 targets the shared true return at 0x82C296C8.
bool CgsBlendStateFactory::Prepare()
{
    return true;
}
