// The rw::physics unit that holds the bodies and the simulation (ARTIST 0x82BC24F8..0x82BC4090). BatchIntegrator (0x82BC2FC8) keeps
// the body in r3 over its call of DynamicUpdate, which the compiler only does when it has seen DynamicUpdate's body. The jacobians
// are another unit: SpyJointJacobians saves its registers over GetMatIBT (0x82BC25C4). The file name is ours; no build has it.
// Each member also compiles on its own.
#include "../../../../../src/vendor/renderware/physics/RigidBody.cpp"
#include "Simulation.cpp"
