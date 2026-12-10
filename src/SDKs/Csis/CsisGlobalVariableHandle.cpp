#include "SDKs/Csis/CsisGlobalVariableHandle.h"
#include "SDKs/Csis/CsisDefinition.h"
namespace Csis
{
Result GlobalVariableHandle::SetFast(const InterfaceId* pId)
{
    return SetHandle<GlobalVariableHandle, const InterfaceId, CsisDef::GlobalVariableDesc>(this, pId, 0, &SystemContent::pGlobalVariableDesc, &SystemContent::numGlobalVariables);
}
}
