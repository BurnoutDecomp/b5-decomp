#pragma once

// cLionTextParser (DWARF LionTextParser.h:25). ARTIST keeps only the start-up data (LionTextParser.cpp) and AppInit, expanded
// in cLionFX::Init (0x82914B58).
#include "SDKs/Packages/Lion/Final/Allocator/include/CoreAllocator/ITaggedAllocator.h"

struct cLionTextParser
{
    void AppInit(EA::Allocator::ITaggedAllocator* apAllocator);   // h:47
    static cLionTextParser* GetMe() { return &mSingleton; }       // h:57

private:
    static cLionTextParser mSingleton;                            // h:63
    EA::Allocator::ITaggedAllocator* mpAllocator;                 // h:74
};
