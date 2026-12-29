#include "CartBackup.h"
#include <libtwl/mem/memExtern.h>
#include <string.h>
#include "fat/ff.h"

namespace {
constexpr unsigned bankSize = 65536;
alignas(32) u8 snapshot[2 * bankSize];
alignas(32) u8 check[1024];
FIL file;
constexpr char dir[] = "/_gba/backups";

struct CartBus
{
    u16 old = REG_EXMEMCNT;
    CartBus()
    {
        mem_setGbaCartridgeRamWait(EXMEMCNT_SLOT2_RAM_WAIT_18);
        mem_setGbaCartridgeRomWaits(EXMEMCNT_SLOT2_ROM_WAIT1_10, EXMEMCNT_SLOT2_ROM_WAIT2_6);
        mem_setGbaCartridgePhi(EXMEMCNT_SLOT2_PHI_LOW);
        mem_setGbaCartridgeCpu(EXMEMCNT_SLOT2_CPU_ARM9);
    }
    ~CartBus() { REG_EXMEMCNT = old; }
};

bool sameCart(const Slot2CartInfo& cart)
{
    auto rom = reinterpret_cast<const volatile u32*>(0x080000A0);
    u32 words[8];
    for (unsigned i = 0; i < 8; ++i) words[i] = rom[i];
    const auto h = reinterpret_cast<const u8*>(words);
    u8 sum = 0x19;
    for (unsigned i = 0; i <= 0x1D; ++i) sum += h[i];
    return sum == 0 && h[18] == 0x96 && h[28] == cart.version &&
           !memcmp(h, cart.title, strlen(cart.title)) && !memcmp(h + 12, cart.gameCode, 4);
}

// Only used for confirmed original Gen III Flash 1M carts. This is the
// SDK bank-select sequence, never an erase, program or ID-mode command.
void selectBank(u8 index)
{
    auto flash = reinterpret_cast<volatile u8*>(0x0A000000);
    flash[0x5555] = 0xAA;
    flash[0x2AAA] = 0x55;
    flash[0x5555] = 0xB0;
    flash[0] = index;
}

bool readTwice(u8* dst, unsigned size)
{
    auto src = reinterpret_cast<const volatile u8*>(0x0A000000);
    for (unsigned i = 0; i < size; ++i) dst[i] = src[i];
    for (unsigned i = 0; i < size; ++i)
        if (dst[i] != src[i]) return false;
    return true;
}

bool hasGen3Section()
{
    for (unsigned off = 0; off < bankSize; off += 4096)
    {
        const u8* p = snapshot + off;
        if (p[4084] < 14 && !p[4085] && !memcmp(p + 4088, "\x25\x20\x01\x08", 4))
            return true;
    }
    return false;
}

BackupResult capture(const Slot2CartInfo& cart, unsigned size)
{
    CartBus bus;
    if (!sameCart(cart)) return BackupResult::WrongCart;
    if (!readTwice(snapshot, size > bankSize ? bankSize : size))
        return BackupResult::ReadError;
    if (size > bankSize)
    {
        // Refuse empty/unknown saves before issuing any bank command.
        if (!hasGen3Section() || !sameCart(cart) ||
            !memcmp(snapshot, snapshot + bankSize/2, bankSize/2))
            return BackupResult::Unsupported;
        selectBank(0);
        bool ok = readTwice(snapshot, bankSize) && hasGen3Section();
        if (ok)
        {
            selectBank(1);
            ok = readTwice(snapshot + bankSize, bankSize);
        }
        selectBank(0);
        if (!ok || !memcmp(snapshot, snapshot + bankSize, bankSize))
            return BackupResult::ReadError;
    }
    if (!sameCart(cart)) return BackupResult::WrongCart;
    for (unsigned i = 1; i < size; ++i)
        if (snapshot[i] != snapshot[0]) return BackupResult::Ok;
    return BackupResult::ReadError;
}

bool readBack(const char* path, unsigned size)
{
    if (f_open(&file, path, FA_READ) != FR_OK) return false;
    bool ok = f_size(&file) == size;
    for (unsigned off = 0; ok && off < size; off += sizeof(check))
    {
        UINT n = 0;
        ok = f_read(&file, check, sizeof(check), &n) == FR_OK &&
             n == sizeof(check) && !memcmp(check, snapshot + off, n);
    }
    return f_close(&file) == FR_OK && ok;
}
}

CartSave scanSaveTag(const Slot2CartInfo& cart)
{
    CartBus bus;
    if (!sameCart(cart)) return CartSave::Unknown;
    auto rom = reinterpret_cast<const volatile u32*>(0x08000000);
    for (unsigned i = 48; i + 4 <= 0x02000000 / 4; ++i)
    {
        const u32 first = rom[i];
        if (first != 0x53414C46 && first != 0x4D415253 && first != 0x52504545) continue;
        const u32 tag[4] = { first, rom[i+1], rom[i+2], rom[i+3] };
        const char* text = reinterpret_cast<const char*>(tag);
        if (!memcmp(text,"FLASH1M_V103",12) || !memcmp(text,"FLASH1M_V102",12))
            return CartSave::Flash128;
        if (!memcmp(text,"FLASH512_V1",11) || !memcmp(text,"FLASH_V1",8))
            return CartSave::Flash64;
        if (!memcmp(text,"SRAM_V1",7) || !memcmp(text,"SRAM_F_V1",9))
            return CartSave::Sram32;
        if (!memcmp(text,"EEPROM_V1",9)) return CartSave::Eeprom;
    }
    return CartSave::Unknown;
}

BackupResult backupCart(const Slot2CartInfo& cart, CartSave kind, char (&path)[48])
{
    const unsigned size = kind == CartSave::Flash128 ? 131072 :
                          kind == CartSave::Flash64 ? 65536 : kind == CartSave::Sram32 ? 32768 : 0;
    if (!size) return BackupResult::Unsupported;
    if (size == 131072 && (!isGen3Cart(cart) || scanSaveTag(cart) != kind))
        return BackupResult::Unsupported;
    const auto result = capture(cart, size);
    if (result != BackupResult::Ok) return result;

    FRESULT fr = f_mkdir(dir);
    if (fr != FR_OK && fr != FR_EXIST) return BackupResult::SdError;
    // Only publish a .sav after closing and comparing the entire SD file.
    strcpy(path, dir);
    strcat(path, "/");
    strcat(path, cart.id);
    strcat(path, "-000.sav");
    char* number = path + strlen(path) - 7;
    char tmp[48];
    for (int i = 1; ; ++i)
    {
        if (i > 999) return BackupResult::Full;
        number[0] = '0' + i/100;
        number[1] = '0' + i/10%10;
        number[2] = '0' + i%10;
        fr = f_stat(path, nullptr);
        if (fr == FR_OK) continue;
        if (fr != FR_NO_FILE) return BackupResult::SdError;
        strcpy(tmp, path);
        strcpy(tmp + strlen(tmp) - 3, "tmp");
        fr = f_open(&file, tmp, FA_CREATE_NEW | FA_WRITE);
        if (fr == FR_EXIST) continue;
        if (fr != FR_OK) return BackupResult::SdError;
        break;
    }
    UINT written = 0;
    bool ok = f_write(&file, snapshot, size, &written) == FR_OK && written == size && f_sync(&file) == FR_OK;
    ok = (f_close(&file) == FR_OK) && ok;
    if (!ok || !readBack(tmp, size))
    {
        f_unlink(tmp);
        return ok ? BackupResult::VerifyError : BackupResult::SdError;
    }
    if (f_rename(tmp, path) != FR_OK) return BackupResult::SdError;
    return BackupResult::Ok;
}
