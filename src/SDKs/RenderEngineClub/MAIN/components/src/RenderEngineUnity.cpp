// The components of the render engine library, one object in ARTIST: the functions of these files alternate in 0x82B60730..0x82B63D2C
// (texture.cpp 0x82B60B98 and 0x82B629D8, device.cpp 0x82B61850, 0x82B63298 and 0x82B63840), and callers rely on registers and stack
// slots only a visible callee leaves free: Xbox2ResolveTo 0x82B62300 keeps r6 / r7 over Texture::GetWidth, and
// InitializeGlobalBuffers 0x82B63840 has two resources and the front buffer's parameters in one slot (0x50). The helpers behind it
// (statehelper, vertexbufferhelper, meshhelper) do not see these bodies (0x82B63E10 saves registers over VertexFormatGetStride):
// they stand alone. The file name and the order of the includes are ours, the order after the addresses.
#include "indexbuffer.cpp"
#include "pixelbuffer.cpp"
#include "states/programbuffer.cpp"
#include "states/samplerstate.cpp"
#include "states/texturestate.cpp"
#include "states/rendertargetstate.cpp"
#include "states/blendstate.cpp"
#include "states/depthstencilstate.cpp"
#include "states/rasterizerstate.cpp"
#include "states/vertexprogramstate.cpp"
#include "texture.cpp"
#include "texture2d.cpp"
#include "textureresourcedescriptors.cpp"
#include "vertexbuffer.cpp"
#include "states/vertexdescriptor.cpp"
#include "states/vertexdescriptorparameters.cpp"
#include "deviceparameters.cpp"
#include "device.cpp"
