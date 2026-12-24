#pragma once

// CgsSceneManager::SceneManagerIO::InFineQueryQueue<N>, DWARF CgsSceneManagerIO_FineQuery.h:158: the fine-query request
// queue, a VariableEventQueue<N,16> whose members build the request records. The records themselves
// (InEventLineTestFine and its siblings, this header's :50 / :76) are still in CgsSceneManagerIO_EventLineTest.h.

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                   // CgsModule::VariableEventQueue<N,16>
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTest.h"   // InEventLineTestFine, EExclusionMode

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    template <s32 N>
    struct InFineQueryQueue : public CgsModule::VariableEventQueue<N, 16>
    {
    public:
        // DWARF h:222, local lEvent (h:225). ARTIST has no copy: TriggerEntityModule::ProcessTriggerQueryEvents inlines it at
        // 0x82306D48..0x82306D74 (AddEvent type 5). The seven stores are in the order of the PS3 lines h:226..h:232.
        void LineTestFine(SceneQueryId lQueryId, u32 lx32EntityTypeFlags, u8 lxVolumeTypeFlags, Vector3 lLineStart,
                          Vector3 lLineEnd, EntityId lExcludeEntity, EExclusionMode leExclusionMode)
        {
            InEventLineTestFine lEvent;
            lEvent.mQueryId            = lQueryId;
            lEvent.mx32EntityTypeFlags = lx32EntityTypeFlags;
            lEvent.mLineStart          = lLineStart;
            lEvent.mLineEnd            = lLineEnd;
            lEvent.mxVolumeTypeFlags   = lxVolumeTypeFlags;
            lEvent.mExcludeEntityId    = lExcludeEntity;
            lEvent.meExclusionMode     = leExclusionMode;

            this->AddEvent(lEvent, 5);
        }
    };
}
}
