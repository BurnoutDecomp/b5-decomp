// ARTIST link unit 35 (0x827E6790-0x828020C8), DWARF CgsGraphicsUnity.cpp.
// Order follows Appendix A of the unity map. Split providers occupy their original member slots.

// ARTIST holds the <exception> header's static `_bad_alloc_Message` (0x82000B1C; XDK include/xbox/exception:348)
// in .data at 0x82F30F44 and 0x82F30F48, directly before MATERIAL_ANIMATION_LENGTH (0x82F30F4C), so that header
// was parsed before CgsMaterialAnimation.h in this unit. A symbol emitted first in the plain .data makes the XDK
// anchor the three animation pointers on the first one; with something before them it anchors on the highest
// (ARTIST `addi r30,r11,0xf50` in SteppedLoopAnimation::OnCalculateOffset 0x827F0290, loads at -4 / 0).
// A header's assert path depends on the unit that holds the body: ARTIST's own copies of CgsInstance.h's GetInstance and
// CgsModel.h's GetLodDistance load the relative spelling at 0x822A3DC0 / 0x822A0C30 (the defaults of the two path macros) and
// the lowercase absolute spelling where this unit inlines them into InstanceListResourceType::PostFixUp (the loads at
// 0x827E6F24 / 0x827E6F34 take the strings at 0x820D4DD8 and 0x820D4FA0, each starting `d:\p4\b5_main\...`:
// `d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\graphics\CgsModel.h` and `...\instances\CgsInstance.h`).
#define CGS_ARTIST_CGSMODEL_RELATIVE_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\CgsModel.h"
#define CGS_ARTIST_CGSINSTANCE_H_PATH "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\instances\\CgsInstance.h"
#include <exception>
// ARTIST's constant block opens with CgsUnicode.h's three tables (0x820D1710..0x820D182F), before the resource type names (0x820D1830).
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "CgsMaterialAssembly.cpp"
// Before CgsModel.cpp: ARTIST lays the .bss objects that have an initialiser down in definition order, and saBlendStates (0x83010F70) is the
// first of them, directly before CgsModel.cpp's sbIsDuringInstanceCollection (0x83010F94).
#include "CgsBlendStateFactory.cpp"
#include "CgsModel.cpp"
#include "Instances/CgsInstanceListResourceType.cpp"
#include "CgsCamera.cpp"
#include "ImmediateMode/CgsIm2d.cpp"
#include "ImmediateMode/CgsIm2dColTex.cpp"
#include "ImmediateMode/CgsIm2dUntex.cpp"
#include "CgsRenderTarget.cpp"
#include "CgsBufferedDispatchFrame.cpp"
#include "ImmediateMode/CgsIm2dTransform.cpp"
#include "ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.cpp"
#include "ImmediateMode/CgsIm3d.cpp"
#include "ImmediateMode/CgsIm3dUntex.cpp"
#include "ImmediateMode/CgsIm3dZOnly.cpp"
#include "ImmediateMode/CgsImRenderer.cpp"
#include "ImmediateMode/CgsImRendererBlendState.cpp"
#include "Dispatch/shadowingdevice.cpp"
#include "CgsShaderConstants.cpp"
#include "CgsShaderConstantTable.cpp"
#include "Dispatch/CgsOcclusionCullManager.cpp"
#include "Dispatch/CgsPackedOobb.cpp"
// CgsDispatcherCommands.cpp:1223-1250 in DecFIGS, ARTIST 0x827EE478.
#include "Dispatch/CgsDrawRenderableFrustumTest.cpp"
#include "Dispatch/CgsDispatcherCommands.cpp"
#include "Dispatch/CgsDispatcher.cpp"
#include "Dispatch/CgsGraphicsDispatchList.cpp"
#include "Dispatch/parameter.cpp"
#include "Dispatch/parametersemantic.cpp"
#include "Dispatch/renderablemesh.cpp"
#include "Dispatch/CgsMaterialAnimation.cpp"
#include "Dispatch/renderable.cpp"
#include "CgsShaderConstantHashTable.cpp"
#include "Resources/CgsShaderTechniqueResourceType.cpp"
#include "Font/CgsFontRenderer.cpp"
#include "MoviePlayer/CgsMoviePlayer.cpp"
#include "MoviePlayer/CgsMoviePlayerChunkBuffer.cpp"
#include "MoviePlayer/CgsMovieVideoRenderer.cpp"
#include "Resources/CgsVideoDataResource.cpp"
#include "CgsDepthStencilStateFactory.cpp"
#include "CgsRasterizerStateFactory.cpp"
#include "Instances/CgsInstance.cpp"
