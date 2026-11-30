#include "CgsModuleSingleBuffered.h"

#include <GameShared/GameClasses/Core/CgsAssertMessageAt.h>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
static const char KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER[] =
    "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleSingleBuffered.h";
#define KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\" \
    "CgsModuleSingleBuffered.h"
static const char KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE[] = "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsModuleSingleBuffered.cpp"; // ARTIST filename 0x820E84E8
void CgsModule::ModuleSingleBuffered::Construct()
{
    this->mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_START;
    this->meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_DONE;

    this->mbIsNewModule = false;

    mInputBuffer.Construct();
    mOutputBuffer.Construct();

    this->mpInputStructure = 0;
    this->mpOutputStructure = 0;
}

bool CgsModule::ModuleSingleBuffered::Prepare()
{
    switch (mePrepareStage)
    {
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_START:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_START;
            mpInputStructure  = 0;
            mpOutputStructure = 0;
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_INPUT:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_INPUT;
            if (!mbIsNewModule)
            {
                mInputBuffer.Prepare();
            }
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_ALLOCINPUT:
            // FLAG: ARTIST Prepare @ 0x8286E824 sets the stage to ALLOCINPUT(2) here (li r11,2;
            // stw r11,8(r31)) before CreateInputDataStructure (DecFIGS LABEL_5: v1[2]=2). Was
            // mistakenly ALLOCOUTPUT(4), which corrupted the resume point on a partial Prepare.
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_ALLOCINPUT;
            if (!mbIsNewModule)
            {
                CgsModule::DataStructure *lpDataStructure = CreateInputDataStructure();
                if (!lpDataStructure)
                    return false;
                mInputBuffer.SetDataStructure(lpDataStructure);
            }
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_OUTPUT:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_OUTPUT;
            if (!mbIsNewModule)
            {
                mOutputBuffer.Prepare();
            }
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_ALLOCOUTPUT:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_ALLOCOUTPUT;
            if (!mbIsNewModule)
            {
                CgsModule::DataStructure * dsOut = CreateOutputDataStructure();
                if (!dsOut)
                    return false;
                mOutputBuffer.SetDataStructure(dsOut);
            }
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_DATASTRUCTURES:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_DATASTRUCTURES;
            if (!mbIsNewModule)
            {
                if (!mpInputStructure)
                    LockInputForWrite();

                if (!mpOutputStructure)
                    LockOutputForWrite();

                if (!PrepareDataStructures(mpInputStructure, mpOutputStructure))
                    return false;

                UnlockInputForWrite();
                UnlockOutputForWrite();
            }
        case EManagerPrepareStage::E_MANAGERPREPARESTAGE_DONE:
            this->meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_START;
            this->mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Unknown prepare stage", KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 176);

            return false;
    }
}

bool CgsModule::ModuleSingleBuffered::Release()
{
    switch (meReleaseStage)
    {
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_START:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_START;
            mpInputStructure  = 0;
            mpOutputStructure = 0;
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_DATASTRUCTURES:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_DATASTRUCTURES;
            if (!mbIsNewModule)
            {
                if (!mpInputStructure)
                    LockInputForWrite();
                if (!mpOutputStructure)
                    LockOutputForWrite();

                if (!ReleaseDataStructures(mpInputStructure, mpOutputStructure))
                    return false;

                UnlockInputForWrite();
                UnlockOutputForWrite();
            }
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_FREEINPUT:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_FREEINPUT;
            if (!mbIsNewModule)
            {
                CgsModule::DataStructure* lpDataStructure = mInputBuffer.GetDataStructure();
                if (!DestroyInputDataStructure(lpDataStructure))
                    return false;
                mInputBuffer.SetDataStructure(0);
            }
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_INPUT:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_INPUT;
            if (!mbIsNewModule)
            {
                mInputBuffer.Release();
            }
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_FREEOUTPUT:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_FREEOUTPUT;
            if (!mbIsNewModule)
            {
                CgsModule::DataStructure *lpDataStructure = mOutputBuffer.GetDataStructure();
                if (!DestroyOutputDataStructure(lpDataStructure))
                    return false;
                mOutputBuffer.SetDataStructure(0);
            }
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_OUTPUT:
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_OUTPUT;
            if (!mbIsNewModule)
            {
                mOutputBuffer.Release();
            }
        case EManagerReleaseStage::E_MANAGERRELEASESTAGE_DONE:
            mePrepareStage = EManagerPrepareStage::E_MANAGERPREPARESTAGE_START;
            meReleaseStage = EManagerReleaseStage::E_MANAGERRELEASESTAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Unknown release stage", KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 308);

            return false;
    }
}

void CgsModule::ModuleSingleBuffered::Destruct()
{
    this->mpInputStructure = 0;
    this->mpOutputStructure = 0;
    mInputBuffer.Destruct();
    mOutputBuffer.Destruct();
}

void CgsModule::ModuleSingleBuffered::Update()
{
    // Empty on purpose as this is for derived classes to implement
}

void CgsModule::ModuleSingleBuffered::SetMultiThreaded(bool isMultiThreaded)
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 365);
    mInputBuffer.SetMultiThreaded(isMultiThreaded);
    mOutputBuffer.SetMultiThreaded(isMultiThreaded);
}

void CgsModule::ModuleSingleBuffered::LockForInput()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 384);
    LockInputForWrite();
}

void CgsModule::ModuleSingleBuffered::UnlockForInput()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 400);
    UnlockInputForWrite();
}

void CgsModule::ModuleSingleBuffered::LockForOutput()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 416);
    LockOutputForRead();
}

void CgsModule::ModuleSingleBuffered::UnlockForOutput()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_FILE, 432);
    UnlockOutputForRead();
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::GetInputStructure() const
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 354);
    return mpInputStructure;
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::GetOutputStructure() const
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 370);
    return mpOutputStructure;
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::CreateInputDataStructure()
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 125);

    return 0;
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::CreateOutputDataStructure()
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 129);

    return 0;
}

bool CgsModule::ModuleSingleBuffered::DestroyInputDataStructure(DataStructure* lpDataStructure)
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 133);

    return false;
}

bool CgsModule::ModuleSingleBuffered::DestroyOutputDataStructure(DataStructure* lpDataStructure)
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 137);

    return false;
}

bool CgsModule::ModuleSingleBuffered::PrepareDataStructures(DataStructure* lpInputDataStructure, DataStructure* lpOutputDataStructure)
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 141);

    return false;
}

bool CgsModule::ModuleSingleBuffered::ReleaseDataStructures(DataStructure* lpInputDataStructure, DataStructure* lpOutputDataStructure)
{
    CGS_ASSERT_STREAM_AT(mbIsNewModule,
        "This is a new module type - can't lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 145);

    return false;
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::LockInputForRead()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 232);
    mInputBuffer.LockForRead();
    mpInputStructure = mInputBuffer.GetDataStructure();
    return mpInputStructure;
}

void CgsModule::ModuleSingleBuffered::UnlockInputForRead()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 267);
    mInputBuffer.UnlockForRead();
    mpInputStructure = 0;
}

CgsModule::DataStructure *CgsModule::ModuleSingleBuffered::LockOutputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 284);
    mOutputBuffer.LockForWrite();
    mpOutputStructure = mOutputBuffer.GetDataStructure();
    return mpOutputStructure;
}

void CgsModule::ModuleSingleBuffered::UnlockOutputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_ASSERT_HEADER, 320);
    mOutputBuffer.UnlockForWrite();
    mpOutputStructure = 0;
}

CgsModule::DataStructure *CgsModule::ModuleSingleBuffered::LockInputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 214);
    mInputBuffer.LockForWrite();
    mpInputStructure = mInputBuffer.GetDataStructure();
    return mpInputStructure;
}

void CgsModule::ModuleSingleBuffered::UnlockInputForWrite()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 250);
    mInputBuffer.UnlockForWrite();
    mpInputStructure = 0;
}

CgsModule::DataStructure* CgsModule::ModuleSingleBuffered::LockOutputForRead()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 302);
    mOutputBuffer.LockForRead();
    mpOutputStructure = mOutputBuffer.GetDataStructure();
    return mpOutputStructure;
}

void CgsModule::ModuleSingleBuffered::UnlockOutputForRead()
{
    CGS_ASSERT_STREAM_AT(!mbIsNewModule,
        "This is an old module type - must use old lock/unlock etc etc\n",
        KAC_CGS_MODULE_SINGLE_BUFFERED_PRIVATE_HEADER, 337);
    mOutputBuffer.UnlockForRead();
    mpOutputStructure = 0;
}
