#include <nds.h>
#include <libtwl/rtos/rtosIrq.h>
#include <libtwl/mem/memVram.h>
#include <libtwl/mem/memExtern.h>
#include <libtwl/ipc/ipcFifo.h>
#include <libtwl/ipc/ipcSync.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include <string.h>
#include "gbarunner9_patch_bin.h"
#include "gbarunner9_save_bin.h"
#include "three.h"
#include "threeGlow.h"
#include "splashBg.h"
#include "runner.h"
#include "../../../core/common/IpcChannels.h"
#include "../../../core/common/FsIpcCommand.h"
#include "BootUi.h"

#define HANDSHAKE_PART0     0xA
#define HANDSHAKE_PART1     0xB
#define HANDSHAKE_PART2     0xC

typedef void (*gbarunner9_func_t)(int argc, char* argv[]);

static fs_ipc_cmd_t sDldiIpcCommand;

extern u8 _dldi_start[16 * 1024];

static void initIpc()
{
    // We cannot use ipc_initFifoSystem here, because it tries to initialize the
    // arm9 retrieve part as well, and assumes the rtos irq system is used.

    ipc_clearSendFifo();
    ipc_ackFifoError();
    ipc_disableRecvFifoNotEmptyIrq();
    ipc_disableSendFifoEmptyIrq();
    ipc_enableFifo();

    while (ipc_getArm7SyncBits() != HANDSHAKE_PART0);
    ipc_setArm9SyncBits(HANDSHAKE_PART0);
    while (ipc_getArm7SyncBits() != HANDSHAKE_PART1);
    ipc_setArm9SyncBits(HANDSHAKE_PART1);
    while (ipc_getArm7SyncBits() != HANDSHAKE_PART2);
    ipc_setArm9SyncBits(HANDSHAKE_PART2);

    // wait for the arm7 to finish its initialization
    while (ipc_getArm7SyncBits() != 7);
}

static bool tryInitDldi()
{
    *(vu16*)0x04000204 |= 0x800; // DS cartridge slot to arm7
    DC_FlushRange(_dldi_start, sizeof(_dldi_start));
    sDldiIpcCommand.cmd = FS_IPC_CMD_DLDI_SETUP;
    sDldiIpcCommand.buffer = _dldi_start;
    DC_FlushRange(&sDldiIpcCommand, sizeof(sDldiIpcCommand));
    ipc_sendWordDirect(((((u32)&sDldiIpcCommand) >> 2) << IPC_FIFO_MSG_CHANNEL_BITS) | IPC_CHANNEL_FS);
    while (ipc_isRecvFifoEmpty());
    return ipc_recvWordDirect();
}

static void loadSplashScreen()
{
    mem_setVramEMapping(MEM_VRAM_E_MAIN_BG_00000);
    mem_setVramFMapping(MEM_VRAM_FG_MAIN_OBJ_00000);
    mem_setVramGMapping(MEM_VRAM_FG_MAIN_OBJ_04000);

    dmaCopy(splashBgTiles, (void*)0x06000000, splashBgTilesLen);
    dmaCopy(splashBgMap, (void*)0x06001000, splashBgMapLen);
    dmaCopy(splashBgPal, (void*)0x05000000, splashBgPalLen);
    dmaCopy(threeGlowTiles, (void*)0x06004000, threeGlowTilesLen);
    dmaCopy(threeGlowMap, (void*)0x06001800, threeGlowMapLen);
    dmaCopy(threeGlowPal, (void*)0x05000020, threeGlowPalLen);
    dmaCopy(threeTiles, (void*)0x06400000, threeTilesLen);
    dmaCopy(runnerTiles, (void*)(0x06400000 + threeTilesLen), runnerTilesLen);
    dmaCopy(threePal, (void*)0x05000200, threePalLen);
    dmaCopy(runnerPal, (void*)0x05000220, runnerPalLen);
}

static Slot2CartInfo probeSlot2GbaCart()
{
    Slot2CartInfo info = {};
    // DSi / 3DS have no physical Slot-2 GBA cartridge slot.
    if (isDSiMode())
        return info;

    u16 savedExmemcnt = REG_EXMEMCNT;
    mem_setGbaCartridgeRamWait(EXMEMCNT_SLOT2_RAM_WAIT_10);
    mem_setGbaCartridgeRomWaits(EXMEMCNT_SLOT2_ROM_WAIT1_10, EXMEMCNT_SLOT2_ROM_WAIT2_6);
    mem_setGbaCartridgePhi(EXMEMCNT_SLOT2_PHI_LOW);
    mem_setGbaCartridgeCpu(EXMEMCNT_SLOT2_CPU_ARM9);

    // Use 32-bit reads (GBA bus is 16-bit). 0xA0..0xAB = title, 0xAC..0xAF = gameCode, 0xB2 = 0x96.
    u32 wA0 = *(const volatile u32*)0x080000A0u;
    u32 wA4 = *(const volatile u32*)0x080000A4u;
    u32 wA8 = *(const volatile u32*)0x080000A8u;
    u32 wordAC = *(const volatile u32*)0x080000ACu;
    u32 wordB0 = *(const volatile u32*)0x080000B0u;
    u32 wordBC = *(const volatile u32*)0x080000BCu;
    REG_EXMEMCNT = savedExmemcnt;

    if (wordAC == 0xFFFFFFFFu || wordAC == 0x00000000u)
        return info;
    u8 fixed96 = (u8)((wordB0 >> 16) & 0xFFu);
    if (fixed96 != 0x96u)
        return info;

    info.present = true;
    u32 tWords[3] = { wA0, wA4, wA8 };
    for (int i = 0; i < 12; ++i)
    {
        char c = (char)((tWords[i >> 2] >> ((i & 3) * 8)) & 0xFFu);
        info.title[i] = (c >= 0x20 && c <= 0x7E) ? c : '\0';
        if (info.title[i] == '\0')
            break;
    }
    info.title[12] = '\0';
    for (int i = 0; i < 4; ++i)
    {
        char c = (char)((wordAC >> (i * 8)) & 0xFFu);
        info.gameCode[i] = (c >= 0x20 && c <= 0x7E) ? c : '?';
    }
    info.gameCode[4] = '\0';
    info.version = (u8)(wordBC & 0xFFu);
    constexpr char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < 4; ++i)
    {
        const char c = info.gameCode[i];
        info.id[i] = ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) ? c : '_';
    }
    info.id[4] = hex[info.version >> 4];
    info.id[5] = hex[info.version & 15];
    return info;
}

static bool shouldUseDsiSd(int argc, char* argv[])
{
    if (!isDSiMode())
        return false;
    if (argc > 0 && argv && argv[0] &&
        argv[0][0] == 'f' && argv[0][1] == 'a' && argv[0][2] == 't' && argv[0][3] == ':')
        return false;
    return true;
}

int main(int argc, char* argv[])
{
    REG_IME = 0;
    rtos_disableIrqMask(~0u);
    rtos_ackIrqMask(~0u);

    initIpc();
    tryInitDldi();

    // Dual-core routing (v1.6):
    //   1. Launched with a .gba argument (argc > 1, e.g. TWiLight Menu++) -> Save core directly.
    //   2. Launched directly (.nds, argc <= 1):
    //      - Valid GBA cart in Slot-2 -> Dual-option menu:
    //          [A] Boot Slot-2 Cart (Patch core)
    //          [B] Pick SD ROM (Save core, auto Slot-2 save for matching GameID)
    //      - No Slot-2 GBA cart -> SD .gba/.agb ROM Picker -> Save core.
    bool usePatchCore = false;
    char pickedRomPath[512] = {};
    const char* finalArg0 = (argc > 0 && argv && argv[0]) ? argv[0] : "GBARunner3.nds";
    const char* finalArg1 = nullptr;

    if (argc > 1 && argv && argv[1] && argv[1][0] != '\0')
    {
        bootUiCheckBiosOrHalt(shouldUseDsiSd(argc, argv));
        usePatchCore = false;
        finalArg1 = argv[1];
    }
    else
    {
        Slot2CartInfo cart = probeSlot2GbaCart();
        BootChoice choice = bootUiRunLauncher(
            cart,
            shouldUseDsiSd(argc, argv),
            pickedRomPath,
            sizeof(pickedRomPath));
        if (choice == BootChoice::PatchSlot2Cart)
        {
            usePatchCore = true;
        }
        else
        {
            usePatchCore = false;
            finalArg1 = pickedRomPath;
        }
    }

    mem_setVramAMapping(MEM_VRAM_AB_LCDC);
    mem_setVramBMapping(MEM_VRAM_AB_LCDC);
    mem_setVramHMapping(MEM_VRAM_H_LCDC);
    mem_setVramIMapping(MEM_VRAM_I_LCDC);

    loadSplashScreen();

    const uint8_t* coreBin  = usePatchCore ? gbarunner9_patch_bin      : gbarunner9_save_bin;
    const size_t   coreSize = usePatchCore ? gbarunner9_patch_bin_size : gbarunner9_save_bin_size;

    // Relocate argv into 0x02000000..0x020007FF (unused .secure area inside GBA
    // EWRAM, strictly below gbarunner9's 0x02040000 .ewram/.ewram.bss).
    int safeArgc = 0;
    char** safeArgv = nullptr;
    {
        auto* args = reinterpret_cast<BootArguments*>(kBootArgsAddress);
        char** dstArgv = args->argv;
        args->magic = kBootArgsMagic;
        bootUiGetNetwork(args->wifi);
        char* dstStr = reinterpret_cast<char*>(args + 1);
        char* dstEnd = reinterpret_cast<char*>(kBootArgsAddress + kBootArgsBytes);
        // Preserve the complete ROM path. A truncated path could select another save.
        const size_t pathBytes = finalArg1 ? strlen(finalArg1) + 1 : 0;
        if (pathBytes >= static_cast<size_t>(dstEnd - dstStr))
            return 1;
        dstArgv[0] = dstStr;
        while (*finalArg0 && dstStr < dstEnd - pathBytes - 1)
            *dstStr++ = *finalArg0++;
        *dstStr++ = 0;
        int count = finalArg1 ? 2 : 1;
        if (finalArg1)
        {
            dstArgv[1] = dstStr;
            memcpy(dstStr, finalArg1, pathBytes);
        }
        dstArgv[count] = nullptr;
        safeArgc = count;
        safeArgv = dstArgv;
    }

    DC_FlushAll();
    DC_InvalidateAll();
    IC_InvalidateAll();
    dmaCopyHalfWords(3, coreBin, (void*)0x06800000, coreSize);

    ((gbarunner9_func_t)0x06800000)(safeArgc, safeArgv);

    return 0;
}
