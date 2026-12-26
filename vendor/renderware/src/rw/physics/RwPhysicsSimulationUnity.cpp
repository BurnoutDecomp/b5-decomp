// The rw::physics unit (ARTIST 0x82BC0FA8..0x82BC6C7C): bodies, simulation, jacobian builders and solver pipelines name one run of
// constants (0x821815B0..0x821817EF). BatchIntegrator (0x82BC2FC8) keeps the body in r3 over its call of DynamicUpdate, so
// DynamicUpdate's body stands before it. The file name is ours; no build has it. Each member also compiles on its own.
#include "../../../../../src/vendor/renderware/physics/RigidBody.cpp"
#include "Simulation.cpp"
#include "../../../../../src/vendor/renderware/physics/Jacobian.cpp"
#include "../../../../../src/vendor/renderware/physics/JointJacobian_Build.cpp"
#include "../../../../../src/vendor/renderware/physics/DriveJacobian_Build.cpp"
