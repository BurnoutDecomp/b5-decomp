// CgsGenericRwacCommands.cpp: compiles the command records and the command queue on their own.
//
// Everything is header-inline (DWARF CgsGenericRwacFactory.h:118..:745); ARTIST keeps the out-of-line copies in the sound
// unity (0x82681170..0x82681888, 0x82693F50, 0x82693FC8, 0x826AD578). GenericRwacFactory::HandlePluginEvent 0x826D8748 does
// not store its size argument on entry, which takes a GetCommand whose body the compiler has seen.
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacCommands.h"
