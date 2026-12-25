#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "CgsModule.h"
#include "CgsDataBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <eathread/eathread_rwmutex.h>
#define CGS_ARTIST_MODULE_SINGLE_BUFFERED_HEADER "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleSingleBuffered.h"
namespace CgsModule
{
    class ModuleSingleBuffered : public Module
    {
        enum  EManagerPrepareStage {
            E_MANAGERPREPARESTAGE_START = 0,
            E_MANAGERPREPARESTAGE_INPUT = 1,
            E_MANAGERPREPARESTAGE_ALLOCINPUT = 2,
            E_MANAGERPREPARESTAGE_OUTPUT = 3,
            E_MANAGERPREPARESTAGE_ALLOCOUTPUT = 4,
            E_MANAGERPREPARESTAGE_DATASTRUCTURES = 5,
            E_MANAGERPREPARESTAGE_DONE = 6,
        };

        enum  EManagerReleaseStage {
            E_MANAGERRELEASESTAGE_START = 0,
            E_MANAGERRELEASESTAGE_DATASTRUCTURES = 1,
            E_MANAGERRELEASESTAGE_FREEOUTPUT = 2,
            E_MANAGERRELEASESTAGE_OUTPUT = 3,
            E_MANAGERRELEASESTAGE_FREEINPUT = 4,
            E_MANAGERRELEASESTAGE_INPUT = 5,
            E_MANAGERRELEASESTAGE_DONE = 6,
        };

        EManagerPrepareStage mePrepareStage;
        EManagerReleaseStage meReleaseStage;

        DataBuffer mInputBuffer;
        DataBuffer mOutputBuffer;

        DataStructure* mpInputStructure;
        DataStructure* mpOutputStructure;

    public:
        void Construct() ;
        bool Prepare() ;
        bool Release() ;
        void Destruct() ;
        void Update() ;
        void SetMultiThreaded(bool isMultiThreaded) ;

        DataStructure* GetOutputStructure() const;

        void LockForInput() ;
        void UnlockForInput() ;
        void LockForOutput() ;
        void UnlockForOutput() ;

    protected:
        virtual DataStructure* CreateInputDataStructure();
        virtual DataStructure* CreateOutputDataStructure();
        bool DestroyInputDataStructure(DataStructure* pDataStructure) ;
        bool DestroyOutputDataStructure(DataStructure* pDataStructure) ;
        bool PrepareDataStructures(DataStructure* pInputDataStructure, DataStructure* pOutputDataStructure) ;
        bool ReleaseDataStructures(DataStructure* pInputDataStructure, DataStructure* pOutputDataStructure) ;

        DataStructure* LockInputForRead();
        void UnlockInputForRead();

        DataStructure* LockOutputForWrite();
        void UnlockOutputForWrite();

        DataStructure* GetInputStructure() const;

    private:
        DataStructure* LockInputForWrite();
        void UnlockInputForWrite();

        DataStructure* LockOutputForRead();
        void UnlockOutputForRead();

    };

    inline DataStructure* ModuleSingleBuffered::LockInputForRead()
    {
        CGS_ASSERT_STREAM_AT(!mbIsNewModule,
            "This is an old module type - must use old lock/unlock etc etc\n",
            CGS_ARTIST_MODULE_SINGLE_BUFFERED_HEADER, 232);
        mInputBuffer.LockForRead();
        mpInputStructure = mInputBuffer.GetDataStructure();
        return mpInputStructure;
    }

    inline void ModuleSingleBuffered::UnlockInputForRead()
    {
        CGS_ASSERT_STREAM_AT(!mbIsNewModule,
            "This is an old module type - must use old lock/unlock etc etc\n",
            CGS_ARTIST_MODULE_SINGLE_BUFFERED_HEADER, 267);
        mInputBuffer.UnlockForRead();
        mpInputStructure = 0;
    }

}
#undef CGS_ARTIST_MODULE_SINGLE_BUFFERED_HEADER

#ifndef CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE
#define CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleSingleBuffered.h"   // the path these bodies' asserts carry in ARTIST
#endif


inline CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::GetInputStructure() const
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE, 354);
    return mpInputStructure;
}

inline CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::GetOutputStructure() const
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE, 370);
    return mpOutputStructure;
}

inline CgsModule::DataStructure *CgsModule::ModuleSingleBuffered::LockOutputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE, 284);
    mOutputBuffer.LockForWrite();
    mpOutputStructure = mOutputBuffer.GetDataStructure();
    return mpOutputStructure;
}

inline void CgsModule::ModuleSingleBuffered::UnlockOutputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        CGS_ARTIST_CGSMODULESINGLEBUFFERED_H_FILE, 320);
    mOutputBuffer.UnlockForWrite();
    mpOutputStructure = 0;
}
