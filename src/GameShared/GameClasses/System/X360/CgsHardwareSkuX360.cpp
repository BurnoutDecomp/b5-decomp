#include "GameShared/GameClasses/System/CgsHardwareSku.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <xtl.h>

namespace CgsSystem
{
    // ARTIST 828D6F80. Resolve the disc SKU once from the console region and stream headers. X360-only: no DWARF entry.
    // XGetGameRegion is called once (0x828D6FBC) and tested in a compare chain (0x2FF, 0x201, 0x2FE: 0x828D6FC0..0x828D6FD4;
    // 0xFF: 0x828D6FD8; 0x1F8, 0x104, 0x3FF: 0x828D7010..0x828D7024), every arm prints its own message under the
    // global filter bit (0x828D6FE4, 0x828D703C, 0x828D7070, 0x828D70B0) and the shared tail stores the sku and the
    // set flag (0x828D7100..0x828D7110) and returns the register value.
    const CgsLanguage::ESku HardwareSku::GetSku()
    {
        static bool sbSkuSet = false;
        static CgsLanguage::ESku seSku = CgsLanguage::E_SKU_DEFAULT;
        if (sbSkuSet == true)
            return seSku;

        CgsLanguage::ESku leSku;
        const DWORD ldwRegion = XGetGameRegion();
        if (ldwRegion == 0x2FF || ldwRegion == 0x201 || ldwRegion == 0x2FE)
        {
            if (GetFileAttributesA("D:\\SOUND\\STREAMS\\STREAMHEADERS_FR.BUNDLE") != static_cast<DWORD>(-1))
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "***** SKU: EURO 1 (FIGS)\n";
                leSku = CgsLanguage::E_SKU_EURO_2;
            }
            else
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "***** SKU: EURO 2 (UK PAL ENG)\n";
                leSku = CgsLanguage::E_SKU_EURO_1;
            }
        }
        else if (ldwRegion == 0xFF)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "***** SKU: US\n";
            leSku = CgsLanguage::E_SKU_US;
        }
        else if (ldwRegion == 0x1F8 || ldwRegion == 0x104 || ldwRegion == 0x3FF)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "***** SKU: ROA\n";
            leSku = CgsLanguage::E_SKU_ROA;
        }
        else if (GetFileAttributesA("D:\\SOUND\\STREAMS\\STREAMHEADERS_JP.BUNDLE") != static_cast<DWORD>(-1))
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "***** SKU: JAPAN\n";
            leSku = CgsLanguage::E_SKU_JAPAN;
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "***** SKU: ROA\n";
            leSku = CgsLanguage::E_SKU_ROA;
        }
        seSku = leSku;
        sbSkuSet = true;
        return seSku;
    }
}
