#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"

// BrnWorld::WorldEntityIO's four empty buffers (DWARF BrnWorldEntityModuleIO.h:156 / :170 / :184 /
// :198; BrnWorldEntityModuleIO.cpp:21..:39 Destruct, :119..:137 Construct): each body is the base
// IOBuffer step and nothing else. ARTIST ICF-folds them into the shared base-step bodies
// 0x822D8BA0 (Construct) and 0x822DC3D0 (Destruct, `b CgsModule::IOBuffer::Destruct`), the targets
// its CreateIOBuffer<T> / DestroyIOBuffer<T> instances call (OutputBuffer_PostScene: 0x827B6C70 /
// 0x827B6D40).

void BrnWorld::WorldEntityIO::InputBuffer_PostScene::Construct()
{
    CgsModule::IOBuffer::Construct();
}

void BrnWorld::WorldEntityIO::InputBuffer_PostScene::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

void BrnWorld::WorldEntityIO::OutputBuffer_PostScene::Construct()
{
    CgsModule::IOBuffer::Construct();
}

void BrnWorld::WorldEntityIO::OutputBuffer_PostScene::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

void BrnWorld::WorldEntityIO::InputBuffer_PrePhysics::Construct()
{
    CgsModule::IOBuffer::Construct();
}

void BrnWorld::WorldEntityIO::InputBuffer_PrePhysics::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

void BrnWorld::WorldEntityIO::OutputBuffer_PrePhysics::Construct()
{
    CgsModule::IOBuffer::Construct();
}

void BrnWorld::WorldEntityIO::OutputBuffer_PrePhysics::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}
