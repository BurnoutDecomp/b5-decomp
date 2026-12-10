#include "SDKs/Csis/CsisFunctionHandle.h"
#include "SDKs/Csis/CsisDefinition.h"
namespace Csis
{
Result FunctionHandle::SetFast(const InterfaceId* pId)
{
    return SetHandle<FunctionHandle, const InterfaceId, CsisDef::FunctionDesc>(this, pId, 0, &SystemContent::pFunctionDesc, &SystemContent::numFunctions);
}
}
