#pragma once

// CgsPhysics::JointId (DWARF GameShared/GameClasses/Physics/JointId.h:53..:128): the joint twin of RigidBodyId
// (CgsRigidBody.h), a packed 64-bit handle: the entity id in the high word, user id A in bits 31..16, user id B in
// bits 15..0. ARTIST inlines Set into ArticulatedJointId::Set (0x825B4738..0x825B4788) and ArticulatedJoint::Construct
// (0x825B8E5C..0x825B8E8C): the invalid id is stored first, then each field is cleared and or-ed in.

#include "types.hpp"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"

namespace CgsPhysics
{
    class JointId
    {
    public:
        inline void                      Set( CgsSceneManager::EntityId lEntityId, u16 lu16UserIDA, u16 lu16UserIDB );   // h:59
        inline void                      Set( u64 lu64Id );                                                             // h:71
        inline void                      SetEntityId( CgsSceneManager::EntityId lEntityId );                            // h:75
        inline CgsSceneManager::EntityId GetEntityId() const;                                                           // h:78
        inline u16                       GetUserIDA() const;                                                            // h:93
        inline u16                       GetUserIDB() const;                                                            // h:96
        inline void                      SetUserIDA( u16 lu16UserIDA );                                                 // h:103
        inline void                      SetUserIDB( u16 lu16UserIDB );                                                 // h:107
        inline void                      SetInvalid();                                                                  // h:110
        inline bool                      IsInvalid() const;                                                             // h:113
        inline u64                       GetRawId() const { return mId; }                                               // h:116

        JointId() {}                                                                                                    // h:120
        JointId( u64 lId ) { mId = lId; }                                                                               // h:121
        operator u64 () const { return mId; }                                                                           // h:122

    private:
        u64 mId;                                                                                                        // h:125
    };

    static const JointId K_INVALID_JOINT_ID = 0xFFFFFFFFFFFFFFFFULL;   // h:128; ARTIST 0x82F2A3B0

    inline void
    JointId::Set( CgsSceneManager::EntityId lEntityId, u16 lu16UserIDA, u16 lu16UserIDB )
    {
        mId = K_INVALID_JOINT_ID;
        SetEntityId( lEntityId );
        SetUserIDA( lu16UserIDA );
        SetUserIDB( lu16UserIDB );
    }

    inline void
    JointId::Set( u64 lu64Id )
    {
        mId = lu64Id;
    }

    inline void
    JointId::SetEntityId( CgsSceneManager::EntityId lEntityId )
    {
        mId &= 0xFFFFFFFFULL;
        mId |= ( (u64)(u32)lEntityId << 32 );
    }

    inline CgsSceneManager::EntityId
    JointId::GetEntityId() const
    {
        u32 luEntityId = static_cast<u32>( mId >> 32 );
        return (CgsSceneManager::EntityId)luEntityId;
    }

    inline u16
    JointId::GetUserIDA() const
    {
        return (u16)( mId >> 16 );
    }

    inline u16
    JointId::GetUserIDB() const
    {
        return (u16)( mId & 0xFFFF );
    }

    inline void
    JointId::SetUserIDA( u16 lu16UserIDA )
    {
        mId &= ~( 0xFFFFULL << 16 );
        mId |= ( (u64)lu16UserIDA << 16 );
    }

    inline void
    JointId::SetUserIDB( u16 lu16UserIDB )
    {
        mId &= ~0xFFFFULL;
        mId |= (u64)lu16UserIDB;
    }

    inline void
    JointId::SetInvalid()
    {
        mId = K_INVALID_JOINT_ID;
    }

    inline bool
    JointId::IsInvalid() const
    {
        return mId == K_INVALID_JOINT_ID;
    }
}
