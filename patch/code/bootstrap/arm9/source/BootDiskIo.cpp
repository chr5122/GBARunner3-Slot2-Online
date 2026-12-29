#include <nds.h>
#include <libtwl/ipc/ipcFifo.h>
#include <libtwl/ipc/ipcSync.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include <string.h>
#include "../../../core/common/IpcChannels.h"
#include "../../../core/common/FsIpcCommand.h"
#include "fat/ff.h"
#include "fat/diskio.h"

alignas(32) static fs_ipc_cmd_t sBootFsCmd;
alignas(32) static u8 sBootSectorBuf[512];

static void waitArm7FsDone(u32 expectedBits)
{
    while (ipc_getArm7SyncBits() != expectedBits)
    {
    }
}

static bool bootFsReadSector(u32 ipcCmd, u8* dst, DWORD sector)
{
    DC_InvalidateRange(sBootSectorBuf, 512);
    sBootFsCmd.cmd = ipcCmd;
    sBootFsCmd.buffer = sBootSectorBuf;
    sBootFsCmd.sector = sector;
    sBootFsCmd.count = 1;
    sBootFsCmd.readResult = FS_READ_PENDING;
    DC_FlushRange(&sBootFsCmd, sizeof(sBootFsCmd));
    u32 nextBits = (ipc_getArm7SyncBits() + 1) & 0xFu;
    ipc_setArm9SyncBits(nextBits);
    ipc_sendWordDirect(((((u32)&sBootFsCmd) >> 2) << IPC_FIFO_MSG_CHANNEL_BITS) | IPC_CHANNEL_FS);
    waitArm7FsDone(nextBits);
    DC_InvalidateRange(&sBootFsCmd, sizeof(sBootFsCmd));
    if (sBootFsCmd.readResult != FS_READ_OK)
        return false;
    memcpy(dst, sBootSectorBuf, 512);
    return true;
}

static bool bootFsWriteSector(u32 ipcCmd, const u8* src, DWORD sector)
{
    memcpy(sBootSectorBuf, src, 512);
    DC_FlushRange(sBootSectorBuf, 512);
    sBootFsCmd.cmd = ipcCmd;
    sBootFsCmd.buffer = sBootSectorBuf;
    sBootFsCmd.sector = sector;
    sBootFsCmd.count = 1;
    sBootFsCmd.readResult = FS_READ_PENDING;
    DC_FlushRange(&sBootFsCmd, sizeof(sBootFsCmd));
    u32 nextBits = (ipc_getArm7SyncBits() + 1) & 0xFu;
    ipc_setArm9SyncBits(nextBits);
    ipc_sendWordDirect(((((u32)&sBootFsCmd) >> 2) << IPC_FIFO_MSG_CHANNEL_BITS) | IPC_CHANNEL_FS);
    waitArm7FsDone(nextBits);
    DC_InvalidateRange(&sBootFsCmd, sizeof(sBootFsCmd));
    return sBootFsCmd.readResult == FS_READ_OK;
}

extern "C" DSTATUS disk_status(BYTE pdrv)
{
    return (pdrv == DEV_FAT || pdrv == DEV_SD) ? 0 : STA_NOINIT;
}

extern "C" DSTATUS disk_initialize(BYTE pdrv)
{
    return (pdrv == DEV_FAT || pdrv == DEV_SD) ? 0 : STA_NOINIT;
}

extern "C" DRESULT disk_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count)
{
    u32 ipcCmd;
    if (pdrv == DEV_FAT)
        ipcCmd = FS_IPC_CMD_DLDI_READ_SECTORS;
    else if (pdrv == DEV_SD)
        ipcCmd = FS_IPC_CMD_DSI_SD_READ_SECTORS;
    else
        return RES_PARERR;

    for (UINT i = 0; i < count; ++i)
    {
        if (!bootFsReadSector(ipcCmd, buff + i * 512, sector + i))
            return RES_ERROR;
    }
    return RES_OK;
}

extern "C" DRESULT disk_write(BYTE pdrv, const BYTE* buff, DWORD sector, UINT count)
{
    u32 ipcCmd;
    if (pdrv == DEV_FAT)
        ipcCmd = FS_IPC_CMD_DLDI_WRITE_SECTORS;
    else if (pdrv == DEV_SD)
        ipcCmd = FS_IPC_CMD_DSI_SD_WRITE_SECTORS;
    else
        return RES_PARERR;

    for (UINT i = 0; i < count; ++i)
    {
        if (!bootFsWriteSector(ipcCmd, buff + i * 512, sector + i))
            return RES_ERROR;
    }
    return RES_OK;
}

extern "C" DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void* buff)
{
    (void)pdrv;
    (void)cmd;
    (void)buff;
    return RES_OK;
}
