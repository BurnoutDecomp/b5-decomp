#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"

// CgsSceneManager::VolumeInstanceId::SetEntityIDEntityIndex, DWARF CgsVolumeInstanceId.h:86 (body :227, local lEntityId :229): a header-inline
// member in the original, kept out of line here for now. ARTIST has a standalone copy (0x822B0E70) with EntityId::SetEntityIndex
// (assert CgsEntityId.h:160) inlined into it, and its callers CALL it (PhysicallyCrashTrafficCar 0x825CAC10 at 0x825CACAC
// `bl 0x822b0e70`). With the body in the header the XDK folds this wrapper into that caller and calls EntityId::SetEntityIndex there
// instead (bmcheck --header: 0x825CAC10 exact -> 87.4). EntityId::SetEntityIndex itself is still the out-of-line member of
// CgsEntityId.cpp (its copy 0x8229FF58 is exact only from there), so the inlined form of this body needs ARTIST's BrnPhysicsUnity2
// (_compile :18289 / :18298) to exist here.

namespace CgsSceneManager
{
    void VolumeInstanceId::SetEntityIDEntityIndex(u32 luEntityIndex)
    {
        EntityId lEntityId = GetEntityId();
        lEntityId.SetEntityIndex(luEntityIndex);
        SetEntityId(lEntityId);
    }
}
