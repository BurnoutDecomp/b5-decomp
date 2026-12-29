// BrnGraphicsUnity: one of ARTIST's unity translation units (DWARF compile unit BrnGraphicsUnity.cpp,
// references/DecFIGS/dwarfdump/_compile/BrnGraphicsUnity.cpp), ARTIST 0x823F5568-0x8240E328.
// Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x...: d:\p4\b5_main\burnout\main\code\gamesource\unity\../Graphics/BrnRendererModule.cpp
// and ...\unity\../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxrendertarget.cpp for the SDK members).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 52/58 transitions forward, 7 passes; scratch unity/UNITY_MAP.md "BrnGraphicsUnity").

// ARTIST's block goes from 0x8203B910 straight to 0x8203B914: no "REPLAY " and no 13.57 of the stream header.
#define BRN_UNIT_WITHOUT_REPLAY_STREAM_HEADER
#include "../Graphics/BrnRendererModule.cpp"
#include "../Graphics/BrnCoronaTypeParams.cpp"  // holds functions of BrnCoronaManager.cpp (x360 tree split)
#include "../Graphics/ImmediateMode/BrnIm3d.cpp"
#include "../Graphics/BrnRendererModuleIO.cpp"
#include "../Graphics/BrnRendererModuleIO_Dispatch_IOHelper.cpp"  // holds functions of BrnRendererModuleIO.cpp (x360 tree split)
#include "../Graphics/BrnRendererModuleIO_OutputBuffer_Accessors.cpp"  // holds functions of BrnRendererModuleIO.cpp (x360 tree split)
#include "../Graphics/BrnRendererMemory.cpp"
#include "../Graphics/BrnShaderConstantsFrame.cpp"
#include "../Graphics/BrnBlobbyShadowManager.cpp"
#include "../Graphics/BrnCoronaManager.cpp"
#include "../Graphics/BrnSkyDomeManager.cpp"
#include "../Graphics/BrnEffectsArbitrator.cpp"
#include "../Graphics/BrnShadowMapRenderManager.cpp"
#include "../Graphics/BrnRendererModuleDebugComponent.cpp"
#include "../Graphics/BrnSunCorona.cpp"
#include "../Graphics/PostFx/BrnPostFxBloom.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxcolourcube.cpp"
#include "../Graphics/PostFx/BrnPostFx.cpp"
#include "../Graphics/PostFx/BrnPostFxShader.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxdof.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxhelper.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxrendertarget.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxrendertargetdebugger.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxtint.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxvignette.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxb4blur.cpp"
