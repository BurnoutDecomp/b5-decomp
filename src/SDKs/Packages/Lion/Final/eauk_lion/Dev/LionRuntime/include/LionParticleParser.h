#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h
//
// The four Lion member-token tables the particle runtime shares. DecFIGS DWARF
// LionParticleParser.cpp:132-141 names all four and puts them in this file's TU;
// cLionParticleParser::GetpDescriptorTokenTable / GetpBehaviourTokenTable /
// GetpMaterialTokenTable / GetpWaveFormTokenTable (LionParticleParser.h:30-39) are
// the accessors that hand them out.
//
// Each table is a null-terminated sLionMemberToken array giving one Lion struct's
// fields -- value type, flag bit, byte offset and authoring name. They drive both the
// text .lef parser (not reconstructed) and cLionTokenTable::EndianTwiddle, which is
// what cParticleDescriptor / cParticleBehaviour / cParticleMaterial::Delocate use to
// byte-swap a saved effect for a different-endian target.
//
// Bodies (the table data itself, transcribed from the X360 .data) live in
// LionParticleParser.cpp; the X360 addresses are in that file's banner.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/Allocator/include/CoreAllocator/ITaggedAllocator.h"

// cParticleDescriptor's 22 member tokens   (X360 cLionTokenTable @0x82F36A34)
extern cLionTokenTable gLionParticleParserDesTokenTable;

// cParticleBehaviour's 88 member tokens    (X360 cLionTokenTable @0x82F36A38)
extern cLionTokenTable gLionParticleParserBehTokenTable;

// cParticleMaterial's 46 member tokens     (X360 cLionTokenTable @0x82F36A3C)
extern cLionTokenTable gLionParticleParserMatTokenTable;

// cParticleWaveForm's 13 member tokens     (X360 cLionTokenTable @0x82F36A40)
extern cLionTokenTable gLionParticleParserWaveTokenTable;

// cLionParticleParser (DWARF LionParticleParser.h:29). ARTIST keeps the token tables above, AppInit (expanded in
// cParticleSystem::AppInit 0x82913914..0x8291391C) and GetpAllocator (the serialiser's allocator).
struct cLionParticleParser
{
    void AppInit(EA::Allocator::ITaggedAllocator* apAllocator);                     // h:45
    EA::Allocator::ITaggedAllocator* GetpAllocator() { return mpAllocator; }        // h:59
    static cLionParticleParser* GetMe() { return &mSingleton; }                     // h:60

private:
    static cLionParticleParser mSingleton;                                          // h:63
    EA::Allocator::ITaggedAllocator* mpAllocator;                                   // h:73
    f32 mAlphaReScale;                                                              // h:75
    f32 mRGBReScale;                                                                // h:76
};
