// CsisUnity: ARTIST's Csis range as one translation unit, ARTIST 0x82B0F150-0x82B10050. The unit's NAME is ours: no
// DWARF compile unit, PS3 symbol or ARTIST string names it (the Csis implementation sources are not in the DecFIGS dumps; the
// PS3 export has only the functions, e.g. Csis::System::Subscribe, and the variables Csis::gMutexHandle / gIsInited /
// gUniqueKeyId). Each member also compiles on its own; this file holds only their includes.
// Evidence that the range is one compile unit (D1): the functions of one class are not contiguous.
// System::Init / Lock / Unlock / Subscribe / Unsubscribe (0x82B0F1F8-0x82B0F428) are followed by Class and the
// handle templates, and System::IsInited (0x82B10040) comes last, after the GlobalVariable functions; separate
// objects would each lay out one file's functions together. The same unit explains why Class::Release 0x82B0FD60
// expands System::Lock / Unlock (WaitForSingleObject(gMutexHandle, -1) at 0x82B0FD84, ReleaseMutex at 0x82B0FD98)
// while the standalone copies 0x82B0F248 / 0x82B0F278 exist for the callers outside the range (0x82B6FC40 / 0x82B6FC48).
#include "CsisClassHandle.cpp"
#include "CsisClassData.cpp"
#include "CsisSystem.cpp"
#include "CsisClass.cpp"
#include "CsisFunctionHandle.cpp"
#include "CsisFunction.cpp"
#include "CsisGlobalVariableHandle.cpp"
#include "CsisGlobalVariable.cpp"
