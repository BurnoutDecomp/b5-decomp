#include "GameSource/Director/BrnDirectorModule.h"

namespace BrnDirector
{
// ARTIST827E5048: true base/member construction installs the module/debug
// vptrs and builds the resource manager, world-map heads, six post offices,
// MainDirector and the complete ReplayDirector through their genuine types.
// FAKEMATCH: DWARF lists this constructor as implicit (BrnDirectorModule.h:133). The implicit form was measured (state
// r67) and drops this object's exact 0x827E5048 DirectorModule::DirectorModule and the member constructors it emits
// (0x827DEB98 DirectorResourceManager, 0x827DC838 shotgroup, 0x827DC8C8 cameradefaults), which no other object holds.
// The empty definition stays as the verified baseline until the implicit form also keeps them.
DirectorModule::DirectorModule()
{
}
}
