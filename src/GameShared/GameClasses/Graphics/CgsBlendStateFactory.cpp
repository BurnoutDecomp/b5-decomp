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
renderengine::BlendMaterialState* CgsBlendStateFactory::saBlendStates[E_FACTORY_BLEND_STATE_COUNT];

#define CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsBlendStateFactory.cpp"

// CgsBlendStateFactory::Construct @ 0x827EB2D8 (DWARF cpp:44, locals lResource :46, i :47 and one lBlendStateParams per state,
// :60, :78, ...): clears the table, then fills each slot from a parameter block of its own.
void CgsBlendStateFactory::Construct(rw::IResourceAllocator* lpAllocator)
{
    rw::Resource lResource;
    uint32_t     i;

    for (i = 0; i < E_FACTORY_BLEND_STATE_COUNT; ++i)
    {
        saBlendStates[i] = 0;
    }

    // Opaque_Modulate_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Opaque_Modulate_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 71);
    }

    // Transparent_Modulate_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Transparent_Modulate_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 89);
    }

    // Transparent_Additive_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Transparent_Additive_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 107);
    }

    // Transparent_Subtractive_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_SUBTRACT);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_SUBTRACTIVE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_SUBTRACTIVE_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Transparent_Subtractive_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 125);
    }

    // Transparent_AdditiveAlphaOne_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_ALPHA_ONE_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_ALPHA_ONE_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Transparent_AdditiveAlphaOne_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 143);
    }

    // Transparent_AdditiveRGB_NoAlphaTest_DestRGB
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetSourceAlpha(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetDestinationAlpha(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetOperationAlpha(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_RGB_NO_ALPHA_TEST_DEST_RGB] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_RGB_NO_ALPHA_TEST_DEST_RGB],
                      "saBlendStates[ eFactoryBlendState_Transparent_AdditiveRGB_NoAlphaTest_DestRGB ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 165);
    }

    // Transparent_AdditiveInvDestColor_NoAlphaTest_DestRGBA
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVDESTCOLOR);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, true, true, true, true);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_INV_DEST_COLOR_NO_ALPHA_TEST_DEST_RGBA] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_INV_DEST_COLOR_NO_ALPHA_TEST_DEST_RGBA],
                      "saBlendStates[ eFactoryBlendState_Transparent_AdditiveInvDestColor_NoAlphaTest_DestRGBA ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 183);
    }

    // NoColourWrite_NoAlphaTest
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(false);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetColorWriteEnable(renderengine::RenderTargetState::TARGETID_COLOR0, false, false, false, false);

        lResource = lpAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST] = renderengine::BlendState::Initialize(lResource, lBlendStateParams);
        CGS_ASSERT_AT(saBlendStates[E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST],
                      "saBlendStates[ eFactoryBlendState_NoColourWrite_NoAlphaTest ]", CGS_ARTIST_CGSBLENDSTATEFACTORY_FILE, 201);
    }

    // NoColourWrite_AlphaTest
    {
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetBlendEnable(false);
        lBlendStateParams.SetAlphaTestEnable(true);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        lBlendStateParams.SetAlphaTestFunction(D3DCMP_GREATER);
        lBlendStateParams.SetAlphaTestReference(0x80);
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
