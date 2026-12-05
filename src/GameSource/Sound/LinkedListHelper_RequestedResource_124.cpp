#include "GameSource/Sound/BrnResourceRegistrar.h"

// Explicit per-method instantiation of
//   CgsContainers::LinkedListHelper<BrnSound::Logic::ResourceRegistrar::RequestedResource, 124>::LinkedListHelper()
// ARTIST keeps this constructor out of line (0x827E17B0, 200 B; IDA truncates its name): it stores
// miNumNodes = 124, runs the RequestedResource constructor of each of the 124 pooled nodes (each
// node's mReferenceList stores its own count 16 and Clear()s), then the two lists' constructors and
// Clear() (InternalInit stride 0x13C), and ResourceRegistrar::ResourceRegistrar 0x827E2918 calls it.
// The body is DWARF CgsLinkedList.h:246, shared by every instantiation. Per-method so safe siblings
// not attributed to this instance stay un-instantiated (matches the EventQueue/VariableEventQueue
// instantiation TUs).
template CgsContainers::LinkedListHelper<BrnSound::Logic::ResourceRegistrar::RequestedResource, 124>::LinkedListHelper();
