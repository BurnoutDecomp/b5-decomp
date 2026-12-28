// rw::core::filesys::DirectoryEntry::OpenDirectory: the start of a directory search.
//
// ARTIST's linker dropped the class (nothing calls it), but the filesys object is built without string pooling, so the
// function's literals are still in the object's .rdata, in the order the function names them: "." 0x82181158, "*" 0x8218115C,
// "%s/%s" 0x82181160, "%s/%s/%s" 0x82181168, "%s/%s" 0x82181174, "/" 0x8218117C. They stand between kTimeoutNone (0x82181154)
// and Device::GetInstance's own "/" (0x82181180), which Stream::parsechunks and Manager::Init address across them.
// The body is the internal PS3 build's (0xE4AB0C). That build passes an empty path through strcmp(path, ""); ARTIST has no ""
// among the literals, so the first character is tested here. File name, member names and local names are ours.
#include "SDKs/EATech/rwcore/filesys/device.h"
#include <cstdio>    // sprintf
#include <cstring>   // strcat, strchr, strcpy, strlen, strncpy, strrchr

namespace rw
{
    namespace core
    {
        namespace filesys
        {
            class DirectoryEntry
            {
            public:
                void OpenDirectory(const char* lpcPath, const char* lpcPattern);

            private:
                bool                   mbFirst;         // +0x000
                DeviceDriver*          mpDriver;        // +0x004
                void*                  mpFind;          // +0x008
                char                   macPath[256];    // +0x00C  the searched directory, with its closing separator
                DeviceDriver::FindData mFindData;       // +0x110
            };

            void DirectoryEntry::OpenDirectory(const char* lpcPath, const char* lpcPattern)
            {
                char lacPath[256];

                if (mpFind)
                {
                    mpDriver->FindEnd(mpFind);
                    mpDriver = 0;
                    mpFind = 0;
                }

                if (lpcPath == 0 || *lpcPath == '\0')
                    lpcPath = ".";
                else if (lpcPath[0] == '.' && (lpcPath[1] == '/' || lpcPath[1] == '\\'))
                    lpcPath += 2;

                Device* lpDevice = Device::GetInstance(lpcPath, 0);
                if (lpcPattern == 0)
                    lpcPattern = "*";

                if (Manager::GetInstance()->mpDefaultDevice == lpDevice)
                {
                    // No scheme in the path: try each search location in turn.
                    for (u32 luLocation = 0; luLocation < Manager::GetInstance()->muMaxSearchPaths && mpFind == 0; ++luLocation)
                    {
                        const SearchPathEntry& lrEntry = Manager::GetInstance()->mpSearchPathTable[luLocation];
                        if (*lrEntry.mpPath == '\0')
                            return;

                        lpDevice = lrEntry.mpDevice;
                        if (*lpcPath)
                        {
                            if (*lpcPath == '/' || *lpcPath == '\\')
                            {
                                ::strcpy(lacPath, lrEntry.mpPath);
                                ::sprintf(::strchr(lacPath, ':') + 1, "%s/%s", lpcPath, lpcPattern);
                            }
                            else
                            {
                                ::sprintf(lacPath, "%s/%s/%s", lrEntry.mpPath, lpcPath, lpcPattern);
                            }
                        }
                        else
                        {
                            ::sprintf(lacPath, "%s/%s", lrEntry.mpPath, lpcPattern);
                        }
                        mpFind = lpDevice->GetDriver()->FindBegin(lacPath, &mFindData);
                    }
                }
                else
                {
                    ::strcpy(lacPath, lpcPath);
                    const char lcLast = lacPath[::strlen(lacPath) - 1];
                    if (lcLast != '/' && lcLast != '\\')
                        ::strcat(lacPath, "/");
                    ::strcat(lacPath, lpcPattern);
                    mpFind = lpDevice->GetDriver()->FindBegin(lacPath, &mFindData);
                }

                if (mpFind)
                {
                    mbFirst = true;
                    mpDriver = lpDevice->GetDriver();

                    // Keep the directory part: everything up to the last separator of either kind.
                    char* lpSlash = ::strrchr(lacPath, '/');
                    char* lpBackslash = ::strrchr(lacPath, '\\');
                    if (lpSlash == 0 || lpBackslash > lpSlash)
                        lpSlash = lpBackslash;
                    ::strncpy(macPath, lacPath, lpSlash - lacPath + 1);
                    macPath[lpSlash - lacPath + 1] = '\0';
                }
            }
        }
    }
}
