#include "GameShared/GameClasses/System/Resource/CgsResourceModule.h"
#include "GameShared/GameClasses/System/Resource/CgsBundleLoaderModuleIO.h"   // BundleLoaderIO::OutputBuffer / InputBuffer_Record
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h"           // PoolIO::InputBuffer / OutputBuffer

// DWARF member resource/CgsResourceBridgeBundleLoaderToPool.cpp (:29 / :43). ARTIST keeps no copy of either function:
// ResourceModule::Update expands them at 0x82907C3C..0x82907C58 and 0x82907CF0..0x82907D08.

namespace CgsResource
{
    void ResourceModule::BridgeBundleLoaderToPool(PoolIO::InputBuffer* lpPoolModuleInputBuffer,
                                                  const BundleLoaderIO::OutputBuffer* lpBundleLoaderModuleOutputBuffer)
    {
        PoolIO::InputBuffer::PoolInputQueue* lpPoolInputQueue = lpPoolModuleInputBuffer->GetPoolInputQueue();
        const BundleLoaderIO::OutputBuffer::PoolSendQueue* lpBundleLoaderOutputQueue = lpBundleLoaderModuleOutputBuffer->GetPoolSendQueue();

        lpPoolInputQueue->Append(*lpBundleLoaderOutputQueue);
    }

    void ResourceModule::BridgePoolToBundleLoader(BundleLoaderIO::InputBuffer_Record* lpBundleLoaderModuleInputBuffer,
                                                  const PoolIO::OutputBuffer* lpPoolModuleOutputBuffer)
    {
        const PoolIO::OutputBuffer::PoolOutputQueue* lpPoolOutputQueue = lpPoolModuleOutputBuffer->GetPoolOutputQueue();
        BundleLoaderIO::InputBuffer_Record::PoolReceiveQueue* lpBundleLoaderInputQueue = lpBundleLoaderModuleInputBuffer->GetPoolReceiveQueue();

        lpBundleLoaderInputQueue->Append(*lpPoolOutputQueue);
    }
}
