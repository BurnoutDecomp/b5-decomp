#pragma once
// DirtySDK 5.5.3 cryptmd5.h (DecFIGS core/include/cryptmd5.h:98..:105). DirtySDK is C.

#include "types.hpp"

typedef struct CryptMD5T CryptMD5T;
struct CryptMD5T
{
    u8 strData[72];
    u32 uCount;
    u32 uRegs[4];
};

#ifdef __cplusplus
extern "C"
{
#endif
    void CryptMD5Init(CryptMD5T* pContext);
    void CryptMD5Update(CryptMD5T* pContext, const void* _pBuffer, s32 iLength);
    void CryptMD5Final(CryptMD5T* pContext, void* _pBuffer, s32 iLength);
#ifdef __cplusplus
}
#endif
