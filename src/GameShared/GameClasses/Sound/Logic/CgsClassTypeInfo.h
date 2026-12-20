#ifndef CGS_SOUND_LOGIC_CGSCLASSTYPEINFO_H
#define CGS_SOUND_LOGIC_CGSCLASSTYPEINFO_H

#include "types.hpp"

// ============================================================================
// CgsSound::Logic::ClassTypeInfo<T> -- the per-class RTTI descriptor for the
// sound-logic families (EffectBase / State / StateManager). Templated on the leaf
// class; holds the object id, type name, base descriptor and a factory hook.
//
// DWARF: each family header cites the same descriptor shape at its line 313
// (CgsEffectBase.h:313 / CgsState.h:313 / CgsStateManager.h:313 -- the original
// shares one template across the three homes). CANONICAL SINGLE DEFINITION
// (2026-08-25, audio-faithfulness wave 1): the three per-header copies were
// non-identical token sequences (CgsEffectBase.h's carried an extra CreateObject
// convenience member) -- a genuine ODR violation that also broke any TU
// co-including two homes. This header is now the ONE definition; the family
// headers #include it. The CreateObject member is retained (superset; a null-safe
// inline over the createObject hook).
//
// Follows the CgsEnvironment.h "ODR FOLD" precedent (2026-06-25).
// ============================================================================

namespace CgsSound
{
namespace Logic
{

template <typename T>
struct ClassTypeInfo
{
    ClassTypeInfo(s32 aiObjectID,
                  const char* apcTypeName,
                  ClassTypeInfo<T>* apBaseTypeInfo,
                  T* (*apfnCreateObject)(u32))
        : ObjectID(aiObjectID)
        , typeName(apcTypeName)
        , baseTypeInfo(apBaseTypeInfo)
        , createObject(apfnCreateObject)
    {
    }

    // DWARF CgsEffectBase.h:313 family: T* CreateObject(unsigned). ARTIST StateManager::CreateEffectObject 0x826A5550 calls the hook
    // (+0xC) with no null test; the caller has already established the descriptor.
    T* CreateObject(u32 au32Param) { return createObject(au32Param); }

    s32               ObjectID;     // :316
    const char*       typeName;     // :317
    ClassTypeInfo<T>* baseTypeInfo; // :318
    T* (*createObject)(u32);        // :319

private:
    void AddToClassTypeInfoArray();
};

struct State;
struct StateManager;

template<>
void ClassTypeInfo<State>::AddToClassTypeInfoArray();
template<>
void ClassTypeInfo<StateManager>::AddToClassTypeInfoArray();

// DecFIGS CgsEffectBase.h:326/351. ARTIST folds the field writes into
// static data and calls AddToClassTypeInfoArray from each startup thunk.
template<>
inline ClassTypeInfo<State>::ClassTypeInfo(s32 aiObjectID,
                                          const char* apcTypeName,
                                          ClassTypeInfo<State>* apBaseTypeInfo,
                                          State* (*apfnCreateObject)(u32))
    : ObjectID(aiObjectID)
    , typeName(apcTypeName)
    , baseTypeInfo(apBaseTypeInfo)
    , createObject(apfnCreateObject)
{
    AddToClassTypeInfoArray();
}

// ARTIST registers each preinitialised ClassTypeInfo<StateManager> from its startup thunk
// through the member AddToClassTypeInfoArray (0x8268DFE8, e.g. the thunk 0x82C61B58).
template<>
inline ClassTypeInfo<StateManager>::ClassTypeInfo(s32 aiObjectID,
                                          const char* apcTypeName,
                                          ClassTypeInfo<StateManager>* apBaseTypeInfo,
                                          StateManager* (*apfnCreateObject)(u32))
    : ObjectID(aiObjectID)
    , typeName(apcTypeName)
    , baseTypeInfo(apBaseTypeInfo)
    , createObject(apfnCreateObject)
{
    AddToClassTypeInfoArray();
}

// The effect descriptors follow the same pattern: ARTIST registers each preinitialised
// ClassTypeInfo<EffectControl> / <EffectObject> from its startup thunk through the member
// AddToClassTypeInfoArray (0x8268DD48 / 0x8268DE28, e.g. the MusicEffect thunk 0x82C62E80).
struct EffectControl;
struct EffectObject;

template<>
void ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray();
template<>
void ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray();

template<>
inline ClassTypeInfo<EffectControl>::ClassTypeInfo(s32 aiObjectID,
                                          const char* apcTypeName,
                                          ClassTypeInfo<EffectControl>* apBaseTypeInfo,
                                          EffectControl* (*apfnCreateObject)(u32))
    : ObjectID(aiObjectID)
    , typeName(apcTypeName)
    , baseTypeInfo(apBaseTypeInfo)
    , createObject(apfnCreateObject)
{
    AddToClassTypeInfoArray();
}

template<>
inline ClassTypeInfo<EffectObject>::ClassTypeInfo(s32 aiObjectID,
                                          const char* apcTypeName,
                                          ClassTypeInfo<EffectObject>* apBaseTypeInfo,
                                          EffectObject* (*apfnCreateObject)(u32))
    : ObjectID(aiObjectID)
    , typeName(apcTypeName)
    , baseTypeInfo(apBaseTypeInfo)
    , createObject(apfnCreateObject)
{
    AddToClassTypeInfoArray();
}

} // namespace Logic
} // namespace CgsSound

#endif // CGS_SOUND_LOGIC_CGSCLASSTYPEINFO_H
