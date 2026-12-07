// Bodies for the network image (mugshot) debug component, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct    @ 0x82586428
//   Destruct     @ 0x825864D0
//   GetName      @ 0x82586520
//   OnActivate   @ 0x8258AFF0
//   Release      @ 0x8258B048
//
// As elsewhere, the decompiler's `BaseCollisionGenerator::Destruct(this)` at the head of Construct /
// tail of Destruct is the folded base CgsDev::DebugComponent::Construct() / ::Destruct() (the X360
// image folds every trivial body onto one shared address). The unnamed register/unregister helpers
// (sub_8282F720 / sub_8282D720) are the named DebugComponent menu API. The "Encode and save image"
// callback is EncodeMugshotAtSelectedQuality (its address is folded onto the same shared empty thunk
// in this build, so IDA mis-labels it; the menu name and the matching Unregister pin its identity).

#include "GameSource/Network/Debug Components/BrnNetworkImageManagerDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_BRNNETWORKIMAGEMANAGERDEBUGCOMPONENT_CPP_FILE "..\\..\\..\\GameSource\\Network/Debug Components/BrnNetworkImageManagerDebugComponent.cpp"
namespace BrnNetwork
{
    void ImageManagerDebugComponent::Construct( NetworkImageManager* lpImageManager,
                                                CgsNetwork::NetworkTextureDXTCompress* lpTextureCompressor )
    {
        // ARTIST 0x82586440: the base two-phase init first (folded onto 0x8284CB38).
        DebugComponent::Construct();
        mImage.Construct();
        mCompressedImage.Construct();
        miImageQuality = 0;
        miNumEncodes   = 0;
        mbRenderImage  = false;

        CGS_ASSERT_AT(lpImageManager != 0,
            "lpImageManager",
            CGS_ARTIST_BRNNETWORKIMAGEMANAGERDEBUGCOMPONENT_CPP_FILE, 59 /* ARTIST 0x82586488 */);
        mpImageManager = lpImageManager;

        CGS_ASSERT_AT(lpTextureCompressor != 0,
            "lpTextureCompressor",
            CGS_ARTIST_BRNNETWORKIMAGEMANAGERDEBUGCOMPONENT_CPP_FILE, 62 /* ARTIST 0x825864B0 */);
        mpTextureCompressor = lpTextureCompressor;

        Register();
    }

    void ImageManagerDebugComponent::Destruct()
    {
        mCompressedImage.Destruct();
        mImage.Destruct();
        miImageQuality = 0;
        miNumEncodes   = 0;
        mbRenderImage  = false;
        CgsDev::DebugComponent::Destruct();   // base teardown
    }

    const char* ImageManagerDebugComponent::GetName() const
    {
        return "Images";
    }

    // The component sits in the "Network" debug-menu folder.
    const char* ImageManagerDebugComponent::GetPath() const
    {
        return "Network";
    }

    // Nothing to allocate.
    bool ImageManagerDebugComponent::Prepare( CgsMemory::HeapMalloc* /*lpHeapMalloc*/ )
    {
        return true;
    }

    // No per-frame work and nothing kept of the handed-over picture in this build.
    void ImageManagerDebugComponent::PreWorldUpdate()
    {
    }

    void ImageManagerDebugComponent::SetImageToEncode( const char* /*lpcImage*/ )
    {
    }

    // The "Encode and save image" action does nothing in this build.
    void ImageManagerDebugComponent::EncodeMugshotAtSelectedQuality( void* /*lpData*/ )
    {
    }

    // Wire up the encode action + the quality slider when the debug menu opens this component.
    void ImageManagerDebugComponent::OnActivate()
    {
        RegisterFunction( &EncodeMugshotAtSelectedQuality, this, "Encode and save image" );
        RegisterVariable( &miImageQuality, "Encode Quality" );
    }

    // Tear down the menu registrations this component added in OnActivate.
    bool ImageManagerDebugComponent::Release()
    {
        UnregisterFunction( &EncodeMugshotAtSelectedQuality, 0 );
        UnregisterVariable( &miImageQuality );
        return true;
    }
}
