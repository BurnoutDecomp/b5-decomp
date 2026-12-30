#pragma once

#include <stdlib.h>

// The slice of LibTomCrypt linked into the MassiveAd client: MD5 plus the misc helpers it
// pulls in. Built with LTC_SMALL_CODE (table-driven MD5 rounds) and LTC_CLEAN_STACK.

typedef unsigned int       ulong32;
typedef unsigned long long ulong64;

// The library asks for the compiler's own rotates itself, as its public header does for Microsoft's compiler: the advertising client is
// built with /Oi-, and _md5_compress has rotlw at 0x82BDCD84.
#pragma intrinsic(_lrotr, _lrotl)
#define ROLc(x, n) _lrotl(x, n)

enum
{
    CRYPT_OK          = 0,
    CRYPT_NOP         = 2,
    CRYPT_INVALID_ARG = 16
};

struct md5_state
{
    ulong64       length;   // +0x00 message length in bits
    ulong32       state[4]; // +0x08
    ulong32       curlen;   // +0x18
    unsigned char buf[64];  // +0x1C
};

// LibTomCrypt's hash_state is the union of every hash it was built with; its size is the largest
// member's. ARTIST's CalculateMD5Hash 0x82BD7A70 reserves 0x70 bytes more stack than the md5-only
// union (frame 0x160 against 0xF0), the 208-byte sha512_state's excess over md5_state's 96.
struct sha512_state
{
    ulong64       length;    // +0x00
    ulong64       state[8];  // +0x08
    ulong32       curlen;    // +0x48
    unsigned char buf[128];  // +0x4C
};

typedef union Hash_state
{
    struct sha512_state sha512;
    struct md5_state    md5;
} hash_state;

// The descriptor each hash of the library exports. ARTIST holds MD5's at 0x821878B8..0x8218791C.
struct _hash_descriptor
{
    const char*   name;      // +0x00
    unsigned char ID;        // +0x04
    unsigned long hashsize;  // +0x08
    unsigned long blocksize; // +0x0C
    unsigned char DER[64];   // +0x10
    unsigned long DERlen;    // +0x50
    void (*init)(hash_state* md);                                                 // +0x54
    int (*process)(hash_state* md, const unsigned char* in, unsigned long inlen); // +0x58
    int (*done)(hash_state* md, unsigned char* hash);                             // +0x5C
    int (*test)();                                                                // +0x60
};

extern "C"
{
extern const struct _hash_descriptor md5_desc;

void crypt_argchk(const char* v, const char* s, int d);
void zeromem(void* dst, unsigned long len);
void burn_stack(unsigned long len);

void md5_init(hash_state* md);
int md5_process(hash_state* md, const unsigned char* in, unsigned long inlen);
int md5_done(hash_state* md, unsigned char* hash);
int md5_test();
}
