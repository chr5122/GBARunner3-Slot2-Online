#include "common.h"
#include <libtwl/spi/spiPmic.h>
#include <nds/arm7/touch.h>
#include "SystemIpcService.h"

static bool sTouchInited = false;

void SystemIpcService::HandleMessage(u32 data)
{
    switch (data & 0xF)
    {
        case SYSTEM_IPC_CMD_SET_TOP_BACKLIGHT:
        {
            pmic_setTopBacklightEnable((data >> 4) & 1);
            SendResponseMessage(0);
            break;
        }
        case SYSTEM_IPC_CMD_SET_BOTTOM_BACKLIGHT:
        {
            pmic_setBottomBacklightEnable((data >> 4) & 1);
            SendResponseMessage(0);
            break;
        }
        case SYSTEM_IPC_CMD_POLL_INPUT:
        {
            if (!sTouchInited)
            {
                touchInit();
                sTouchInited = true;
            }
            const u16 ext = *reinterpret_cast<const vu16*>(0x04000136u);
            u32 reply = 0;
            if ((ext & 1u) == 0)
                reply |= (1u << 17); // KEY_X
            if ((ext & 2u) == 0)
                reply |= (1u << 18); // KEY_Y
            if (touchPenDown())
            {
                touchPosition tp = {};
                touchReadXY(&tp);
                if (touchPenDown() && tp.px < 256 && tp.py < 192)
                {
                    reply |= (1u << 16) | ((u32)tp.py << 8) | (u32)tp.px;
                }
            }
            SendResponseMessage(reply);
            break;
        }
    }
}
