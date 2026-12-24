#include "SDKs/Packages/MassiveAd/MassiveAdClient3Request.h"

// xmassiveadclient.lib massiveplatform.obj, lines 63-78: empty on this big-endian build
// (ARTIST folds every copy into the bare blr at 0x82AD5078).

float htonf(float fValue)
{
    return fValue;
}

float ntohf(float fValue)
{
    return fValue;
}

unsigned long long htonll(unsigned long long nValue)
{
    return nValue;
}

unsigned long long ntohll(unsigned long long nValue)
{
    return nValue;
}
