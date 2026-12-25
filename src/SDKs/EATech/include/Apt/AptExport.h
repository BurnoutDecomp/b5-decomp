// AptExport.h: the export mark of the Apt library's inline functions.
//
// ARTIST exports 490 functions by ordinal (the entry points of its image, 0x001-0x1EA). Every one is
// an Apt or EAString function, and the ordinals follow the order of the decorated names: 0x001
// ??0AptFloat 0x82AE5E88, 0x1B0 ?cat@AptString 0x82AECD10, 0x1EA ?throwValue@AptActionInterpreter
// 0x82AD52B8. That is what the linker does with __declspec(dllexport) functions that name no ordinal.
// The mark sits on single functions, not on the classes: no vftable, operator= or operator new is
// exported. It also explains the bodies no code of the image calls (AptValue::isXml 0x82AD4A38) and the
// full vector deleting destructor of each class whose destructor is exported (ordinals 0x009-0x015).
//
// The copies the image keeps are the Apt library's, so only its unit (BB_runtime.Apt.cpp) defines the
// mark. The macro's original name is not recovered: no build carries it.
#ifndef SDKS_EATECH_APT_APTEXPORT_H
#define SDKS_EATECH_APT_APTEXPORT_H

#ifndef APT_EXPORT
#define APT_EXPORT
#endif

#endif // SDKS_EATECH_APT_APTEXPORT_H
