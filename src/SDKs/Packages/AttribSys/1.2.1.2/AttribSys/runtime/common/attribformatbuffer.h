#pragma once

// AttribSys's shared assert-message scratch buffer. DWARF homes it at GameSource/AttribSys/attribuserinclude.cpp:23 as
// `extern char[1024] gacFormatBuffer;` (external linkage, one object for the whole package; ARTIST 0x8300FEC8, the
// buffer every formatted assert of attribsupport.cpp, attribloadandgo.cpp and attribcollection.cpp formats into
// before its check). The definition sits in attribsupport.cpp.
extern char gacFormatBuffer[1024];
