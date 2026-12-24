#ifndef CGS_SOUND_PLAYBACK_CGSCOMMON_H
#define CGS_SOUND_PLAYBACK_CGSCOMMON_H

#include "types.hpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStreamBase (Name streaming)

// CgsSound::Playback::Name - the sound-playback name-interning facility.
//
// FLAG: MINIMAL FLAGGED HOME, grown as dependents need it. Modelled so far:
// Name::MakeHash + Name::HashTable::Store (the two boot-trace functions) plus the
// data they touch (Name::mHash for shape, the nested HashNode struct, the
// HashTable static pool), AND the Name(const char*) ctor (added for the AEMS
// param-index static-init TUs -- it is inlined-only on X360, see below). The full
// CgsCommon.h (DWARF CgsCommon.h:25-729) is large: typedef Ident,
// KU32_DEFAULT_ALIGNMENT, the reserved-Ident constants (K_MIN_RESERVED_IDENT /
// K_INIT_SND9_SUBMIX_IDENT = 0xFFFFFFF0), K_NULL_NAME, the remaining Name ctors
// (Name() / Name(uintptr_t)) / operators / GetValue /
// GetCString / IsGenuine / Dump / TraverseHashTable / PointerToName / EndianSwap,
// HashNode::HashNode / Clear / Dump / Traverse, and HashTable::Retrieve / Dump /
// Traverse, plus the whole Playback subsystem (Entity, ContentClass, Slot,
// Factory, ...). All DEFERRED to their own TUs -- add only when a TU needs it.

namespace CgsSound
{
namespace Playback
{

// CgsCommon.h:102. Interned sound-playback name: a 32-bit hash with an interning
// side-table so equal names share one hash and collisions are caught.
// ARTIST decorates it as a class (V): ...Message@VName@Playback@CgsSound@@... 0x826DE950.
class Name
{
public:
    // CgsCommon.h. Default-construct an (uninterned) Name. The DWARF lists Name()
    // (see the deferred-surface note above); modelled here as a trivial zero-init so
    // Name-bearing aggregates (Entity, and thus VoiceSchema/FeatureSchema) are
    // default-constructible. The X360 VoiceSchema ctor leaves mName untouched and
    // only seeds mTypeName, which requires the embedding Entity base to be default-
    // constructible. FLAG: ADDITIVE home-grow for the VoiceSchema TU; shape-only,
    // not a recon'd standalone ctor TU (K_NULL_NAME semantics are 0).
    Name() {}

    // CgsCommon.h:126. Construct from a C string: hash + intern it. Constructing a
    // Name from a string interns it (MakeHash -> Store), which is exactly what the
    // AEMS param-index static initializers do. INLINED-ONLY on X360 (no out-of-line
    // address -> no own TU), so it is defined inline here; the body matches the
    // inlined static-init pseudocode (mHash = MakeHash(...)). FLAG: home-grow added
    // for the AEMS param-index TUs (BrnAutoGenAemsParameterIndexes.*).
    explicit Name(const char* lkpacName) { mHash = MakeHash(lkpacName); }

    // CgsCommon.h:140; a named copy preserves the X360 by-value pointer ABI.
    Name(const Name& lkrOther) : mHash(lkrOther.mHash) {}

    // CgsCommon.h:148. The DWARF declares the copy assignment (the compiler-made one would be trivial), so a
    // struct holding a Name copies member by member: ARTIST's OutputGuiEvent<GuiEventPlayVideo / StopVideo>
    // (0x82476C68 / 0x82476CF8) copy the VideoDefinition vector, id, name, ... one at a time.
    Name& operator=(const Name& lkrOther) { mHash = lkrOther.mHash; return *this; }

    // CgsCommon.h. Construct a Name directly from a raw interned value (a 32-bit
    // Ident). FLAG: ADDITIVE home-grow for the sound-playback Module CreateVoice TU,
    // which builds a Name from a raw submix-name word (the X360 passes the raw u32 as
    // the `VName@12@` argument to Registry::GetEntity<VoiceSpec>). Shape-only: stores
    // the value verbatim (no interning -- the value is already an interned Ident).
    explicit Name(uintptr_t luValue) : mHash(static_cast<u32>(luValue)) {}
    static Name PointerToName(const void* lpPointer) { return Name(reinterpret_cast<uintptr_t>(lpPointer)); }   // DWARF :217

    // CgsCommon.h:179. Value-equality on the interned hash. The argument's hash is the
    // first compare operand: ARTIST's asserts spell the receiver first and compare the
    // argument first ("lSend.GetName() == lSendName" Logic::Voice::SetGain 0x82694324,
    // "lParam.GetName() == lParamName" Playback::Voice::SetParameter 0x826ACD38,
    // "GenericRwacFactory::SK_NAME == lFactoryName" Module::CreateVoice 0x826D7C2C,
    // "SplicerContent::SK_CONTENT_TYPE == lContentType..." SplicerFactory::DoCreateContent 0x826E9CB8).
    bool operator==(const Name& lkrOther) const { return lkrOther.mHash == mHash; }

    // CgsCommon.h. Value-inequality on the interned hash. FLAG: ADDITIVE home-grow
    // for the Playback::Voice name-lookup loops (FindNamedSlot/Send/... and the
    // GetIndexOf* family compare the searched name against each descriptor's Name via
    // the X360 `cmpw` on the hash words, i.e. the negated operator==).
    bool operator!=(const Name& lkrOther) const { return mHash != lkrOther.mHash; }

    // CgsCommon.h. The raw interned hash value. FLAG: ADDITIVE home-grow for the
    // CgsSound::Playback::Registry TU (Registry::AddEntity reads an Entity's
    // mName/mTypeName hash words directly -- `*a2` / `a2[1]` in the X360 asm).
    // The DWARF lists Name::GetValue (CgsCommon.h notes); modelled here as the
    // trivial mHash getter so dependents can read the hash by name instead of by
    // raw offset. Shape-only -- not a recon'd standalone TU.
    uintptr_t GetValue() const { return mHash; }

    // CgsCommon.h:161. The interned string for this name ("" if never interned).
    const char* GetCString() const { return HashTable::Retrieve(mHash); }

    // CgsCommon.h:247. Compute the interning hash of a C string and Store it.
    // STATIC despite the DWARF/mangling (its r3 is the char*, not a `this`).
    // FLAG (additive grow -- moved to PUBLIC): the sound-playback Module's
    // ImportStringTable (0x826AD6B0) calls Name::MakeHash directly to intern each
    // string it copies in, so the boot-trace MakeHash is a public static intern
    // entry point (the X360 `bl CgsSound__Playback__Name__MakeHash` is a public
    // call from another TU). Bodied in CgsCommon.cpp.
    static uintptr_t MakeHash(const char* lkpacName);

private:
    // CgsCommon.h:249. The interned hash value. NOT touched by MakeHash/Store
    // (those are static and operate on the HashTable pool); future Name ctor TUs
    // assign it from MakeHash's return. Modelled for shape completeness. FLAG.
    // Name is a serialized 32-bit Ident on every shipped build.  Keeping the
    // storage fixed-width is also load-bearing on the x64 target: Entity remains
    // the two-dword prefix used by every Registry record, while only genuine
    // pointer members widen in platform-4 data.
    u32 mHash;

    // CgsCommon.h:269. One interning-table node (16 bytes on X360: 4x4-byte
    // words -- verified by the `slwi r8,r8,4` 16-byte node stride and the four
    // word stores at +0/+4/+8/+0xC in Store @ 0x82689880).
    struct HashNode
    {
        uintptr_t       mHash;      // CgsCommon.h:284  (+0)  the node's hash
        const char*     mkpacName;  // CgsCommon.h:285  (+4)  interned string ptr
        HashNode*       mpLess;     // CgsCommon.h:286  (+8)  subtree: lower hash
        HashNode*       mpMore;     // CgsCommon.h:287  (+0xC) subtree: higher hash

        // CgsCommon.h:274, statements :86..:89 of the PS3 line table (inlined into Store).
        void Clear()
        {
            mHash     = 0;
            mkpacName = 0;
            mpLess    = 0;
            mpMore    = 0;
        }
    };

    // CgsCommon.h:292. The global name-interning side-table: 32 BST buckets over
    // a fixed pool of 2048 nodes. All state is static (per-process), defined in
    // the .cpp.
    struct HashTable
    {
    public:
        // CgsCommon.h:297. Intern (hash, name) into the table. STATIC despite the
        // X360 mangling/DWARF (it touches only the static pool, never a `this`).
        // Logically returns void -- the X360 leaves the hash in r3 but MakeHash
        // discards it and re-loads its own. FLAG (see .cpp).
        static void Store(uintptr_t luHash, const char* lkpacName);

        // CgsCommon.h:301. Look an interned hash up: its string, or "" when it was never
        // stored. STATIC for the same reason as Store.
        static const char* Retrieve(uintptr_t luHash);

    private:
        // CgsCommon.h:312-314. The static pool, defined in CgsCommon.cpp.
        //   sapHashNode   == dword_82FFB958  (bucket heads)
        //   saNodes       == unk_82FFDF20    (node pool)
        //   su32CurrentNode == dword_82FFB9D8 (next-free index)
        static HashNode* sapHashNode[32];
        static HashNode  saNodes[2048];
        static u32       su32CurrentNode;

        // Dump / Traverse (CgsCommon.h:304-309) DEFERRED. FLAG.
    };
};

// CgsCommon.h:389. Stream a Name as its hash (hex) followed by its interned string.
CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lrStream, const Name& lkrName);

// CgsCommon.h:729 (DWARF `extern const Name K_NULL_NAME`). ARTIST's dynamic initializer 0x82C64F20 stores
// Name::MakeHash("") (the empty literal 0x820046A7) in 0x830082A8; the GUI loads it where it means "no stream"
// (PostTitleScreenLoad::Update 0x8247E488, MovieManager::VideoDefinition::Prepare 0x824729C8).
extern const Name K_NULL_NAME;

}
}

#endif // CGS_SOUND_PLAYBACK_CGSCOMMON_H
