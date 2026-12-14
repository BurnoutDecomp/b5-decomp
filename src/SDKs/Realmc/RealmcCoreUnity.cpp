// RealmcCoreUnity: the Realmc core library as one translation unit, ARTIST 0x82C447C0-0x82C47768. The unit's NAME is
// ours: no DWARF compile unit, PS3 symbol or ARTIST string names it (Realmc is not in the DecFIGS dumps). Each member
// also compiles on its own; this file holds only their includes.
// Evidence that the range is one compile unit (D1), as for CsisUnity.cpp:
// - The block is contiguous (the only non-Realmc functions inside are unnamed Realmc helpers) and the members'
//   functions interleave: ObjectManager::Finalize 0x82C447C0, Locale 0x82C448D8, Core's GetMemAllocator 0x82C44B50,
//   MessageQueue::Initialize 0x82C44C50, Trc's MessageTrc::Apply 0x82C44CF8, Core's RefCount::Unreferenced 0x82C44D18,
//   MemcardState's autosave accessors 0x82C44D88, MessageQueue::ShutDown 0x82C45000, Core's RefCount::Release
//   0x82C45108, MemcardState::GetCurrentTask 0x82C45218, ...
// - ARTIST inlines one member's functions into another's: ObjectManager::Initialize 0x82C45C38 expands AllocateMem
//   (RealmcCore.cpp, standalone copy 0x82C44B70) and the Message constructor (standalone copy 0x82C456D8) where the
//   per-file objects call them; MessageTrc's constructor / destructor (0x82C467D0 / 0x82C46428) and the MemcardState
//   constructor and task starters (0x82C47328 / 0x82C47420 / 0x82C47490) read the same way.
// - The Realmc interface classes (the memcard interface, its tasks and messages, 0x82B51940-0x82B57CE8) are NOT part of
//   this unit: their block is 1 MB lower, ARTIST's task constructors call XenonRunnableTask's constructor out of line
//   (0x82B55F98), and compiling them into this unit scores 23 of their functions lower (net r74). Cross-unit effect
//   that confirms the split: ResponseList::DoClear 0x82C46AF8 expands ResponsePtr::~ResponsePtr (0x82C45990, defined in
//   this unit) while GameCallbackProcessor::ProcessMessage 0x82B54388 calls it out of line.
// Members: the Realmc core sources of this tree, whose file split is the reconstruction's. Order: the order in which
// ARTIST's block first reaches each member (first member ObjectManager.cpp, the block's first function).
#include "RealmcObjectManager.cpp"
#include "RealmcCrc32.cpp"
#include "RealmcLocale.cpp"
#include "RealmcCore.cpp"
#include "RealmcMessageQueue.cpp"
#include "RealmcTrc.cpp"
#include "RealmcMemcardState.cpp"
#include "RealmcAllocator64.cpp"
#include "RealmcContainers.cpp"
