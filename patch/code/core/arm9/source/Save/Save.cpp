#include "common.h"
#include <libtwl/ipc/ipcFifo.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include <string.h>
#include "Fat/ff.h"
#include "Core/Environment.h"
#include "MemFastSearch.h"
#include "SaveSwi.h"
#include "SaveTypeInfo.h"
#include "VirtualMachine/VMNestedIrq.h"
#include "MemoryEmulator/RomDefs.h"
#include "SdCache/SdCache.h"
#include "IpcChannels.h"
#include "GbaSaveIpcCommand.h"
#include <nds/bios.h>
#include <nds/memory.h>
#include "Save.h"
#include "SaveSlot2.h"
#include <libtwl/mem/memExtern.h>
#include "mini-printf.h"

#define DEFAULT_SAVE_SIZE   (32 * 1024)

[[gnu::section(".ewram.bss")]]
u8 gSaveData[SAVE_DATA_SIZE] alignas(32);

[[gnu::section(".ewram.bss"), gnu::aligned(32)]]
gba_save_shared_t gGbaSaveShared;

// In EWRAM BSS: the default .bss (vrama) is full and has no headroom.
[[gnu::section(".ewram.bss")]]
static u32 sSkipSaveCheckInstruction;

// Slot2 GBA cart save support
// temporarily
extern FIL gFile;
extern bool gSlot2Active;
extern u32 gSlot2RomSize;

#ifdef GBAR3_HICODE_CACHE_MAPPING

static u32* searchHiCode(const u32* signature, u32 romStart, u32 romEnd)
{
    // todo: this doesn't work if the function lies on a cache block boundary
    for (u32 i = romStart; i < romEnd; i += SDC_BLOCK_SIZE)
    {
        const void* block = sdc_getRomBlock(i);
        u32* function = (u32*)mem_fastSearch16((const u32*)block, SDC_BLOCK_SIZE, signature);
        if (function)
        {
            return (u32*)sdc_loadRomBlockForPatching(i + (u32)function - (u32)block);
        }
    }

    return nullptr;
}

#endif

[[gnu::section(".ewram")]]
bool sav_tryPatchFunction(const u32* signature, u32 saveSwiNumber, void* patchFunction)
{
    u32* function = (u32*)mem_fastSearch16((const u32*)ROM_LINEAR_DS_ADDRESS, ROM_LINEAR_SIZE, signature);
#ifdef GBAR3_HICODE_CACHE_MAPPING
    if (!function && ROM_LINEAR_GBA_ADDRESS > 0x08000000)
    {
        function = searchHiCode(signature, 0x08000000, ROM_LINEAR_GBA_ADDRESS);
    }
    if (!function)
    {
        u32 romSize = gSlot2Active ? gSlot2RomSize : (u32)f_size(&gFile);
        function = searchHiCode(signature, ROM_LINEAR_END_GBA_ADDRESS, 0x08000000 + romSize);
    }
#endif
    if (!function)
    {
        return false;
    }

    sav_swiTable[saveSwiNumber] = patchFunction;
    *(u16*)function = SAVE_THUMB_SWI(saveSwiNumber);
    return true;
}

[[gnu::section(".ewram")]]
void sav_initializeSave(const SaveTypeInfo* saveTypeInfo, const char* savePath)
{
    (void)savePath;
    u32 saveSize = saveTypeInfo ? saveTypeInfo->size : DEFAULT_SAVE_SIZE;
    memset(gSaveData, SAVE_DATA_FILL, SAVE_DATA_SIZE);
    if (Environment::IsIsNitroEmulator())
    {
        memset((void*)ISNITRO_SAVE_BUFFER, SAVE_DATA_FILL, ISNITRO_SAVE_BUFFER_SIZE);
    }

    slot2InitializeSave(saveTypeInfo, saveSize);

    gGbaSaveShared.saveState = GBA_SAVE_STATE_CLEAN;
    sSkipSaveCheckInstruction = emu_vblankIrqSkipSaveCheckInstruction;
    if (!saveTypeInfo || (saveTypeInfo->type & SAVE_TYPE_SRAM))
    {
        gGbaSaveShared.saveData = gSaveData;
        gGbaSaveShared.saveDataSize = saveSize;
    }
    else
    {
        gGbaSaveShared.saveData = nullptr;
        gGbaSaveShared.saveDataSize = 0;
    }

    ipc_sendWordDirect(
        ((((u32)&gGbaSaveShared) >> 5) << (IPC_FIFO_MSG_CHANNEL_BITS + 3)) |
        (GBA_SAVE_IPC_CMD_SETUP << IPC_FIFO_MSG_CHANNEL_BITS) |
        IPC_CHANNEL_GBA_SAVE);
    while (ipc_isRecvFifoEmpty());
    ipc_recvWordDirect();
}

extern "C" [[gnu::section(".ewram")]] bool sav_readSaveBlockFromFile(u32 saveAddress, u8* dst, u32 size)
{
    if (size == 0)
        return true;

    vm_enableNestedIrqs();
    if (Environment::IsIsNitroEmulator())
    {
        for (u32 i = 0; i < size; ++i)
            dst[i] = ISNITRO_SAVE_BUFFER[saveAddress + i];
    }
    else
    {
        memcpy(dst, gSaveData + saveAddress, size);
    }
    vm_disableNestedIrqs();
    return true;
}

extern "C" [[gnu::section(".ewram")]] u8 sav_readSaveByteFromFile(u32 saveAddress)
{
    vm_enableNestedIrqs();
    u8 saveByte = Environment::IsIsNitroEmulator()
        ? ISNITRO_SAVE_BUFFER[saveAddress]
        : gSaveData[saveAddress];
    vm_disableNestedIrqs();
    return saveByte;
}

extern "C" [[gnu::section(".ewram")]] void sav_writeSaveByteToFile(u32 saveAddress, u8 data)
{
    vm_enableNestedIrqs();
    if (Environment::IsIsNitroEmulator())
        ISNITRO_SAVE_BUFFER[saveAddress] = data;
    else
        gSaveData[saveAddress] = data;
    vm_disableNestedIrqs();
}

extern "C" [[gnu::section(".ewram")]] void sav_flushSaveFile(void)
{
}

extern "C" [[gnu::section(".ewram")]] void sav_writeSaveToFile(void)
{
    if (gGbaSaveShared.saveDataSize != 0 && !Environment::IsIsNitroEmulator())
    {
        // Patch core is strictly Slot-2 cartridge save mode.
        sav_syncSlot2Save();
    }

    gGbaSaveShared.saveState = GBA_SAVE_STATE_CLEAN;
    emu_vblankIrqSkipSaveCheckInstruction = sSkipSaveCheckInstruction;
}

