#pragma once

#include "CgsModuleSingleBuffered.h"
#include <GameShared/GameClasses/Core/CgsAssert.h>

// ARTIST finds this header through a relative include directory: every inlined accessor assert below loads the
// string at 0x82017D78 `..\..\..\GameShared\GameClasses\Module/CgsModuleSingleBufferedTemplate.h`
// (PVSModule::Prepare 0x82302E00 line 64, GetInputInterface 0x822BAF78 line 73, GetOutputInterface 0x822BAFF0 and
// GetGameDataRequestInt 0x822BB068 line 82; the out-of-line copy 0x822AA000 line 64). The six accessors sit nine
// lines apart in DWARF (h:52 / :61 / :70 / :79 / :88 / :97) and each asserts three lines below its declaration,
// so the lines below are DWARF's declaration + 3; the three seen in ARTIST are 64 / 73 / 82, the other three
// (55, 91, 100) follow from the same nine-line pitch.
#define CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleSingleBufferedTemplate.h"

namespace CgsModule
{
    template<class TInputBuffer, class TOutputBuffer>
    class ModuleSingleBufferedTemplate : public ModuleSingleBuffered
    {
    public:
        const TInputBuffer* SafeLockInputForRead()
        {
            const TInputBuffer* lpBuffer = reinterpret_cast<const TInputBuffer*>(LockInputForRead());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 55);
            return lpBuffer;
        }

        TOutputBuffer* SafeLockOutputForWrite()
        {
            TOutputBuffer* lpBuffer = reinterpret_cast<TOutputBuffer*>(LockOutputForWrite());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 64);
            return lpBuffer;
        }

        TInputBuffer* SafeGetInputStructure() const
        {
            TInputBuffer* lpBuffer = reinterpret_cast<TInputBuffer*>(GetInputStructure());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 73);
            return lpBuffer;
        }

        TOutputBuffer* SafeGetOutputStructure() const
        {
            TOutputBuffer* lpBuffer = reinterpret_cast<TOutputBuffer*>(GetOutputStructure());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 82);
            return lpBuffer;
        }

        void ClearInputBuffer()
        {
            TInputBuffer* lpBuffer = reinterpret_cast<TInputBuffer*>(GetInputStructure());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 91);
            lpBuffer->Clear();
        }

        void ClearOutputBuffer()
        {
            TOutputBuffer* lpBuffer = reinterpret_cast<TOutputBuffer*>(GetOutputStructure());
            CGS_ASSERT_AT(lpBuffer != NULL, "lpBuffer != NULL", CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE, 100);
            lpBuffer->Clear();
        }

    protected:

        CgsModule::DataStructure* CreateInputDataStructure()
        {
            TInputBuffer* lpInput = (TInputBuffer*)&mInputBuffer;
            lpInput->Construct();
            return lpInput;
        }

        CgsModule::DataStructure* CreateOutputDataStructure()
        {
            TOutputBuffer* lpOutput = (TOutputBuffer*)&mOutputBuffer;
            lpOutput->Construct();
            return lpOutput;
        }

        bool DestroyInputDataStructure(DataStructure *lpDataStructure)
        {
            TInputBuffer* lpInput = (TInputBuffer*)lpDataStructure;
            lpInput->Destruct();

            return true;
        }

        bool DestroyOutputDataStructure(DataStructure *lpDataStructure)
        {
            TOutputBuffer* lpOutput = (TOutputBuffer*)lpDataStructure;
            lpOutput->Destruct();

            return true;
        }

        bool PrepareDataStructures(DataStructure *lpInputDataStructure, DataStructure *lpOutputDataStructure)
        {
            TInputBuffer* lpInput = (TInputBuffer*)lpInputDataStructure;
            TOutputBuffer* lpOutput = (TOutputBuffer*)lpOutputDataStructure;

            bool lbDone = true;
            lbDone = lpInput->Prepare() && lbDone;
            lbDone = lpOutput->Prepare() && lbDone;
            return lbDone;
        }

        bool ReleaseDataStructures(DataStructure *lpInputDataStructure, DataStructure *lpOutputDataStructure)
        {
            TInputBuffer* lpInput = (TInputBuffer*)lpInputDataStructure;
            TOutputBuffer* lpOutput = (TOutputBuffer*)lpOutputDataStructure;

            bool lbDone = true;
            lbDone = lpInput->Release() && lbDone;
            lbDone = lpOutput->Release() && lbDone;
            return lbDone;
        }

    private:
        TInputBuffer mInputBuffer;
        TOutputBuffer mOutputBuffer;
    };
}

#undef CGS_ARTIST_CGSMODULESINGLEBUFFEREDTEMPLATE_FILE
