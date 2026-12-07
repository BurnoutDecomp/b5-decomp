// CgsAttribSysUnity: one of ARTIST's unity translation units (DWARF compile unit CgsAttribSysUnity.cpp),
// ARTIST 0x82802520-0x8280FF4C. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820D8BB8: ...gameshared\gameclasses\system\attribsys\CgsAttribSysModule.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 44/55 transitions forward);
// Members the tree splits out of ARTIST's SDK files (the DWARF home files are attribclass.cpp, attribdatabase.cpp and
// attribhash64.cpp; the range holds their functions): attribclassprivate.cpp (ClassPrivate::Release 0x8280C370, the
// constructor 0x8280EC80 and destructor 0x8280F4D8), attribsys.cpp + attribiexportpolicy.cpp + attribexportmanager.cpp
// (the compiler-generated deleting destructors of Database 0x828057A8, IExportPolicy 0x82805760 and the three export
// policies 0x82807F98 / 0x82808018 / 0x82808098) and attribhash64.cpp (StringToKey64 0x82802940, StringToKey 0x82805828).
// attribsysallochooks.cpp, AttribHashMapTablePolicy.cpp and CgsAttribSysPackageAllocator.cpp are not members: their
// functions (Alloc 0x821F0478, GetUserPackageName 0x821F0200, the allocator's Free 0x828020C8) sit outside the range.
#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x828072E0 uses the absolute ResourcePtr assertion path.
#include "CgsAttribSysModule.cpp"
#include "CgsAttribSysModuleIO.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.cpp"  // holds the functions of attribclass.cpp (x360 tree split), member 2
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.cpp"  // the rest of attribclass.cpp (ClassPrivate)
#include "CgsAttribSysMemoryManager.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribcollection.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribhash64.cpp"  // StringToKey64 0x82802940 follows Collection::AddRef, StringToKey 0x82805828 sits in the database run
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.cpp"  // holds functions of attribdatabase.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.cpp"  // holds functions of attribdatabase.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/export/attribiexportpolicy.cpp"  // holds functions of attribdatabase.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/export/attribexportmanager.cpp"  // holds functions of attribdatabase.cpp (x360 tree split)
#include "CgsAttribSysDebugComponent.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attriblivelink.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribgarbagecollector.cpp"  // holds functions of attribloadandgo.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribsupport.cpp"
#include "CgsAttribSysVaultSlot.cpp"
#include "CgsAttribSysVaultLoad.cpp"  // holds functions of CgsAttribSysVaultSlot.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.cpp"
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribhashmap.cpp"  // holds functions of attribute.cpp (x360 tree split)
#include "../../../../SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.cpp"  // Destroy 0x828093A0, ~Array 0x82807948, GetData 0x82804558, GetTypeDesc 0x828078B8
#include "CgsAttribSysCollectionKey.cpp"
#include "CgsAttribSysVaultArray.cpp"
#include "CgsAttribSysVaultAllocator.cpp"
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
