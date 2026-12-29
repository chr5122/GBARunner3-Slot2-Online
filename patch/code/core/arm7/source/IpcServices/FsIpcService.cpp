#include "common.h"
#include "../mmc/sdmmc.h"
#include <libtwl/ipc/ipcSync.h>
#include <string.h>
#include "dldi.h"
#include "FsIpcService.h"

void FsIpcService::Start()
{
    if (isDSiMode())
    {
        SDMMC_init(SDMMC_DEV_CARD);
    }
    ThreadIpcService::Start();
}

void FsIpcService::HandleMessage(u32 data)
{
    auto cmd = reinterpret_cast<fs_ipc_cmd_t*>(data << 2);
    bool ok = false;
    switch (cmd->cmd)
    {
        case FS_IPC_CMD_DLDI_SETUP:
            SetupDldi(cmd);
            return;
        case FS_IPC_CMD_DLDI_READ_SECTORS:
            ok = _DLDI_readSectors_ptr(cmd->sector, cmd->count, cmd->buffer);
            break;
        case FS_IPC_CMD_DLDI_WRITE_SECTORS:
            ok = _DLDI_writeSectors_ptr(cmd->sector, cmd->count, cmd->buffer);
            break;
        case FS_IPC_CMD_DSI_SD_READ_SECTORS:
        case FS_IPC_CMD_DSI_SD_WRITE_SECTORS:
            if (cmd->count != 0 && cmd->count <= 0xFFFF)
            {
                const u32 result = cmd->cmd == FS_IPC_CMD_DSI_SD_READ_SECTORS
                    ? SDMMC_readSectors(SDMMC_DEV_CARD, cmd->sector, cmd->buffer, cmd->count)
                    : SDMMC_writeSectors(SDMMC_DEV_CARD, cmd->sector, cmd->buffer, cmd->count);
                ok = result == SDMMC_ERR_NONE;
            }
            break;
        default:
            return;
    }
    // The launcher checks both read and write results before publishing a backup.
    cmd->readResult = ok ? FS_READ_OK : FS_READ_FAILED;
    asm volatile("" ::: "memory");
    ipc_setArm7SyncBits(ipc_getArm9SyncBits());
}

void FsIpcService::SetupDldi(const fs_ipc_cmd_t* cmd) const
{
    memcpy(_dldi_start, cmd->buffer, sizeof(_dldi_start));
    bool result = _DLDI_startup_ptr();
    SendResponseMessage(result);
}
