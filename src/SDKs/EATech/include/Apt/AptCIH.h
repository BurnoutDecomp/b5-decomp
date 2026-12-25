#pragma once

// ===========================================================================
// EATech Apt -- AptCIH (Character Instance Handle): the Apt scene-graph node.
//
// The runtime tree of a playing movie is built from AptCIHs. Each one is an
// AptValue (so ActionScript can reference movie clips), holds an instance name +
// packed state/flags, the display-list sibling/parent links, and points at its
// AptCharacterInst (which owns the renderable AptRenderItem). The spine is:
//   AptCIH (scene node) -> AptCharacterInst -> AptRenderItem (renderable).
//
// ARTIST 32-bit layout: AptValueGC (8 bytes), instance name at +0x08,
// mFlagsA at +0x0C, mFlagsB at +0x10, followed by the links and instance.
// mFlagsA: AS changed 0x80000000, state 0x60000000, has class 0x10000000,
// in constructor 0x08000000, in removal list 0x04000000, dirty 0x02000000,
// generalized self 0x01000000, subtree 0x00800000, signed zombie count
// 0x007FFF80. mFlagsB: signed created-on-frame 0xFFFC0000.
//
// SCOPE: the node core -- ctor/dtor, the GC virtuals, and the state/flag/link/
// name accessors. The ~60 behavioural methods (tick / Process* / render /
// InsertChild/RemoveChild / the display-list ops / objectMember / _gotoAndX /
// the IsXInst type queries) are follow-ons.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>   // offsetof (_AssertLayout)
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"     // AptValueGC base
#include "SDKs/EATech/include/Apt/AptString/EAString.h"     // mInstanceName
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"

enum AptProceduralProperty
{
    AptProceduralProperty_X,
    AptProceduralProperty_Y,
    AptProceduralProperty_XScale,
    AptProceduralProperty_YScale,
    AptProceduralProperty_Width,
    AptProceduralProperty_Height,
    AptProceduralProperty_Rotation,
    AptProceduralProperty_Alpha,
    AptProceduralProperty_TR,
    AptProceduralProperty_TG,
    AptProceduralProperty_TB,
    AptProceduralProperty_Visible
};

struct AptCharacter;
struct AptCharacterInst;
struct AptCharacterAnimationInst;
struct AptRenderItem;
struct AptMatrix;
struct AptCXForm;
struct AptRect;
class AptRenderingContext;
struct AptNativeHash;

// ARTIST embeds the timeline after the 16-byte AptCharacter header.
static const unsigned int KU_AptEmbeddedMovieOff = 0x10u;

struct AptCIH : public AptValueGC
{
    EAStringC         mInstanceName;          // +0x08
    union
    {
        uint32_t mFlagsA;                     // +0x0C
        struct
        {
            uint32_t mbASChanged : 1;
            uint32_t mbCIHState : 2;
            uint32_t mbHasClass : 1;
            uint32_t mbInCtor : 1;
            uint32_t mbInRemList : 1;
            uint32_t mbDirty : 1;
            uint32_t mbGPDirty : 1;
            uint32_t mbChildGPDirty : 1;
            int32_t mnZombieCount : 16;
            uint32_t mnRemainingFlags : 7;
        } mInstanceFlags;
    };
    // +0x10: the reference's `int32_t mnCreatedOnFrame:14` (AptCIH.h:598, set to -1 by the constructor, AptCIH.cpp:2194)
    // in the high bits, 18 bits of other state below it. The bit-field makes the inlined SetCreatedOnFrame take the
    // placing record's 16-bit frame field as a field-to-field copy (ARTIST placeObject 0x82B0B128..0x82B0B134:
    // `lwz r11,0x18(r11); rlwimi r10,r11,2,0,13`).
    union
    {
        uint32_t mFlagsB;
        struct
        {
            int32_t  mnCreatedOnFrame : 14;
            uint32_t mnFlagsBRemaining : 18;
        } mFrameFlags;
    };
    AptCIH*           mpDisplayListPrevious;  // +0x14
    AptCIH*           mpDisplayListNext;      // +0x18
    AptCIH*           mpDisplayListParent;    // +0x1C
    AptCharacterInst* mpCharacterInst;        // +0x20
    void*             mpAssetString;          // +0x24

    // ARTIST layout checks.
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT(offsetof(AptCIH, mFlagsA) == 0x0C, "ARTIST CIH flags A");
        CGS_STATIC_ASSERT(offsetof(AptCIH, mFlagsB) == 0x10, "ARTIST CIH flags B");
    }

    AptCIH(AptCharacter* pCharacter, AptCIH* pParent);   // @0x824C7C
    virtual ~AptCIH();                                    // @0x804E68

    // ---- AptValue object-model virtual overrides --------------------------
    virtual void RegisterReferences();   // @0x7E9C78 (GC mark: parent + char props)
    virtual void DestroyGCPointers();    // @0x80553C (release parent + char inst)
    virtual void PreDestroy();           // @0x7ECBAC
    // objectMemberLookup @0x82B0DF70 / objectMemberSet @0x82B09E58 -- the built-in
    // MovieClip/TextField member recognizers (FULL reconstruction, 2026-07-09; bodies
    // in AptCIHMembers.cpp). The interpreter consults them on every member access
    // against a clip (get/setVariable, BEFORE findChild / the property-hash store):
    // the gperf indexes (Text/SpriteMembersIndex) resolve the name, the console jump
    // tables' id -> case mapping routes it -- procedural transforms through Get/Set-
    // ProceduralProperty, the TextField surface through the tick-writable render item,
    // the MovieClip methods as lazy AptNativeFunction singletons, the AS event-handler
    // members into the property hash + event mask (+ the director's input set).
    virtual AptValue* objectMemberLookup(AptValue* const pThis,
                                         const AptNativeString* const pName) const ;
    virtual bool objectMemberSet(AptValue* const pThis,
                                 const AptNativeString* const pName,
                                 AptValue* const pValue) ;

    // ---- name -------------------------------------------------------------
    APT_EXPORT const EAStringC& GetInstanceName() const { return mInstanceName; }   // @0x7DF0A8
    APT_EXPORT void SetInstanceName(const EAStringC& strName) { mInstanceName = strName; }  // @0x7F56B4

    // CIHNone resolves to level zero. Other handles follow their display-list
    // parents to the nearest animation or level instance.
    AptCIH* GetRootAnimation();

    // ---- character instance / delegated visual reads ----------------------
    APT_EXPORT AptCharacterInst* GetCharacterInst() const { return mpCharacterInst; }  // @0x7DF174
    // Reference AptCIH::GetSpriteInstBase: the character instance as the sprite base the node is (callers test
    // IsSpriteInstBase() first).
    APT_EXPORT AptCharacterSpriteInstBase* GetSpriteInstBase() const { return static_cast<AptCharacterSpriteInstBase*>(mpCharacterInst); }
    APT_EXPORT int32_t GetDepth() const { return mpCharacterInst->GetDepth(); }

    // ---- delegated mask / property reads (through the char inst) -----------
    APT_EXPORT AptNativeHash* GetNativeHash() const;   // @0x82AD5B28 (char inst's property hash)
    // The console CIH vtable's slot-2 override IS GetNativeHash (@0x82AD5B28): a
    // CIH's "native hash" is its char inst's property hash. The missing override
    // made HasEventMember/findChild/objectMember* see a null hash on every placed
    // clip (no proto chain, no onLoad detection). x64 FIX 2026-07-05.
    virtual AptNativeHash* GetNativeHashVirtual() { return GetNativeHash(); }
    APT_EXPORT bool IsMask() const;                    // @0x82AD5BA0 (render item's mask flag)
    APT_EXPORT bool HasMask() const;                   // @0x82AD5BB8 (render item's has-mask flag)

    // ---- native-hash (per-instance AS property table) ops -----------------
    // ContainsNativeHashVirtual @0x82AD74B8 -- AptValue vtbl[3] override: does this
    // node's character instance carry a per-instance property hash?
    virtual bool ContainsNativeHashVirtual() const ;
    // HasEventMember @0x82AD74E0 -- walk this value's __proto__ chain, returning the
    // first link whose native-hash event-handler mask intersects nEventMask (the
    // matched bits, non-zero == "has an event member"), else 0.
    int HasEventMember(int nEventMask);
    // HasMouseEvent @0x82AE2268 -- true if this node responds to any mouse event:
    // either its sprite-base clip-event flags carry a mouse bit, or an AS mouse
    // handler is registered in its __proto__ chain. Body in AptCIHBehaviour.cpp.
    APT_EXPORT int HasMouseEvent();
    // ForceCleanNativeHash @0x82AF2338 -- force-destroy the char inst's per-instance
    // property hash and null its slot (called by AptLinker::Update).
    void ForceCleanNativeHash();

    // FindAndSetEvents @0x82B02740 -- scan the built-in AS event-handler table: for each
    // (eventMask, nameIndex) descriptor whose bit is not yet set in this node's native-hash
    // event mask, look up the matching named child (AptValue::findChild against the runtime
    // AS-name table); when found, OR the event bit into the hash mask. Returns 1 if any of
    // the "needs-an-update-tick" events (mask 0x200C0) was newly set, else 0. (AptCIH::
    // AssociateInstToClass uses the return to decide whether to register a tick.)
    int FindAndSetEvents();
    // AssociateInstToClass @0x82B073B8 -- bind a freshly placed sprite(5)/animation(9)
    // instance to its registered ActionScript class (build the AptPrototype, wire
    // __proto__, resolve the class off the registered class-name registry, run the AS
    // constructor, then FindAndSetEvents). Gated behind the class-binding bring-up flag.
    // Returns 1 when a class was bound, else 0. Body in AptDisplayList.cpp.
    void AssociateInstToClass();

    // GetAnimationInst @0x82B7B358 -- mpCharacterInst narrowed to the animation
    // subtype (caller has already confirmed IsAnimationInst, type tag 9).
    APT_EXPORT AptCharacterAnimationInst* GetAnimationInst() const;

    // SetCharacterInst @0x82B00548 -- swap this node's character instance. A null
    // pCharacterInst is replaced by a freshly built "none" instance. When the new
    // instance differs from the current one it is installed; the old one (if any) has
    // its render data optionally moved into the new (bMoveRenderData), its per-frame
    // animation timer functions removed (when it was an animation, type tag 9), is
    // GC-torn-down + deleted, and the render tree is notified the item moved.
    // (AptDisplayList::instantiateCharacter / AptLinker::Update.)
    void SetCharacterInst(AptCharacterInst* pCharacterInst, bool bMoveRenderData);   // @0x82B00548

    // GetCosAngle @0x82AD7448 -- cosine of the rotation baked into an affine
    // transform's first column (1.0 when there is no rotation). Static: the X360
    // passes the AptMatrix in r3, not a CIH `this`.
    static float GetCosAngle(const AptMatrix* pMatrix);

    // ---- character-type predicates (through the char inst's type tag) -----
    // Each tests mpCharacterInst's type tag (AptCharacterInst::GetTypeTag); IsNone
    // tests this value's own AptValue vtable index (AptCIHNone == 37). Bodies in
    // AptCIH.cpp (need the full AptCharacterInst type).
    APT_EXPORT bool IsShapeInst() const;          // @0x82AD5A30  type 1
    APT_EXPORT bool IsDynamicTextInst() const;    // @0x82AD5A50  type 2
    APT_EXPORT bool IsStaticTextInst() const { return mpCharacterInst->GetTypeTag() == 10; }  // @0x82AD5A70  type 10
    APT_EXPORT bool IsButtonInst() const;         // @0x82AD5A10  type 4
    APT_EXPORT bool IsSpriteInst() const;         // @0x82AD59B0  type 5 or 16
    APT_EXPORT bool IsSpriteInstBase() const
    {
        return mpCharacterInst->IsSpriteInstBase();
    }
    // Reference AptCIH::GetDisplayListState: the sprite base's child list, none for any other node. AptDisplayListState::remove
    // reads it from the parent: ARTIST 0x82AEB170..0x82AEB1A8 (type 5 or 9 test, then charInst+0x1c, else 0).
    AptDisplayListState* GetDisplayListState() const
    {
        if (IsSpriteInstBase())
            return GetSpriteInstBase()->mDisplayList.AsState();
        return 0;
    }
    APT_EXPORT bool IsMorphInst() const;          // @0x82AD5A90  type 8
    APT_EXPORT bool IsAnimationInst() const;      // @0x82AD5AB0  type 9
    APT_EXPORT bool IsLevelInst() const;          // @0x82AD5AD0  type 15
    APT_EXPORT bool IsCustomControlInst() const;  // @0x82AD5B08  type 16
    APT_EXPORT bool IsNone() const;               // @0x82AD5AF0  AptValue vtable index 37 (AptCIHNone)

    // ---- display-list links -----------------------------------------------
    APT_EXPORT AptCIH* GetDisplayListPrevious() const { return mpDisplayListPrevious; }  // @0x7DF184
    APT_EXPORT AptCIH* GetDisplayListNext() const     { return mpDisplayListNext; }      // @0x7DF17C
    APT_EXPORT AptCIH* GetDisplayListParent() const   { return mpDisplayListParent; }    // @0x7DF1B4
    APT_EXPORT void SetDisplayListPrevious(AptCIH* p) { mpDisplayListPrevious = p; }     // @0x7DF1C4
    APT_EXPORT void SetDisplayListNext(AptCIH* p)     { mpDisplayListNext = p; }         // @0x7DF1BC
    APT_EXPORT void SetDisplayListParent(AptCIH* p)   { mpDisplayListParent = p; }       // @0x7DF1CC

    // GetFirstChild @0x82ADC938 -- the first placed child of a movie-clip/animation
    // node (only sprite-base instances own a child display list); null otherwise.
    AptCIH* GetFirstChild() const;

    // ReplaceZombieChild @0x82AFE098 -- swap a "zombie" child out of this container's
    // child display list for a fresh replacement (sprite-base containers only): the
    // replacement inherits the zombie's instance name + render-item visual state, the
    // zombie is queued for delayed release, and the replacement takes its slot.
    // No result (ARTIST 0x82AFE098; the reference declares it void, AptCIH.cpp:2707).
    void ReplaceZombieChild(AptCIH* pNew, AptCIH* pOld);

    // InsertChild @0x82B09CA0 -- place pCharacter into this node's child display list
    // (mpCharacterInst->mDisplayList) at nDepth under pName; seeds the placement clip-
    // actions from pSource's char-inst when given, then forwards to placeObject.
    AptCIH* InsertChild(AptCIH* pSource, AptCharacter* pCharacter, int nDepth,
                        EAStringC* pName, AptValue* pInitObject);   // @0x82B09CA0

    // ClearCIH @0x82AC... (X360-attested behavioural follow-on; body in its own
    // TU) -- tear down this node's character instance / placed state. Declared so
    // the display-list teardown (AptDisplayList::clear) can call it by name.
    void ClearCIH(bool bClearGCRoots);

    // Remove @0x82AFC0B0 -- detach this node from the live scene: cancel any
    // in-flight load + drop its queued ActionScript actions, ClearCIH its state,
    // and -- if anything outside the display list still references it (refcount > 1,
    // an AS-visible "zombie") -- unhook it from the render tree and (unless mid-
    // transition) mark its value undefined, then drop the display list's reference.
    void Remove(bool bClearGCRoots);

    // ---- movie-clip play-head (the per-frame timeline driver) -------------
    // tick @0x82B0BED8 -- advance a sprite(5)/animation(9) movie-clip node one frame
    // when its dirty bit (mFlagsA 0x02000000) is set: optionally step the play-head
    // (auto-play, unless stopped or the recorder gate is shut), run the new frame's
    // place/remove commands (doFrameControls) and queue its frame actions
    // (queueFrameActions), fire the enterFrame / construct clip events, recurse the
    // child display list (AptDisplayList::tick), then recompute the dirty bit from
    // whether anything still wants to tick. Returns the resulting dirty bit (0/1).
    int tick();   // @0x82B0BED8

    // jumpToFrame @0x82B0BD50 -- seek a movie-clip node's play-head to nFrame. A
    // single-step forward replays just that frame's commands (doFrameControls); any
    // other jump rebuilds the intervening display-list state by re-running every
    // skipped frame into a scratch AptPseudoDisplayList and merging the result
    // (mergeState). Finishes by queueing the landed frame's actions. No-op on a
    // string-value placeholder, a negative frame, or a frame past the clip's end.
    void jumpToFrame(int nFrame);   // @0x82B0BD50

    // _gotoAndX @0x82B0D2F0 -- the AS gotoAndPlay/gotoAndStop core (the original
    // source declares it exactly so). Static: pThis carries the receiver. Body in
    // AptCIHNativeFunctionHelper.cpp (the caller family's TU; single home).
    static AptValue* _gotoAndX(AptValue* pThis, int nParams, int bPlay);   // @0x82B0D2F0

    // ---- packed state / flags (mFlagsA bit-fields) -----------------------
    APT_EXPORT uint32_t GetCIHState() const;       APT_EXPORT void SetCIHState(uint32_t eState);    // @0x7DF12C/0x7DF110
    APT_EXPORT int32_t GetZombieCount() const;
    APT_EXPORT void IncZombieCount() { ++mInstanceFlags.mnZombieCount; }
    void DecZombieCount();
    APT_EXPORT bool     IsInCtor() const;          APT_EXPORT void SetInCtor(uint32_t b);           // @0x7DF0E8/0x7DF0F4
    APT_EXPORT int      GetCreatedOnFrame() const; APT_EXPORT void SetCreatedOnFrame(int nFrame);   // @0x7DF1D4/0x7DF1E4

    // ActionScript-changed flag, ARTIST @0x82AD50E8/0x82AD50C8.
    APT_EXPORT bool GetASChanged() const  { return mInstanceFlags.mbASChanged; }
    // The reference's `SetASChanged(int bASChanged) { mbASChange = (bASChanged) ? 1 : 0; }` (AptCIH.h:270, APT_INLINE); ARTIST's
    // standalone copy 0x82AD50C8 builds the bit with cntlzw from the unmasked int argument.
    APT_EXPORT void SetASChanged(int b)   { mInstanceFlags.mbASChanged = (b) ? 1 : 0; }
    // Dirty-state flag, ARTIST @0x82AD5C10 / @0x82AD76B8.
    APT_EXPORT bool GetDirtyState() const { return mInstanceFlags.mbDirty; }
    // SetDirtyState @0x82AD76B8 -- set/clear the dirty bit; container/leaf types
    // (shape/dyn-text/static-text) and the empty placeholder never carry it. When
    // dirtying with bPropagate, mark up the parent chain to the first dirty ancestor.
    void SetDirtyState(bool bDirty, bool bPropagate);
    // In-remove-list flag, ARTIST @0x82AD5188/0x82AD5170.
    // The reference's bit-field stores (AptCIH.h: mbInRemList / mbHasClass; SetInRemList and SetHasClass assign them).
    APT_EXPORT bool GetInRemList() const  { return mInstanceFlags.mbInRemList; }
    APT_EXPORT void SetInRemList(bool b)  { mInstanceFlags.mbInRemList = b; }

    // ---- AptValue object-model overrides ---------------------------------
    // @0x82AD7438/0x82AD7418 -- whether this CIH has an attached AS class.
    virtual bool GetHasClass() const  { return mInstanceFlags.mbHasClass; }
    virtual void SetHasClass(int b)   { mInstanceFlags.mbHasClass = (b) ? 1 : 0; }

    // ---- behavioural batch 2: delegated transform / flag / native-hash ops -
    // All forward through the char inst's (writable) render item or its property
    // hash; bodies in AptCIHBehaviour.cpp, verified against the X360 asm.
    APT_EXPORT const AptMatrix* GetPositionMatrixConst() const;   // @0x82ADC2F0
    // Reference AptCIH::MultParentMatrix (AptCIH.cpp:7469): accumulate every ancestor's position matrix into cur,
    // starting at pCur. ARTIST holds no standalone copy: it is expanded in each caller.
    void MultParentMatrix(const AptCIH* pCur, AptMatrix& cur) const;
    APT_EXPORT const AptCXForm* GetColorMatrixConst() const;      // @0x82ADC318
    APT_EXPORT AptMatrix*       GetPositionMatrixWritable();       // @0x82AE6730 (lazy-alloc)
    APT_EXPORT AptCXForm*       GetColorMatrixWritable();          // @0x82AE6758 (lazy-alloc)
    APT_EXPORT AptRenderItem*   SetDepth(int16_t nDepth);          // @0x82AE2300
    APT_EXPORT bool             GetIsPlaying() const;              // @0x82AD5C00 (movie-clip play-head bit)
    void SetIsPlaying(bool bPlaying)
    {
        AptCharacterSpriteInstBase* const pSpriteInst =
            static_cast<AptCharacterSpriteInstBase*>(mpCharacterInst);
        pSpriteInst->mbIsPlaying = bPlaying ? 1 : 0;
        if (bPlaying == true)
            SetDirtyState(bPlaying, true);
    }
    APT_EXPORT void             SetEventHandler(int nEventMask);   // @0x82AD5B48 (OR into the hash event mask)
    APT_EXPORT void             RemoveEventHandler(int32_t nMask); // @0x82AD5B70 (clear hash event bits)
    APT_EXPORT void             SetHasMask(bool bHasMask, AptRenderItem* pMask);  // @0x82AE22B8
    APT_EXPORT void             SetIsInserted();                   // @0x82AECE40 (render-tree insert notify)

    // ---- GC-value pool allocation (AptCIH is an AptValueGC) ---------------
    // operator new @0x82AE5B90 / delete @0x82AE72E8 -- allocate/free from the GC
    // value pool (gpGCPoolManager) + flip the AptValueGC_MemItem allocated flag.
    static void* operator new(size_t size);
    static void  operator delete(void* p, size_t size);

    // Release @0x82AE7390 -- AptValue vtbl[1] override: a CIHState-1, singly-referenced
    // node (only the display list owns it) pins itself -- Release is a no-op; every
    // other state/refcount delegates to AptValue::Release.
    virtual void Release() ;

    // SetMask @0x82AF6650 -- make pMaskSlave the mask for this node (the MASTER), or
    // tear the relationship down: wires the two render items' isMask/hasMask flags +
    // the "#!MASKSLAVE!#"/"#!MASKMASTER!#" native-hash cross-links, builds the slave's
    // world mask matrix from this node's parent chain, and notifies the render tree.
    // (AS .setMask, via AptCIHNativeFunctionHelper::sMethod_setMask.)
    void SetMask(AptCIH* pMaskSlave);

    // GetMask @0x82AE7B48 -- the current mask SLAVE, resolved from this master's
    // "#!MASKMASTER!#" native-hash key (or null when this node carries no mask / has no
    // property hash). Body in AptCIHBehaviour.cpp. (X360 const; r3 = the master CIH.)
    AptCIH* GetMask() const;                                    // @0x82AE7B48

    // HasClipEvent @0x82B027C0 -- does this node's sprite-base clip-event flag set
    // (x64: the LOW 24 bits of mnClipActionFlags; the high-24 form was the X360
    // layout) carry any handler in nEventMask? Body in AptCIHBehaviour.cpp.
    int32_t HasClipEvent(int32_t nEventMask);                   // header-inline (below): ARTIST has no copy
    // HasEvent @0x82B02838 -- HasClipEvent(nEventMask) OR HasEventMember(nEventMask):
    // the node responds to nEventMask via either a packed clip-event flag or an AS
    // __proto__ handler.
    int32_t HasEvent(int32_t nEventMask);                       // header-inline (below): ARTIST has no copy

    // queueClipEvents @0x82B0... -- queue this node's handlers for nEventMask (the AS
    // clip-event scan + dispatch). For each matching packed clip-event the handler is
    // enqueued on the deferred-action queue stamped with nFrameId; when bDeferred and an
    // AS __proto__ event member matches, the named child handler is enqueued instead.
    // Returns the shared 0/`undefined`-as-int the callers ignore. Body in
    // AptCIHBehaviour.cpp (the immediate byte-code run + __proto__ dispatch are live;
    // only the cross-CIH handler-rebind sub-branch remains deferred there).
    bool queueClipEvents(int nEventMask, unsigned int nFrameId, int bDeferred);   // @0x82B0...

    // GeneralisedProcess @0x82AD7548 -- the per-node generalised-process pass (the reference's static
    // AptCIH::GeneralisedProcess(AptCIH*, void*), AptCIH.h:205). Runs the registered process callbacks
    // (static `uint32_t (*)(AptCIH*, void*)` slots), recurses sprite/animation child lists, and folds the
    // results into the node's mbChildGPDirty bit (mFlagsA 0x00800000, ARTIST 0x82AD76A4). Returns that bit (0/1).
    // Body in AptCIHBehaviour.cpp.
    static uint32_t GeneralisedProcess(AptCIH* pCIH, void* pVoid);   // @0x82AD7548

    // SetGeneralizedProcessDirtyState @0x82ADCA50 -- mark this node's generalized-
    // process-dirty state. When dirtying: set the self bit (mFlagsA 0x01000000) and
    // propagate the subtree bit (bit 8) up the parent chain to the first marked
    // ancestor. When clearing: clear the self bit, then (if the subtree bit is clear)
    // scan for a still-dirty child (no effect: ARTIST's copy returns nothing).
    void SetGeneralizedProcessDirtyState(bool bDirty);         // @0x82ADCA50

    // SetProceduralProperty @0x82AE73C0 -- write a built-in AS "procedural" property
    // (the AS setProperty writer, mirror of GetProceduralProperty) by selector. The
    // selector order is the X360 jump table (word_82145258): 0 _x / 1 _y / 2 _xscale /
    // 3 _yscale / 4 _width / 5 _height / 6 _rotation / 7 _alpha / 8 colour-translate R /
    // 9 G / 10 B / 11 _visible. bASChanged stamps the AS-changed flag (mFlagsA 0x80000000).
    // Writes through the char inst's writable position/colour matrix (or SetIsVisible),
    // then re-marks the generalized-process dirty state for _visible.
    void SetProceduralProperty(uint32_t nSelector, float fValue, bool bASChanged);   // @0x82AE73C0

    // GetProceduralProperty @0x82AE2D10 -- read a built-in AS "procedural" property
    // (scale/rotation/x/y/alpha/colour/visible/width/height) by selector and return
    // it as a float; out-of-range -> -1. Derives from the node's position + colour
    // transforms (the AS getProperty reader). Case labels ATTESTED (2026-08-07) from
    // the dumped byte_82145248 remap table (0x82145240 rodata block @+0x08: 4F 51 2B
    // 40 00 09 0E 53 57 59 5B 5D; arm = loc_82AE2D80 + 4*byte): the selector order
    // matches the SetProceduralProperty jump table above exactly (0 _x .. 11
    // _visible); _width/_height go through GetBoundingRect (HOMED in
    // AptCIHBehaviour.cpp).
    float GetProceduralProperty(AptProceduralProperty eProperty) const;   // @0x82AE2D10

    // IsVisible @0x82AE2F30 -- true iff this node AND every display-list ancestor is
    // visible (walks mpDisplayListParent, testing GetProceduralProperty(_visible)).
    bool IsVisible() const;

    // SetIsMask @0x82AECE58 -- set/clear this node's render-item mask flag (with an
    // optional mask position matrix) via the writable render item, then propagate the
    // generalized-process dirty state.
    APT_EXPORT void SetIsMask(bool bIsMask, const AptMatrix* pMaskMatrix);   // @0x82AECE58

    void GetBoundingRect(AptRect* pRect) const;   // ARTIST 0x82AE2C58

    // GetBoundingRect @0x82AE2B30 -- accumulate this node's world-space bounds into
    // pAccumulator under pParentTransform: concat this node's position matrix, then
    // (sprite-base) recurse into its child display list, or (leaf shape/static-text/
    // dynamic-text) expand by the character/render-item bounds.
    void GetBoundingRect(AptRenderingContext* pContext, const AptMatrix* pParentTransform, AptRect* pAccumulator) const;   // @0x82AE2B30

    // ProcessMaskMatricies @0x82AEDAE0 -- when this node's render item is flagged as a
    // mask: clamp its colour-scale alpha up to the minimum mask alpha (51), then rebuild
    // the mask's world position matrix by concatenating every display-list ancestor's
    // position transform top-down, install it on the writable render item (SetIsMask),
    // and (re)mark the generalized-process dirty state. Returns true when a mask was
    // (re)processed, false when the node carries no mask.
    static uint32_t ProcessMaskMatricies(AptCIH* pCIH, void* pVoid);   // @0x82AEDAE0

    // ProcessCustomControls -- the per-frame custom-control refresh pass AptUpdate
    // installs into the second generalised-process slot alongside ProcessTextInst /
    // ProcessMaskMatricies. Body in AptCIHBehaviour.cpp.
    static uint32_t ProcessCustomControls(AptCIH* pCIH, void* pVoid);   // @0x82B07788

    // CleanNativeFunctions @0x82AD6FB8 -- shutdown teardown: Release + null each of the
    // process-wide ActionScript native-function singletons (the built-in AS functions
    // registered at startup). Static: the X360 takes no `this`. (Called by AptUpdateShutdown.)
    static void CleanNativeFunctions();   // @0x82AD6FB8

    // The "unresolved / empty text render-data" sentinel: a dynamic-text field whose render-data handle is NULL or the
    // address of this word has nothing resolved (reference AptCIH.h:558 `static int sEmptyAssetString`, defined
    // `= -1` at AptCIH.cpp:115; ARTIST holds it at 0x82F72DB0 = 0xFFFFFFFF, and ProcessTextInst 0x82B076F0 compares
    // the handle with its address, `addi r10,r10,0x2db0 ; cmplw`).
    static int sEmptyAssetString;

    // ProcessTextInst @0x82B076F0 -- per-frame dynamic-text refresh. Only acts on a
    // dynamic-text node (char type tag 2). When the node is visible and its render-data
    // handle is unresolved (0 / the empty-text sentinel) or its text is dirty (state
    // bit0 clear), it re-resolves the text (EnsureStringAllocated, fed the parent node
    // so inherited TextFormat resolves). Returns true if the node is dynamic text.
    static uint32_t ProcessTextInst(AptCIH* pCIH, void* pVoid);   // @0x82B076F0

    // EnsureStringAllocated @0x82B06F08 -- the deep dynamic-text build/layout path
    // (AptCharacterTextInst::UpdateText + the host string-layout call that bakes the
    // field's render data). Body HOMED in AptCIHText.cpp; pParent is the display-list
    // parent (inherited TextFormat source).
    void EnsureStringAllocated(AptCIH* pParent);   // @0x82B06F08
};

// ARTIST 0x82B0D728..0x82B0D76C stores the three static callback entry points in word slots (the reference's
// `uint32_t (*sCIHProcessCb)(AptCIH* pCIH, void* pVoid)`, AptCIH.h:206-208); GeneralisedProcess 0x82AD7548 calls each
// through its slot and or-s the result without narrowing.
typedef uint32_t (*AptCIHProcessCallback)(AptCIH* pCIH, void* pVoid);
CGS_STATIC_ASSERT(sizeof(AptCIHProcessCallback) == 4, "ARTIST CIH callback word");
extern AptCIHProcessCallback AptCIH_sCIHProcessCb;
extern AptCIHProcessCallback AptCIH_sCIHProcessCb1;
extern AptCIHProcessCallback AptCIH_sCIHProcessCb2;

AptCIH* _AptGetAnimationAtLevel(int nLevel);
void AptUpdateZombieVector(bool bClear);

inline void AptCIH::DecZombieCount()
{
    --mInstanceFlags.mnZombieCount;
    if (mInstanceFlags.mnZombieCount == 0)
        AptUpdateZombieVector(false);
}

// The header-inline accessors ARTIST expands in ClearCIH (0x82AF6020) and keeps standalone copies of: GetCIHState / SetCIHState
// (0x82AF6038 / 0x82AF64B8), GetZombieCount (0x82AF6410), IsSpriteInst (0x82AF6154), GetNativeHash (0x82AF61F8), IsMask and
// HasMask (0x82AF615C / 0x82AF6258).
inline uint32_t AptCIH::GetCIHState() const { return (mFlagsA >> 29) & 3u; }
inline void AptCIH::SetCIHState(uint32_t eState)
{
    mFlagsA = (mFlagsA & ~0x60000000u) | ((eState & 3u) << 29);
}
inline int32_t AptCIH::GetZombieCount() const { return mInstanceFlags.mnZombieCount; }
inline bool AptCIH::IsSpriteInst() const
{
    return mpCharacterInst->IsSpriteInst();
}
inline AptNativeHash* AptCIH::GetNativeHash() const
{
    return mpCharacterInst ? mpCharacterInst->mpProperties : 0;
}
inline bool AptCIH::IsMask() const  { return mpCharacterInst->GetIsMask(); }
inline bool AptCIH::HasMask() const { return mpCharacterInst->GetHasMask(); }

// IsAnimationInst @0x82AD5AB0 -- the character type tag is 9 (the reference's header-inline predicate, AptCIH.inl). ARTIST keeps a
// 32-byte standalone copy and expands the test in SetCharacterInst (0x82B005D0..0x82B005E0) and ClearCIH (0x82AF6418..0x82AF6424).
inline bool AptCIH::IsAnimationInst() const
{
    return mpCharacterInst->GetTypeTag() == 9;
}

// IsButtonInst @0x82AD5A10 -- the character type tag is 4. The reference declares it APT_INLINE (AptCIH.h:335, body
// AptCIH.inl:169); ARTIST keeps a 32-byte standalone copy and expands the test in AptDisplayList::tick (0x82AD9C48..0x82AD9C58).
inline bool AptCIH::IsButtonInst() const
{
    return mpCharacterInst->GetTypeTag() == 4;
}

// SetIsInserted @0x82AECE40 -- the reference's body (AptCIH.inl:394): when this node owns a character instance, notify the
// render tree that the item was (re)inserted. Void: ARTIST's copy tail-calls AptCharacterInst::ItemInserted (0x82AECE4C)
// and its callers ignore r3; they expand it (0x82AEE758, 0x82AEE680, 0x82AEE908). The reference declares it APT_INLINE
// (AptCIH.h:445), so it lives here.
inline void AptCIH::SetIsInserted()
{
    if (mpCharacterInst != NULL)
        AptCharacterInst::ItemInserted(this);
}

// HasClipEvent / HasEvent -- the reference's bodies (AptCIH.cpp: HasClipEvent through GetSpriteInstBase()->HasClipAction,
// HasEvent = HasClipEvent(n) || HasEventMember(n)). ARTIST holds no out-of-line copy of either (the addresses the old
// comments gave, 0x82B027C0 / 0x82B02838, lie inside other functions) and expands both in its callers (HasMouseEvent
// 0x82AE2284..0x82AE2298), so they are header-inline here.
inline int32_t AptCIH::HasClipEvent(int32_t nEventMask)
{
    return GetSpriteInstBase()->HasClipAction(nEventMask);
}

inline int32_t AptCIH::HasEvent(int32_t nEventMask)
{
    return HasClipEvent(nEventMask) || HasEventMember(nEventMask);
}

inline AptCIH* AptCIH::GetRootAnimation()
{
    // The reference's text (AptCIH.cpp:7151).
    AptCIH* pSprtTmp = this;

    if (IsNone())
        return _AptGetAnimationAtLevel(0);

    while (!pSprtTmp->IsAnimationInst() && !pSprtTmp->IsLevelInst())
    {
        pSprtTmp = pSprtTmp->GetDisplayListParent();
    }
    return pSprtTmp;
}
