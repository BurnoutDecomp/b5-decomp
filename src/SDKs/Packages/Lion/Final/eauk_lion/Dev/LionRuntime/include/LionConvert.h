#pragma once

// cLionConvert (DWARF LionConvert.h:23). ARTIST keeps only the start-up data (LionConvert.cpp) and AppInit, expanded in
// cParticleSystem::AppInit (0x829138D8).
#include "SDKs/Packages/Lion/Final/Allocator/include/CoreAllocator/ITaggedAllocator.h"

struct cLionConvert
{
    void AppInit(EA::Allocator::ITaggedAllocator* apAllocator);   // h:37
    static cLionConvert* GetMe() { return &mSingleton; }          // h:44

private:
    static cLionConvert mSingleton;                               // h:46
    EA::Allocator::ITaggedAllocator* mpAllocator;                 // h:47
};
