#include "BootUi.h"
#include "../../../core/common/RfuMailbox.h"
#include "../../../core/common/BootWifi.h"
#include "CartBackup.h"
#include "../../../core/arm9/source/Application/Settings/Json/ArduinoJson.h"
#include <libtwl/mem/memVram.h>
#include <libtwl/ipc/ipcFifo.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include <string.h>
#include <strings.h>
#include "boot_font_bin.h"
#include "fat/ff.h"
#include "../../../core/common/WifiIni.h"
#include "../../../core/common/IpcChannels.h"
#include "../../../core/common/SystemIpcCommand.h"

namespace
{

constexpr int SCREEN_W = 256;
constexpr int SCREEN_H = 192;
// Mode 5, two indexed 256x256 pages per existing 128 KiB BG bank.
// Page 0 is the initial front. Only the hidden page is ever written.
constexpr unsigned PAGE_HALFWORDS = 256 * 256 / 2;
static u16* const MAIN_BANK = reinterpret_cast<u16*>(0x06000000);
static u16* const SUB_BANK  = reinterpret_cast<u16*>(0x06200000);
static u16* FB_MAIN = MAIN_BANK + PAGE_HALFWORDS;
static u16* FB_SUB  = SUB_BANK  + PAGE_HALFWORDS;
static bool mainPending, subPending;

constexpr u16 rgb15(int r, int g, int b)
{
    return (u16)(0x8000u | ((b & 31) << 10) | ((g & 31) << 5) | (r & 31));
}

// Index 0 is transparent. Keep the original RGB values, including the QR code.
enum : u16
{
    COL_CLEAR,
    COL_BG,
    COL_HEADER,
    COL_FOOTER,
    COL_CARD,
    COL_CARD_SEL,
    COL_CARD_DIM,
    COL_BORDER,
    COL_BORDER_DIM,
    COL_BORDER_SEL,
    COL_BORDER_GRN,
    COL_PILL_ON,
    COL_PILL_BLUE,
    COL_PILL_RED,
    COL_PILL_OFF,
    COL_ROOM_BG,
    COL_TEXT,
    COL_MUTED,
    COL_DIM,
    COL_ACCENT,
    COL_DIR,
    COL_GREEN,
    COL_ERR,
    COL_QR_WHITE,
    COL_QR_BLACK,
    COL_FIRE,
    COL_FIRE_BG,
    COL_LEAF,
    COL_LEAF_BG,
    COL_RUBY,
    COL_RUBY_BG,
    COL_SAPP,
    COL_SAPP_BG,
    COL_EMER,
    COL_EMER_BG,
    COLOR_COUNT
};

constexpr u16 palette[] = {
    0,
    rgb15(3, 4, 6),     // COL_BG
    rgb15(5, 9, 15),    // COL_HEADER
    rgb15(4, 6, 10),    // COL_FOOTER
    rgb15(5, 7, 11),    // COL_CARD
    rgb15(7, 14, 22),   // COL_CARD_SEL
    rgb15(4, 5, 8),     // COL_CARD_DIM
    rgb15(10, 14, 20),  // COL_BORDER
    rgb15(7, 9, 13),    // COL_BORDER_DIM
    rgb15(14, 24, 31),  // COL_BORDER_SEL
    rgb15(10, 24, 14),  // COL_BORDER_GRN
    rgb15(6, 16, 10),   // COL_PILL_ON
    rgb15(6, 13, 21),   // COL_PILL_BLUE
    rgb15(18, 6, 7),    // COL_PILL_RED
    rgb15(6, 8, 12),    // COL_PILL_OFF
    rgb15(4, 10, 7),    // COL_ROOM_BG
    rgb15(30, 30, 31),  // COL_TEXT
    rgb15(18, 20, 23),  // COL_MUTED
    rgb15(11, 13, 16),  // COL_DIM
    rgb15(14, 26, 31),  // COL_ACCENT
    rgb15(31, 25, 10),  // COL_DIR
    rgb15(12, 28, 16),  // COL_GREEN
    rgb15(31, 12, 12),  // COL_ERR
    rgb15(31,31,31),    // COL_QR_WHITE
    rgb15(0,0,0),       // COL_QR_BLACK
    rgb15(31,15,10),    // COL_FIRE
    rgb15(14,5,5),      // COL_FIRE_BG
    rgb15(18,29,10),    // COL_LEAF
    rgb15(5,12,6),      // COL_LEAF_BG
    rgb15(31,11,16),    // COL_RUBY
    rgb15(13,4,8),      // COL_RUBY_BG
    rgb15(11,21,31),    // COL_SAPP
    rgb15(4,8,17),      // COL_SAPP_BG
    rgb15(7,28,21),     // COL_EMER
    rgb15(3,12,11),     // COL_EMER_BG
};
static_assert(sizeof(palette)/sizeof(palette[0]) == COLOR_COUNT);
static_assert(COLOR_COUNT <= 256);
static u16 savedMain[COLOR_COUNT], savedSub[COLOR_COUNT];

constexpr u32 GBA_BIOS_SIZE  = 16u * 1024u;
constexpr u32 ROOM_MAX       = 999999u;
constexpr u32 ROOM_DEFAULT   = 1234u;

enum class UiLang : u8
{
    Zh = 0,
    En = 1
};

enum class PickerStatusErr : u8
{
    None = 0,
    PathTooLong
};

enum class BiosStatus : u8
{
    Ok,
    MountFailed,
    Missing,
    IsDir,
    BadSize,
    Unreadable
};

// Font binary layout:
// [0..3]  "BFNT"
// [4..7]  u32 cjkCount
// [8..]   asciiGlyphs: 95 * 12 bytes (6x12, 1 byte/row, bits 7..2)
//         cjkCodes:    cjkCount * 2 bytes (sorted u16)
//         cjkGlyphs:   cjkCount * 24 bytes (12x12, 12 x u16 LE, bits 15..4)
struct BootFont
{
    u32 cjkCount;
    const u8* asciiGlyphs;
    const u16* cjkCodes;
    const u8* cjkGlyphs;

    void init()
    {
        const u8* p = boot_font_bin;
        cjkCount = (u32)p[4] | ((u32)p[5] << 8) | ((u32)p[6] << 16) | ((u32)p[7] << 24);
        asciiGlyphs = p + 8;
        cjkCodes = reinterpret_cast<const u16*>(p + 8 + 95 * 12);
        cjkGlyphs = reinterpret_cast<const u8*>(cjkCodes + cjkCount);
    }

    int findCjk(u16 cp) const
    {
        int lo = 0;
        int hi = (int)cjkCount - 1;
        while (lo <= hi)
        {
            int mid = (lo + hi) >> 1;
            u16 v = cjkCodes[mid];
            if (v == cp)
                return mid;
            if (v < cp)
                lo = mid + 1;
            else
                hi = mid - 1;
        }
        return -1;
    }
};

enum class LinkUiMode : u8
{
    Local,
    Wifi
};

struct BottomSettings
{
    bool wifiIniPresent;
    LinkUiMode linkMode;
    u32 room;
    char ssid[36];
    char server[24];
    u16 port;
    bool screenTop;
};

struct Arm7Input
{
    bool xDown;
    bool yDown;
    bool penDown;
    int tx;
    int ty;
};

static BootFont sFont;
static FATFS sBootFatFs;
static bool sFatMounted = false;
static BiosStatus sBiosStatus = BiosStatus::MountFailed;
static UiLang sLang = UiLang::Zh;
static BottomSettings sSettings = { false, LinkUiMode::Local, ROOM_DEFAULT, {}, {}, 37373, true };
static bool sBottomFocused = false;
static int sBottomRow = 0; // 0=LinkMode, 1=SSID, 2=RoomID, 3=Screen, 4=Lobby
static bool sWifiSaveFailed = false;
static bool sScreenSaveFailed = false;

static inline bool isEn()
{
    return sLang == UiLang::En;
}

static inline const char* tr(const char* zh, const char* en)
{
    return isEn() ? en : zh;
}

static const char* biosErrorText(BiosStatus st)
{
    switch (st)
    {
        case BiosStatus::MountFailed:
            return tr("SD卡挂载失败，请检查烧录卡或SD卡", "SD mount failed. Check flashcart/SD");
        case BiosStatus::Missing:
            return tr("缺少 /_gba/bios.bin 请先放入GBA BIOS", "Missing /_gba/bios.bin (GBA BIOS)");
        case BiosStatus::IsDir:
            return tr("/_gba/bios.bin 是目录，请放16KB文件", "/_gba/bios.bin is a folder, not file");
        case BiosStatus::BadSize:
            return tr("/_gba/bios.bin 大小错误(需16384B)", "/_gba/bios.bin invalid size (!=16KB)");
        case BiosStatus::Unreadable:
            return tr("/_gba/bios.bin 读取失败，请检查SD卡", "/_gba/bios.bin read failed, check SD");
        default:
            return nullptr;
    }
}

static const char* pickerStatusErrText(PickerStatusErr err)
{
    switch (err)
    {
        case PickerStatusErr::PathTooLong:
            return tr("路径过长，请缩短文件名或目录名", "Path too long; shorten file/folder");
        default:
            return nullptr;
    }
}

// =========================================================================
// Framebuffer Primitives (Main & Sub Screens)
// =========================================================================
// DS VRAM ignores byte stores. Update an odd end pixel by preserving
// its neighbour, and write the rest as pairs of palette indices.
static inline void plotPixel(u16* row, int x, u16 color)
{
    volatile u16& pair = row[x >> 1];
    pair = (x & 1) ? ((pair & 0x00ff) | (color << 8)) : ((pair & 0xff00) | color);
}

static void fillRectFb(u16* fb, int x, int y, int w, int h, u16 color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    // Every screen starts with a full background fill. Multiple redraws
    // before the next blank coalesce on the same back page.
    if (fb == FB_MAIN) mainPending = true;
    else subPending = true;
    const int end = x + w;
    const u16 pair = color | (color << 8);
    for (int row = 0; row < h; ++row)
    {
        u16* dst = fb + (y + row) * (SCREEN_W / 2);
        int col = x;
        if (col & 1) plotPixel(dst, col++, color);
        for (; col + 1 < end; col += 2)
            dst[col >> 1] = pair;
        if (col < end) plotPixel(dst, col, color);
    }
}

static void drawRectOutlineFb(u16* fb, int x, int y, int w, int h, u16 color)
{
    fillRectFb(fb, x, y, w, 1, color);
    fillRectFb(fb, x, y + h - 1, w, 1, color);
    fillRectFb(fb, x, y, 1, h, color);
    fillRectFb(fb, x + w - 1, y, 1, h, color);
}

static void fillRect(int x, int y, int w, int h, u16 color)
{
    fillRectFb(FB_MAIN, x, y, w, h, color);
}

static void drawRectOutline(int x, int y, int w, int h, u16 color)
{
    drawRectOutlineFb(FB_MAIN, x, y, w, h, color);
}

static u32 decodeUtf8(const char*& p)
{
    const u8 c0 = (u8)*p++;
    if (c0 < 0x80)
        return c0;
    if ((c0 & 0xE0) == 0xC0 && p[0])
    {
        u32 cp = ((u32)(c0 & 0x1F) << 6) | (u32)((u8)*p++ & 0x3F);
        return cp;
    }
    if ((c0 & 0xF0) == 0xE0 && p[0] && p[1])
    {
        u32 cp = ((u32)(c0 & 0x0F) << 12) | ((u32)((u8)p[0] & 0x3F) << 6) | (u32)((u8)p[1] & 0x3F);
        p += 2;
        return cp;
    }
    if ((c0 & 0xF8) == 0xF0 && p[0] && p[1] && p[2])
    {
        p += 3;
        return '?';
    }
    return '?';
}

static int measureTextUtf8(const char* s)
{
    int w = 0;
    while (*s)
    {
        u32 cp = decodeUtf8(s);
        if (cp < 0x80)
            w += 6;
        else if (cp < 0x10000 && sFont.findCjk((u16)cp) >= 0)
            w += 12;
        else
            w += 6;
    }
    return w;
}

static void drawGlyphAsciiFb(u16* fb, int x, int y, u8 ch, u16 color)
{
    if (ch < 0x20 || ch > 0x7E)
        ch = '?';
    const u8* g = sFont.asciiGlyphs + (ch - 0x20) * 12;
    for (int row = 0; row < 12; ++row)
    {
        int py = y + row;
        if (py < 0 || py >= SCREEN_H) continue;
        u8 bits = g[row];
        u16* dst = fb + py * (SCREEN_W / 2);
        for (int col = 0; col < 6; ++col)
        {
            if (bits & (0x80u >> col))
            {
                int px = x + col;
                if (px >= 0 && px < SCREEN_W)
                    plotPixel(dst, px, color);
            }
        }
    }
}

static void drawGlyphCjkFb(u16* fb, int x, int y, int idx, u16 color)
{
    const u8* g = sFont.cjkGlyphs + idx * 24;
    for (int row = 0; row < 12; ++row)
    {
        int py = y + row;
        if (py < 0 || py >= SCREEN_H) continue;
        u16 bits = (u16)g[row * 2] | ((u16)g[row * 2 + 1] << 8);
        u16* dst = fb + py * (SCREEN_W / 2);
        for (int col = 0; col < 12; ++col)
        {
            if (bits & (0x8000u >> col))
            {
                int px = x + col;
                if (px >= 0 && px < SCREEN_W)
                    plotPixel(dst, px, color);
            }
        }
    }
}

static void drawTextUtf8Fb(u16* fb, int x, int y, int maxX, const char* s, u16 color)
{
    int cx = x;
    while (*s)
    {
        u32 cp = decodeUtf8(s);
        if (cp < 0x80)
        {
            if (cx + 6 > maxX) break;
            drawGlyphAsciiFb(fb, cx, y, (u8)cp, color);
            cx += 6;
        }
        else if (cp < 0x10000)
        {
            int idx = sFont.findCjk((u16)cp);
            if (idx >= 0)
            {
                if (cx + 12 > maxX) break;
                drawGlyphCjkFb(fb, cx, y, idx, color);
                cx += 12;
            }
            else
            {
                if (cx + 6 > maxX) break;
                drawGlyphAsciiFb(fb, cx, y, '?', color);
                cx += 6;
            }
        }
        else
        {
            if (cx + 6 > maxX) break;
            drawGlyphAsciiFb(fb, cx, y, '?', color);
            cx += 6;
        }
    }
}

static void drawTextUtf8(int x, int y, int maxX, const char* s, u16 color)
{
    drawTextUtf8Fb(FB_MAIN, x, y, maxX, s, color);
}

static void drawPillSub(int x, int y, int w, int h, const char* text, bool active, int tone, bool dimmed)
{
    // tone: 0=blue, 1=green, 2=red
    u16 bg, bd, fg;
    if (dimmed)
    {
        bg = COL_CARD_DIM;
        bd = COL_BORDER_DIM;
        fg = COL_DIM;
    }
    else if (active && tone == 1)
    {
        bg = COL_PILL_ON;
        bd = COL_BORDER_GRN;
        fg = COL_GREEN;
    }
    else if (active && tone == 2)
    {
        bg = COL_PILL_RED;
        bd = COL_ERR;
        fg = COL_ERR;
    }
    else if (active)
    {
        bg = COL_PILL_BLUE;
        bd = COL_BORDER_SEL;
        fg = COL_TEXT;
    }
    else
    {
        bg = COL_PILL_OFF;
        bd = COL_BORDER;
        fg = COL_MUTED;
    }
    fillRectFb(FB_SUB, x, y, w, h, bg);
    drawRectOutlineFb(FB_SUB, x, y, w, h, bd);
    int tw = measureTextUtf8(text);
    int tx = x + ((w - tw) > 4 ? (w - tw) / 2 : 2);
    int ty = y + (h - 12) / 2;
    drawTextUtf8Fb(FB_SUB, tx, ty, x + w - 1, text, fg);
}

static void copyUtf8Truncated(char* dst, size_t dstSize, const char* src)
{
    if (dstSize == 0)
        return;
    size_t out = 0;
    const char* p = src;
    while (*p && out + 1 < dstSize)
    {
        u8 c = (u8)*p;
        size_t clen = 1;
        if ((c & 0xE0) == 0xC0) clen = 2;
        else if ((c & 0xF0) == 0xE0) clen = 3;
        else if ((c & 0xF8) == 0xF0) clen = 4;

        size_t avail = 0;
        while (avail < clen && p[avail])
            ++avail;
        if (out + avail >= dstSize)
            break;
        for (size_t i = 0; i < avail; ++i)
            dst[out++] = p[i];
        p += avail;
    }
    dst[out] = '\0';
}

static void waitVBlank()
{
    while (REG_VCOUNT >= 192) {}
    while (REG_VCOUNT < 192) {}
    // The 64 KiB page offset is four 16 KiB bitmap base units.
    // Publish only complete frames, independently for the two screens.
    asm volatile("" ::: "memory");
    if (mainPending)
    {
        const bool second = FB_MAIN != MAIN_BANK;
        REG_BG3CNT = BG_BMP8_256x256 | BG_BMP_BASE(second ? 4 : 0);
        FB_MAIN = second ? MAIN_BANK : MAIN_BANK + PAGE_HALFWORDS;
        mainPending = false;
    }
    if (subPending)
    {
        const bool second = FB_SUB != SUB_BANK;
        REG_BG3CNT_SUB = BG_BMP8_256x256 | BG_BMP_BASE(second ? 4 : 0);
        FB_SUB = second ? SUB_BANK : SUB_BANK + PAGE_HALFWORDS;
        subPending = false;
    }
    asm volatile("" ::: "memory");
}

static u16 readKeys()
{
    // Active low ARM9 hardware key register (bits 0..9: A/B/Sel/Start/Right/Left/Up/Down/R/L).
    // Do NOT read 0x04000136 (REG_EXTKEYIN) here: it is ARM7-only and reads as 0 on ARM9.
    return (u16)(~REG_KEYINPUT) & 0x03FFu;
}

static Arm7Input pollArm7Input()
{
    ipc_sendWordDirect((SYSTEM_IPC_CMD_POLL_INPUT << IPC_FIFO_MSG_CHANNEL_BITS) | IPC_CHANNEL_SYSTEM);
    while (ipc_isRecvFifoEmpty());
    u32 raw = ipc_recvWordDirect() >> IPC_FIFO_MSG_CHANNEL_BITS;
    Arm7Input in;
    in.tx = (int)(raw & 0xFFu);
    in.ty = (int)((raw >> 8) & 0xFFu);
    in.penDown = (raw & (1u << 16)) != 0;
    in.xDown = (raw & (1u << 17)) != 0;
    in.yDown = (raw & (1u << 18)) != 0;
    return in;
}

static u16 sSavedPowerCnt = 0;

static void initUiVideo()
{
    sFont.init();
    sSavedPowerCnt = REG_POWERCNT;
    REG_POWERCNT = (u16)(POWER_ALL_2D | POWER_SWAP_LCDS); // Main on top, Sub on bottom

    REG_DISPCNT = MODE_5_2D;
    REG_DISPCNT_SUB = MODE_5_2D;
    FB_MAIN = MAIN_BANK + PAGE_HALFWORDS;
    FB_SUB = SUB_BANK + PAGE_HALFWORDS;
    for (unsigned i = 0; i < COLOR_COUNT; ++i)
    {
        savedMain[i] = BG_PALETTE[i];
        savedSub[i] = BG_PALETTE_SUB[i];
        BG_PALETTE[i] = palette[i];
        BG_PALETTE_SUB[i] = palette[i];
    }

    // Top screen (Main engine -> VRAM-A)
    mem_setVramAMapping(MEM_VRAM_AB_MAIN_BG_00000);
    mem_setVramBMapping(MEM_VRAM_AB_LCDC);
    REG_BG3CNT = BG_BMP8_256x256 | BG_BMP_BASE(0);
    REG_BG3PA = 1 << 8;
    REG_BG3PB = 0;
    REG_BG3PC = 0;
    REG_BG3PD = 1 << 8;
    REG_BG3X = 0;
    REG_BG3Y = 0;

    // Bottom screen (Sub engine -> VRAM-C)
    mem_setVramCMapping(MEM_VRAM_C_SUB_BG_00000);
    REG_BG3CNT_SUB = BG_BMP8_256x256 | BG_BMP_BASE(0);
    REG_BG3PA_SUB = 1 << 8;
    REG_BG3PB_SUB = 0;
    REG_BG3PC_SUB = 0;
    REG_BG3PD_SUB = 1 << 8;
    REG_BG3X_SUB = 0;
    REG_BG3Y_SUB = 0;

    fillRectFb(FB_MAIN, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    fillRectFb(FB_SUB, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    waitVBlank();
    REG_DISPCNT = MODE_5_2D | DISPLAY_BG3_ACTIVE;
    REG_DISPCNT_SUB = MODE_5_2D | DISPLAY_BG3_ACTIVE;
}

static void shutdownUiVideo()
{
    waitVBlank();
    REG_DISPCNT = 0;
    REG_DISPCNT_SUB = 0;
    REG_BG3CNT = 0;
    REG_BG3CNT_SUB = 0;
    for (unsigned i = 0; i < COLOR_COUNT; ++i)
    {
        BG_PALETTE[i] = savedMain[i];
        BG_PALETTE_SUB[i] = savedSub[i];
    }
    BG_PALETTE_SUB[0] = 0;
    REG_POWERCNT = sSavedPowerCnt;
    mem_setVramAMapping(MEM_VRAM_AB_LCDC);
    mem_setVramBMapping(MEM_VRAM_AB_LCDC);
    mem_setVramCMapping(MEM_VRAM_C_LCDC);
}

// =========================================================================
// Boot FS, Settings Persistence & Strict BIOS Validation
// =========================================================================
constexpr int MAX_ENTRIES  = 256;
constexpr int MAX_NAME_LEN = 128;
constexpr int MAX_PATH_LEN = 512;
constexpr int VISIBLE_ROWS = 11;

struct PickerEntry
{
    bool isDir;
    u16 dirSeq;                     // Exact 0-based readdir index in sCurrentDir
    char displayName[MAX_NAME_LEN]; // Strictly for UI display; never used as launch path
};

static PickerEntry sEntries[MAX_ENTRIES];
static int sEntryCount = 0;
static bool sDirOverflow = false;
static char sCurrentDir[MAX_PATH_LEN];
static FILINFO sTempFinfo;
static DIR sTempDir;
static FIL sTempFile;
static u8 sBiosProbeBuf[512];
static char sCfgIoBuf[8192];
static char sCfgOutBuf[8192];

static void formatUint(u32 v, char* out)
{
    char tmp[12];
    int n = 0;
    if (v == 0)
        tmp[n++] = '0';
    else
    {
        while (v > 0 && n < 10)
        {
            tmp[n++] = (char)('0' + (v % 10u));
            v /= 10u;
        }
    }
    for (int i = 0; i < n; ++i)
        out[i] = tmp[n - 1 - i];
    out[n] = '\0';
}

static BiosStatus validateBiosFile()
{
    memset(&sTempFinfo, 0, sizeof(sTempFinfo));
    if (f_stat("/_gba/bios.bin", &sTempFinfo) != FR_OK)
        return BiosStatus::Missing;
    if ((sTempFinfo.fattrib & AM_DIR) != 0)
        return BiosStatus::IsDir;
    if (sTempFinfo.fsize != GBA_BIOS_SIZE)
        return BiosStatus::BadSize;

    memset(&sTempFile, 0, sizeof(sTempFile));
    if (f_open(&sTempFile, "/_gba/bios.bin", FA_OPEN_EXISTING | FA_READ) != FR_OK)
        return BiosStatus::Unreadable;

    u32 totalRead = 0;
    while (totalRead < GBA_BIOS_SIZE)
    {
        UINT br = 0;
        if (f_read(&sTempFile, sBiosProbeBuf, sizeof(sBiosProbeBuf), &br) != FR_OK || br != sizeof(sBiosProbeBuf))
        {
            f_close(&sTempFile);
            return BiosStatus::Unreadable;
        }
        totalRead += br;
    }
    if (f_close(&sTempFile) != FR_OK)
        return BiosStatus::Unreadable;
    return BiosStatus::Ok;
}

static void loadLang()
{
    sLang = UiLang::Zh;
    memset(&sTempFile, 0, sizeof(sTempFile));
    if (f_open(&sTempFile, "/_gba/lang.txt", FA_OPEN_EXISTING | FA_READ) == FR_OK)
    {
        char buf[16];
        UINT br = 0;
        if (f_read(&sTempFile, buf, sizeof(buf) - 1, &br) == FR_OK && br > 0)
        {
            buf[br] = '\0';
            if (buf[0] == 'e' || buf[0] == 'E')
                sLang = UiLang::En;
            else if (buf[0] == 'z' || buf[0] == 'Z')
                sLang = UiLang::Zh;
        }
        f_close(&sTempFile);
    }
}

static void saveLang()
{
    if (!sFatMounted)
        return;
    memset(&sTempFile, 0, sizeof(sTempFile));
    if (f_open(&sTempFile, "/_gba/lang.txt", FA_CREATE_ALWAYS | FA_WRITE) == FR_OK)
    {
        const char* val = isEn() ? "en\n" : "zh\n";
        UINT bw = 0;
        if (f_write(&sTempFile, val, 3, &bw) == FR_OK && bw == 3)
            (void)f_sync(&sTempFile);
        (void)f_close(&sTempFile);
    }
}

static bool sWifiReadFailed;
static void loadWifiSettings()
{
    sSettings.wifiIniPresent = false;
    sSettings.linkMode = LinkUiMode::Local;
    sSettings.room = ROOM_DEFAULT;
    sSettings.ssid[0] = 0;
    sSettings.server[0] = 0;
    sSettings.port = 37373;
    sWifiReadFailed = false;
    const auto opened = f_open(&sTempFile, "/_gba/wifi.ini", FA_OPEN_EXISTING | FA_READ);
    if (opened == FR_NO_FILE || opened == FR_NO_PATH) return;
    WifiIni::Profile wifi;
    const bool valid = opened == FR_OK && WifiIni::read(sTempFile, wifi);
    if (opened != FR_OK || f_close(&sTempFile) != FR_OK || !valid)
    {
        sWifiReadFailed = true;
        return;
    }
    strcpy(sSettings.ssid, wifi.ssid);
    strcpy(sSettings.server, wifi.server);
    sSettings.room = wifi.room;
    sSettings.port = wifi.port;
    sSettings.wifiIniPresent = wifi.ssid[0] && wifi.ip;
    if (wifi.link && wifi.online && sSettings.wifiIniPresent)
        sSettings.linkMode = LinkUiMode::Wifi;
}

static bool appendStr(char* dst, size_t dstSize, size_t& pos, const char* s)
{
    size_t n = strlen(s);
    if (pos + n + 1 > dstSize)
        return false;
    memcpy(dst + pos, s, n);
    pos += n;
    dst[pos] = '\0';
    return true;
}

constexpr const char* LOBBY_IP = "211.159.216.83";
constexpr const char* WIFI_FILE = "/_gba/wifi.ini";
constexpr const char* WIFI_TMP = "/_gba/wifi.tmp";
constexpr const char* WIFI_BAK = "/_gba/wifi.bak";

// Keep network fields first for older consoles sharing the SD card.
// Preserve comments and unrelated lines. Never rewrite a partial read.
static bool saveWifiSettings(bool editSsid=false, bool addServer=false)
{
    if (!sFatMounted || sWifiReadFailed) return false;
    const FRESULT opened = f_open(&sTempFile, WIFI_FILE, FA_READ);
    const bool exists = opened == FR_OK;
    if (!exists && opened != FR_NO_FILE) return false;
    UINT len = 0;
    if (exists)
    {
        const auto size = f_size(&sTempFile);
        const bool ok = size < sizeof(sCfgIoBuf) &&
            f_read(&sTempFile, sCfgIoBuf, size, &len) == FR_OK &&
            len == size && !memchr(sCfgIoBuf, 0, len);
        if (f_close(&sTempFile) != FR_OK || !ok) return false;
    }
    sCfgIoBuf[len] = 0;
    size_t pos = 0;
    auto add = [&](const char* str) { return appendStr(sCfgOutBuf,sizeof(sCfgOutBuf),pos,str); };
    // Keep the legacy key enabled for SD cards shared with older builds.
    if (!add("link=1\n")) return false;
    if (sSettings.wifiIniPresent)
    {
        char number[12];
        formatUint(sSettings.room,number);
        if (!add(sSettings.linkMode == LinkUiMode::Wifi ? "online=1\n" : "online=0\n") ||
            !add("room=") || !add(number) || !add("\n")) return false;
    }
    if (editSsid && (!add("ssid=") || !add(sSettings.ssid) || !add("\n"))) return false;
    if (addServer && (!add("server=") || !add(LOBBY_IP) || !add("\n"))) return false;
    if (!exists && !add("port=37373\n")) return false;
    // Copy network fields first, then the other lines, without changing their content.
    for (int pass=0; pass<2; ++pass)
    {
        const char* p = sCfgIoBuf;
        if (len >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
        while (*p)
        {
            const char* line = p;
            while (*p && *p != '\r' && *p != '\n') ++p;
            const char* end = p;
            if (*p == '\r') ++p;
            if (*p == '\n') ++p;
            const char* k = line;
            while (*k == ' ' || *k == '\t') ++k;
            auto key = [&](const char* name) {
                const size_t n = strlen(name);
                if (strncmp(k,name,n)) return false;
                const char* q = k+n;
                while (*q==' ' || *q=='\t') ++q;
                return *q=='=';
            };
            if ((editSsid && key("ssid")) || (addServer && key("server")) ||
                key("link") || (sSettings.wifiIniPresent && (key("online") || key("room"))))
                continue;
            const bool network = key("ssid") || key("server") || key("port");
            if (network != (pass==0)) continue;
            const size_t n = end - line;
            if (pos+n+2 > sizeof(sCfgOutBuf)) return false;
            memcpy(sCfgOutBuf+pos,line,n);
            pos += n;
            sCfgOutBuf[pos++]='\n';
        }

    }
    if (pos>=sizeof(sCfgIoBuf)) return false;
    if (f_stat(WIFI_BAK,nullptr)!=FR_NO_FILE ||
        f_open(&sTempFile,WIFI_TMP,FA_CREATE_NEW|FA_WRITE)!=FR_OK) return false;
    UINT wrote=0;
    const bool ok=f_write(&sTempFile,sCfgOutBuf,pos,&wrote)==FR_OK && wrote==pos &&
                  f_sync(&sTempFile)==FR_OK;
    if (f_close(&sTempFile)!=FR_OK || !ok || (exists && f_rename(WIFI_FILE,WIFI_BAK)!=FR_OK))
    {
        f_unlink(WIFI_TMP);
        return false;
    }
    if (f_rename(WIFI_TMP,WIFI_FILE)!=FR_OK)
    {
        if (exists) f_rename(WIFI_BAK,WIFI_FILE);
        f_unlink(WIFI_TMP);
        return false;
    }
    if (exists) f_unlink(WIFI_BAK);
    return true;
}

static bool setNetwork(LinkUiMode mode, u32 room)
{
    const LinkUiMode previous = sSettings.linkMode;
    const u32 oldRoom = sSettings.room;
    sSettings.linkMode = mode;
    sSettings.room = room;
    // First setup: let the user select Wi-Fi before choosing an SSID.
    // commitName() persists the selection together with the network.
    if (!sSettings.wifiIniPresent) return true;
    sWifiSaveFailed = !saveWifiSettings();
    if (sWifiSaveFailed)
    {
        sSettings.linkMode = previous;
        sSettings.room = oldRoom;
    }
    return !sWifiSaveFailed;
}

// The launcher only edits the selected LCD. Keep gameSettings and runSettings
// intact even when the original file has no displaySettings object.
constexpr const char* SETTINGS_PATH = "/_gba/gbarunner3.json";
constexpr const char* SETTINGS_TEMP = "/_gba/gbr3ui.tmp";
constexpr const char* SETTINGS_BACKUP = "/_gba/gbr3ui.bak";
static StaticJsonDocument<2048> sScreenDoc;
static char sScreenBuf[8192];

static bool readScreenDocument(bool& exists)
{
    sScreenDoc.clear();
    FRESULT result = f_open(&sTempFile, SETTINGS_PATH, FA_OPEN_EXISTING | FA_READ);
    exists = (result == FR_OK);
    if (!exists)
        return result == FR_NO_FILE;

    UINT br = 0;
    const auto len = f_size(&sTempFile);
    const bool ok = len && len < sizeof(sScreenBuf) &&
        f_read(&sTempFile, sScreenBuf, len, &br) == FR_OK && br == len;
    if (f_close(&sTempFile) != FR_OK || !ok)
        return false;
    // Writable input lets ArduinoJson keep strings in the input buffer.
    sScreenBuf[br] = 0;
    return !deserializeJson(sScreenDoc, sScreenBuf, br) && sScreenDoc.is<JsonObject>() &&
        (!sScreenDoc.containsKey("displaySettings") || sScreenDoc["displaySettings"].is<JsonObject>());
}

static void loadDisplaySettings()
{
    sSettings.screenTop = true;
    if (f_stat(SETTINGS_PATH, nullptr) == FR_NO_FILE && f_stat(SETTINGS_BACKUP, nullptr) == FR_OK)
        f_rename(SETTINGS_BACKUP, SETTINGS_PATH);
    bool exists;
    if (!readScreenDocument(exists) || !exists)
        return;
    const char* name = sScreenDoc["displaySettings"]["gbaScreen"];
    sSettings.screenTop = !name || strcasecmp(name, "bottom") != 0;
}

static bool saveScreen(bool top)
{
    bool exists;
    if (!sFatMounted || !readScreenDocument(exists))
        return false;
    sScreenDoc["displaySettings"]["gbaScreen"] = top ? "top" : "bottom";
    if (sScreenDoc.overflowed())
        return false;

    // Keep the original until the replacement has been written and closed.
    static char output[sizeof(sScreenBuf)];
    const size_t len = measureJson(sScreenDoc);
    if (!len || len >= sizeof(output) || serializeJson(sScreenDoc, output, sizeof(output)) != len)
        return false;
    if (f_open(&sTempFile, SETTINGS_TEMP, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK)
        return false;
    UINT written = 0;
    const bool ok = f_write(&sTempFile, output, len, &written) == FR_OK && written == len &&
        f_sync(&sTempFile) == FR_OK;
    if (f_close(&sTempFile) != FR_OK || !ok)
        return false;
    if (exists && f_rename(SETTINGS_PATH, SETTINGS_BACKUP) != FR_OK)
        return false;
    if (f_rename(SETTINGS_TEMP, SETTINGS_PATH) != FR_OK)
    {
        if (exists) f_rename(SETTINGS_BACKUP, SETTINGS_PATH);
        return false;
    }
    if (exists) f_unlink(SETTINGS_BACKUP);
    return true;
}

static void setScreen(bool top)
{
    sScreenSaveFailed = !saveScreen(top);
    if (!sScreenSaveFailed)
        sSettings.screenTop = top;
}

static int drawLangBadge(int y)
{
    if (isEn())
    {
        drawTextUtf8(190, y, 252, "[SEL:中文]", COL_DIR);
        return 190;
    }
    else
    {
        drawTextUtf8(202, y, 252, "[SEL:EN]", COL_DIR);
        return 202;
    }
}

static bool mountBootFs(bool useDsiSd)
{
    if (sFatMounted)
        return true;
    const char* drive = useDsiSd ? "sd:" : "fat:";
    if (f_mount(&sBootFatFs, drive, 1) != FR_OK)
    {
        sBiosStatus = BiosStatus::MountFailed;
        return false;
    }
    f_chdrive(drive);
    sFatMounted = true;
    loadLang();
    loadWifiSettings();
    loadDisplaySettings();
    sBiosStatus = validateBiosFile();
    return true;
}

static void unmountBootFs(bool useDsiSd)
{
    if (!sFatMounted)
        return;
    const char* drive = useDsiSd ? "sd:" : "fat:";
    f_mount(nullptr, drive, 0);
    sFatMounted = false;
}

// =========================================================================
// Bottom-Screen Settings Panel (Touch + X-Key Dual Control)
// =========================================================================
enum class Overlay : u8 { None, Room, Lobby, Ssid, Tools };
static Overlay sOverlay = Overlay::None;
static int sPadKey = 0;
static u32 sDraft = 0;
static bool sReplace = false;

static bool wifiSelected()
{
    return sSettings.linkMode == LinkUiMode::Wifi;
}

static bool onlineMode()
{
    return wifiSelected() && sSettings.wifiIniPresent;
}

static bool publicLobby()
{
    return !sSettings.server[0] || strcmp(sSettings.server, LOBBY_IP)==0;
}

static bool bottomRowEnabled(int row)
{
    switch (row)
    {
        case 1: return wifiSelected();
        case 2: return onlineMode();
        case 4: return wifiSelected() && publicLobby();
        default: return true;
    }
}

// QR version 2-M, https://211.159.216.83/ . Each row starts at bit 0.
// Draw at whole pixel scales, including four white modules on all sides.
static void drawLobbyCode(int x, int y, int scale)
{
    static constexpr u32 rows[] = {
        0x1fd2b7fu, 0x1047141u, 0x175755du, 0x174605du, 0x1741f5du,
        0x1056e41u, 0x1fd557fu, 0x001f400u, 0x1d31bf9u, 0x0f3e1a1u,
        0x127ad58u, 0x1e50815u, 0x10653e1u, 0x09a8435u, 0x1f4b94bu,
        0x16e4e15u, 0x0dfe3ddu, 0x0d1db00u, 0x1154d7fu, 0x0913541u,
        0x19f955du, 0x185e75du, 0x1f2b45du, 0x1d8c441u, 0x123f17fu,
    };
    fillRectFb(FB_SUB,x,y,33*scale,33*scale,COL_QR_WHITE);
    for (int r=0;r<25;++r)
        for (int c=0;c<25;++c)
            if (rows[r] & (1u<<c))
                fillRectFb(FB_SUB,x+(4+c)*scale,y+(4+r)*scale,scale,scale,COL_QR_BLACK);
}

static void centeredSub(int x,int y,int w,const char* text,u16 color)
{
    drawTextUtf8Fb(FB_SUB,x+(w-measureTextUtf8(text))/2,y,x+w,text,color);
}

static void drawBottomPanel()
{
    const bool wifi=wifiSelected();
    if (!bottomRowEnabled(sBottomRow)) sBottomRow=0;
    fillRectFb(FB_SUB,0,0,256,192,COL_BG);
    fillRectFb(FB_SUB,0,0,256,20,COL_HEADER);
    fillRectFb(FB_SUB,0,174,256,18,COL_FOOTER);
    drawTextUtf8Fb(FB_SUB,8,4,89,sBottomFocused ? tr("X 返回","X Back") : tr("X 设置","X Settings"),COL_ACCENT);
    drawPillSub(87,1,78,18,wifi && sBottomFocused ? tr("L 搜索热点","L Scan") : tr("搜索热点","Find Wi-Fi"),wifi,0,!wifi);
    drawPillSub(169,1,79,18,wifi && sBottomFocused ? tr("R 网络自检","R Test") : tr("网络自检","Test Wi-Fi"),wifi,0,!wifi);
    const bool online=onlineMode();
    auto card = [](int row,int x,int y,int w,int h) {
        const bool dim=!bottomRowEnabled(row);
        fillRectFb(FB_SUB,x,y,w,h,dim?COL_CARD_DIM:COL_CARD);
        drawRectOutlineFb(FB_SUB,x,y,w,h,dim?COL_BORDER_DIM:
                          sBottomFocused && sBottomRow==row ? COL_ACCENT : COL_BORDER);
    };
    card(0,8,22,240,24);
    drawTextUtf8Fb(FB_SUB,14,28,47,tr("联机","Link"),COL_MUTED);
    drawPillSub(48,25,95,18,tr("面对面","Local"),sSettings.linkMode==LinkUiMode::Local,0,false);
    drawPillSub(147,25,95,18,"Wi-Fi",wifi,1,false);
    card(1,8,47,240,20);
    drawTextUtf8Fb(FB_SUB,14,51,44,"SSID",wifi?COL_MUTED:COL_DIM);
    const char* ssid=sSettings.ssid[0] ? sSettings.ssid :
        wifi ? tr("请搜索或输入热点","Scan or enter SSID") : "--";
    drawTextUtf8Fb(FB_SUB,46,51,measureTextUtf8(ssid)>150?182:199,ssid,wifi?COL_ACCENT:COL_DIM);
    if (measureTextUtf8(ssid)>150) drawTextUtf8Fb(FB_SUB,181,51,201,"...",wifi?COL_MUTED:COL_DIM);
    drawPillSub(204,49,38,16,tr("修改","Edit"),wifi,0,!wifi);

    card(2,8,69,154,48);
    drawTextUtf8Fb(FB_SUB,15,74,99,tr("默认房间","Default room"),online?COL_MUTED:COL_DIM);
    char number[12];
    formatUint(sSettings.room,number);
    drawTextUtf8Fb(FB_SUB,154-measureTextUtf8(number),74,157,number,online?COL_GREEN:COL_DIM);
    drawPillSub(14,90,142,22,tr("修改房间","Edit room"),online,0,!online);

    card(3,8,121,154,49);
    drawTextUtf8Fb(FB_SUB,15,126,154,tr("游戏画面","Game screen"),COL_MUTED);
    drawPillSub(14,142,68,22,tr("上屏","Top"),sSettings.screenTop,0,false);
    drawPillSub(87,142,69,22,tr("下屏","Bottom"),!sSettings.screenTop,0,false);

    card(4,167,69,81,101);
    if (!wifi)
    {
        centeredSub(167,83,81,tr("联机大厅","Lobby"),COL_DIM);
        for (int i=0;i<4;++i)
            fillRectFb(FB_SUB,194+i*7,125-i*6,5,6+i*6,COL_DIM);
        centeredSub(167,143,81,tr("仅 Wi-Fi 可用","Wi-Fi only"),COL_DIM);
    }
    else if (publicLobby())
    {
        centeredSub(167,72,81,tr("联机大厅","Lobby"),COL_ACCENT);
        drawLobbyCode(174,86,2);
        centeredSub(167,154,81,tr("点击放大","Tap to zoom"),COL_MUTED);
    }
    else
    {
        centeredSub(167,91,81,tr("自定义中继","Custom relay"),COL_ACCENT);
        centeredSub(167,111,81,tr("手动配对","Manual room"),COL_MUTED);
        centeredSub(167,131,81,tr("无大厅","No lobby"),COL_MUTED);
    }
    if (sWifiReadFailed)
        centeredSub(0,177,256,tr("请检查 wifi.ini","Check wifi.ini"),COL_ERR);
    else if (sWifiSaveFailed || sScreenSaveFailed)
        centeredSub(0,177,256,sWifiSaveFailed ? tr("网络设置保存失败","Wi-Fi settings not saved") :
                    tr("画面设置保存失败","Screen setting not saved"),COL_ERR);
    else if (sBottomFocused)
        centeredSub(0,177,256,tr("上下选择  左右/A修改  X/B返回","Up/Down: Row   A: Select   X/B: Back"),COL_ACCENT);
    else
        centeredSub(0,177,256,tr("L+R+X 无线   L+R+Y 有线   L+R+SEL 网络",
                                 "L+R+X RFU   L+R+Y Link   L+R+SEL Wi-Fi"),COL_MUTED);
}

static bool hitRect(int tx,int ty,int x,int y,int w,int h)
{
    return tx>=x && tx<x+w && ty>=y && ty<y+h;
}

enum PadAction { Erase=12, Clear=13, Cancel=14, Save=15 };
static const int padX[] = {8,64,120,176};
static const int padY[] = {49,80,111,142};
static const int actions[16] = {1,2,3,Erase,4,5,6,Clear,7,8,9,Cancel,10,0,11,Save};

static void drawPad()
{
    fillRectFb(FB_SUB,0,0,256,192,COL_BG);
    fillRectFb(FB_SUB,0,0,256,20,COL_HEADER);
    drawTextUtf8Fb(FB_SUB,8,4,160,tr("修改默认房间","Edit default room"),COL_ACCENT);
    drawTextUtf8Fb(FB_SUB,188,4,252,"1 - 999999",COL_MUTED);
    char number[12];
    formatUint(sDraft,number);
    fillRectFb(FB_SUB,8,24,240,21,COL_CARD);
    drawTextUtf8Fb(FB_SUB,16,28,125,tr("房间号","Room ID"),COL_MUTED);
    centeredSub(136,28,105,sDraft ? number : "------",sReplace ? COL_DIR : COL_GREEN);
    for (int i=0;i<16;++i)
    {
        const int a=actions[i];
        char digit[2]={(char)('0'+a),0};
        const char* label=a<10 ? digit : a==10 ? "1234" : a==11 ? "00" :
            a==Erase ? tr("退格","Delete") : a==Clear ? tr("清空","Clear") :
            a==Cancel ? tr("取消","Cancel") : tr("保存","Save");
        const int x=padX[i%4], y=padY[i/4], w=i%4==3?72:52;
        drawPillSub(x,y,w,27,label,i==sPadKey || a==Save,a==Save?1:0,a==Save && !sDraft);
        if (i==sPadKey) drawRectOutlineFb(FB_SUB,x-1,y-1,w+2,29,COL_DIR);
    }
    centeredSub(0,176,256,sWifiSaveFailed ? tr("写入失败，请检查 SD 卡","Write failed. Check SD card.") :
        tr("A 输入   START 保存   B 取消","A: Input   START: Save   B: Cancel"),
        sWifiSaveFailed?COL_ERR:COL_MUTED);
}

static void openRoom()
{
    sOverlay=Overlay::Room;
    sDraft=sSettings.room;
    sReplace=true;
    sPadKey=0;
    drawPad();
}

static void openLobby()
{
    sOverlay=Overlay::Lobby;
    fillRectFb(FB_SUB,0,0,256,192,COL_BG);
    centeredSub(0,5,256,tr("手机扫码进入联机大厅","Scan to open the lobby"),COL_ACCENT);
    drawLobbyCode(62,22,4);
    centeredSub(0,158,256,"https://211.159.216.83/",COL_TEXT);
    centeredSub(0,176,256,tr("点击屏幕或按 B 返回","Tap or press B to return"),COL_MUTED);
}

// Network name editor. The game reads 32 bytes, trims edge whitespace and
// compares bytes exactly. Never change case or cut an existing UTF-8 name.
constexpr int SSID_LIMIT = 32;
enum SsidButton { ShiftKey=40, SymbolsKey, SpaceKey, DeleteKey, ClearKey, CancelKey, SaveKey };
struct SsidEdit
{
    char text[sizeof(sSettings.ssid)];
    int key;
    bool upper, symbols, enableWifi, failed, full;
};
static SsidEdit sEdit;
static constexpr char letters[] = "1234567890" "qwertyuiop" "asdfghjkl-" "zxcvbnm_.@";
static constexpr char symbols[] = "1234567890" "!@#$%^&*()" "-_=+[]{}|\\" ";:'\",.<>/?";
static_assert(sizeof(letters)==41 && sizeof(symbols)==41, "SSID keyboard size");

static char ssidChar(int i)
{
    if (sEdit.symbols)
    {
        // Include the remaining two ASCII symbols on the second page.
        if (i==0) return '`';
        if (i==1) return '~';
        return symbols[i];
    }
    const char ch=letters[i];
    return sEdit.upper && ch>='a' && ch<='z' ? ch-'a'+'A' : ch;
}

static bool validName()
{
    const size_t length=strlen(sEdit.text);
    return length && length<=SSID_LIMIT && sEdit.text[0]!=' ' && sEdit.text[length-1]!=' ';
}

static bool commitName()
{
    const BottomSettings old=sSettings;
    if (!old.server[0]) strcpy(sSettings.server,LOBBY_IP);
    strcpy(sSettings.ssid,sEdit.text);
    sSettings.wifiIniPresent=true;
    if (sEdit.enableWifi) sSettings.linkMode=LinkUiMode::Wifi;
    if (!saveWifiSettings(true,!old.server[0]))
    {
        sSettings=old;
        return false;
    }
    sWifiSaveFailed=false;
    return true;
}

struct SsidRect { int x,y,w,h; };
static SsidRect ssidRect(int i)
{
    if (i<40) return {9+24*(i%10),46+22*(i/10),22,20};
    if (i<45) return {9+48*(i-40),134,46,21};
    return {9+120*(i-45),158,118,22};
}

static void drawSsid()
{
    fillRectFb(FB_SUB,0,0,256,192,COL_BG);
    fillRectFb(FB_SUB,0,0,256,20,COL_HEADER);
    drawTextUtf8Fb(FB_SUB,8,4,189,tr("SSID   2.4 GHz 开放热点","SSID   Open 2.4 GHz Wi-Fi"),COL_ACCENT);
    char count[16];
    formatUint(strlen(sEdit.text),count);
    strcat(count," / 32 B");
    drawTextUtf8Fb(FB_SUB,246-measureTextUtf8(count),4,248,count,validName()?COL_GREEN:COL_DIR);
    fillRectFb(FB_SUB,8,22,240,21,COL_CARD);
    drawRectOutlineFb(FB_SUB,8,22,240,21,sEdit.full?COL_ERR:COL_BORDER_SEL);
    if (sEdit.text[0])
    {
        drawTextUtf8Fb(FB_SUB,14,27,245,sEdit.text,COL_TEXT);
        fillRectFb(FB_SUB,15+measureTextUtf8(sEdit.text),27,1,12,COL_ACCENT);
    }
    else drawTextUtf8Fb(FB_SUB,14,27,245,tr("输入热点名称","Enter network name"),COL_MUTED);
    for (int i=0;i<=SaveKey;++i)
    {
        const auto r=ssidRect(i);
        char c[2]={i<40?ssidChar(i):char(0),0};
        const char* label=i<40 ? c : i==ShiftKey ? (sEdit.upper?"abc":"ABC") :
            i==SymbolsKey ? (sEdit.symbols?"abc":"#+=") :
            i==SpaceKey ? tr("空格","Space") : i==DeleteKey ? tr("退格","Delete") :
            i==ClearKey ? tr("清空","Clear") : i==CancelKey ? tr("取消 B","Cancel B") :
            sEdit.enableWifi ? tr("保存并启用 Wi-Fi","Save + use Wi-Fi") : tr("保存 START","Save START");
        drawPillSub(r.x,r.y,r.w,r.h,label,sEdit.key==i || i==SaveKey,i==SaveKey?1:0,
                    i==SaveKey && !validName());
        if (sEdit.key==i) drawRectOutlineFb(FB_SUB,r.x-1,r.y-1,r.w+2,r.h+2,COL_DIR);
    }
    const bool invalid=sEdit.text[0] && !validName();
    const char* hint=sEdit.failed ? tr("保存失败，请检查 SD 卡","Save failed. Check SD card.") :
        sEdit.full || strlen(sEdit.text)>SSID_LIMIT ? tr("最多 32 字节","Maximum 32 bytes") :
        invalid ? tr("首尾不能有空格","No leading or trailing spaces") :
        !sSettings.server[0] ? tr("默认使用上海公益服","Default relay: Shanghai") :
        tr("L 大小写   R 符号   SEL 退格","L: Case   R: Symbols   SEL: Delete");
    centeredSub(0,180,256,hint,sEdit.failed||invalid||sEdit.full ? COL_ERR : COL_MUTED);
}

static void openSsid(bool enableWifi)
{
    sEdit={};
    strcpy(sEdit.text,sSettings.ssid);
    sEdit.key=10;
    sEdit.enableWifi=enableWifi;
    sOverlay=Overlay::Ssid;
    drawSsid();
}

static void handleSsid(u16 down,bool tap,int tx,int ty)
{
    int action=-1;
    if (tap)
    {
        for (int i=0;i<=SaveKey;++i)
        {
            const auto r=ssidRect(i);
            if (hitRect(tx,ty,r.x,r.y,r.w,r.h)) { action=sEdit.key=i; break; }
        }
        if (action<0) return;
    }
    else if (down & KEY_START) action=SaveKey;
    else if (down & KEY_SELECT) action=DeleteKey;
    else if (down & KEY_L) action=ShiftKey;
    else if (down & KEY_R) action=SymbolsKey;
    else if (down & KEY_A) action=sEdit.key;
    else if (down & (KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT))
    {
        static constexpr int starts[]={0,10,20,30,40,45,47};
        int row=0;
        while (sEdit.key>=starts[row+1]) ++row;
        const int width=starts[row+1]-starts[row], col=sEdit.key-starts[row];
        if (down & (KEY_LEFT|KEY_RIGHT))
            sEdit.key=starts[row]+(col+((down & KEY_LEFT)?width-1:1))%width;
        else
        {
            const int next=(row+((down & KEY_UP)?5:1))%6;
            sEdit.key=starts[next]+(2*col+1)*(starts[next+1]-starts[next])/(2*width);
        }
    }
    else return;

    sEdit.full=false;
    if (action==CancelKey || (action==SaveKey && validName() && commitName()))
    {
        sOverlay=Overlay::None;
        drawBottomPanel();
        return;
    }
    size_t len=strlen(sEdit.text);
    if (action==SaveKey) sEdit.failed=validName();
    else if (action==ShiftKey) { sEdit.symbols=false; sEdit.upper=!sEdit.upper; }
    else if (action==SymbolsKey) { sEdit.symbols=!sEdit.symbols; sEdit.upper=false; }
    else if (action==ClearKey) sEdit.text[0]=0;
    else if (action==DeleteKey && len)
    {
        do { --len; } while (len && (sEdit.text[len]&0xC0)==0x80);
        sEdit.text[len]=0;
    }
    else if ((action>=0 && action<40) || action==SpaceKey)
    {
        if (len>=SSID_LIMIT) sEdit.full=true;
        else
        {
            sEdit.text[len]=action==SpaceKey ? ' ' : ssidChar(action);
            sEdit.text[len+1]=0;
        }
    }
    drawSsid();
}

// Keep the test in the launcher. Only the ARM9-owned outHead cache line
// changes after dispatch. Do not leave this page until ARM7 releases the box.
static BootWifiSession sProbe;
enum class ProbeState : u8 { Running, Releasing, Results };
struct ProbeUi
{
    ProbeState state;
    bool scan, cancel, error, badConfig, hadSignal;
    unsigned frames, peak, count, selected, channel;
    u32 ip, rtt;
};
static ProbeUi sProbeUi;

static void apName(unsigned index,char* text)
{
    const auto& entry=sProbe.report.aps[index];
    unsigned len=entry.length<=32 ? entry.length : 0;
    memcpy(text,entry.name,len);
    text[len]=0;
}

static void drawProbe()
{
    const auto& p=sProbeUi;
    const bool done=p.state==ProbeState::Results;
    fillRectFb(FB_SUB,0,0,256,192,COL_BG);
    fillRectFb(FB_SUB,0,0,256,20,COL_HEADER);
    drawTextUtf8Fb(FB_SUB,8,4,148,p.scan?tr("搜索热点","Find Wi-Fi"):tr("网络自检","Network test"),COL_ACCENT);
    const char* badge=done ? (p.badConfig||p.error ? tr("未完成","Failed") : tr("已完成","Done")) :
        p.state==ProbeState::Releasing ? tr("正在关闭","Stopping") : tr("检测中","Checking");
    if (!p.scan && done && !p.rtt && !p.badConfig && !p.error) badge=tr("超时","Timed out");
    drawTextUtf8Fb(FB_SUB,248-measureTextUtf8(badge),4,250,badge,
                   done && (p.badConfig||p.error||(!p.scan&&!p.rtt))?COL_ERR:COL_DIR);
    char text[64];
    if (p.scan)
    {
        drawTextUtf8Fb(FB_SUB,9,24,180,tr("2.4 GHz 开放热点","Open 2.4 GHz Wi-Fi"),COL_MUTED);
        if (done)
        {
            formatUint(p.count,text);
            strcat(text,tr(" 个"," found"));
        }
        else
        {
            strcpy(text,"CH ");
            formatUint(p.channel,text+3);
            strcat(text,"/13");
        }
        drawTextUtf8Fb(FB_SUB,247-measureTextUtf8(text),24,250,text,COL_TEXT);
        if (!p.count)
        {
            centeredSub(0,79,256,p.error ? tr("无线模块启动失败","Wi-Fi init failed") :
                done ? tr("未发现开放热点","No open networks found") :
                tr("正在搜索附近热点","Looking for open networks..."),COL_TEXT);
            centeredSub(0,101,256,tr("可返回手动输入 SSID","You can also enter an SSID manually"),COL_MUTED);
        }
        const unsigned first=p.selected/5*5;
        for (unsigned i=first;i<p.count && i<first+5;++i)
        {
            const int y=40+22*(i-first);
            fillRectFb(FB_SUB,8,y,240,20,i==p.selected?COL_CARD_SEL:COL_CARD);
            apName(i,text);
            drawTextUtf8Fb(FB_SUB,12,y+4,208,text,i==p.selected?COL_TEXT:COL_MUTED);
            strcpy(text,"CH ");
            formatUint(sProbe.report.aps[i].channel,text+3);
            drawTextUtf8Fb(FB_SUB,213,y+4,247,text,COL_ACCENT);
        }
        if (!done && p.count) centeredSub(0,150,256,tr("正在搜索其他信道","Checking other channels..."),COL_MUTED);
        else if (p.count>5) centeredSub(0,150,256,tr("上下选择  左右翻页","Up/Down: Choose   Left/Right: Page"),COL_MUTED);
        else if (p.count) centeredSub(0,150,256,tr("选择热点后确认保存","Select a network, then confirm"),COL_MUTED);
    }
    else
    {
        drawTextUtf8Fb(FB_SUB,10,25,46,"SSID",COL_MUTED);
        drawTextUtf8Fb(FB_SUB,48,25,248,sSettings.ssid[0]?sSettings.ssid:"--",COL_TEXT);
        const char* labels[]={tr("发现热点","Find network"),tr("接入热点","Join network"),
            tr("获取地址","Get IP"),tr("网关","Gateway"),tr("中继往返","Relay RTT")};
        const unsigned targets[]={ONL_AUTH,ONL_DHCP_DISC,ONL_ARP,ONL_HANDSHAKE,ONL_READY};
        for (int i=0;i<5;++i)
        {
            const int y=42+19*i;
            const bool passed=p.peak>=targets[i];
            const bool here=!passed && (!i || p.peak>=targets[i-1]) && !p.badConfig && !p.error;
            fillRectFb(FB_SUB,8,y,240,18,COL_CARD);
            drawTextUtf8Fb(FB_SUB,14,y+3,122,labels[i],COL_MUTED);
            const char* value=passed ? "OK" : !here ? "--" : done ? tr("超时","Timeout") : "...";
            if (i==2 && p.ip)
            {
                text[0]=0;
                for (int n=0;n<4;++n)
                {
                    if (n) strcat(text,".");
                    formatUint((p.ip>>(8*n))&255,text+strlen(text));
                }
                value=text;
            }
            if (i==4 && passed)
            {
                formatUint((p.rtt+999)/1000,text);
                strcat(text," ms");
                value=text;
            }
            drawTextUtf8Fb(FB_SUB,241-measureTextUtf8(value),y+3,244,value,
                           passed?COL_GREEN:here?(done?COL_ERR:COL_DIR):COL_DIM);
        }
        if (p.badConfig) centeredSub(0,143,256,tr("请先检查 SSID 和中继配置","Check SSID and relay settings"),COL_ERR);
        else if (p.error) centeredSub(0,143,256,tr("无线模块启动失败","Wi-Fi init failed"),COL_ERR);
        else
        {
            strcpy(text,sSettings.server);
            strcat(text,":");
            formatUint(sSettings.port,text+strlen(text));
            centeredSub(0,143,256,text,COL_MUTED);
        }
    }
    const bool pages=p.scan && p.count>5;
    drawPillSub(8,166,pages?61:113,23,done?tr("返回 B","Back B"):tr("取消 B","Cancel B"),false,0,false);
    if (pages)
    {
        drawPillSub(73,166,47,23,tr("上页","Prev"),false,0,false);
        drawPillSub(124,166,47,23,tr("下页","Next"),false,0,false);
    }
    drawPillSub(pages?175:126,166,pages?73:122,23,
        p.badConfig?tr("搜索热点","Find Wi-Fi"):done?tr("重试 R","Retry R"):tr("请稍候","Wait"),done,0,!done);
}

static void startProbe(bool scan)
{
    if (!wifiSelected()) return;
    sOverlay=Overlay::Tools;
    sProbeUi={};
    auto& p=sProbeUi;
    p.scan=scan;
    memset(&sProbe,0,sizeof(sProbe));
    auto& box=sProbe.radio;
    auto& cfg=box.online;
    if (!scan)
    {
        if (!sSettings.wifiIniPresent || strlen(sSettings.ssid)>32 || !sSettings.port ||
            !WifiIni::ipv4(sSettings.server,cfg.serverIp))
        {
            p.badConfig=true;
            p.state=ProbeState::Results;
            drawProbe();
            return;
        }
        cfg.ssidLen=strlen(sSettings.ssid);
        memcpy(cfg.ssid,sSettings.ssid,cfg.ssidLen);
        cfg.serverPort=sSettings.port;
    }
    cfg.enabled=1;
    box.magic=BOOT_WIFI_MAGIC;
    box.outHead.aux=2;
    DC_FlushRange(&sProbe,sizeof(sProbe));
    ipc_sendWordDirect((((u32)&box>>5)<<IPC_FIFO_MSG_CHANNEL_BITS)|IPC_CHANNEL_RFU);
    drawProbe();
}

static void handleProbe(u16 down,bool xEdge,bool tap,int tx,int ty)
{
    auto& p=sProbeUi;
    auto& box=sProbe.radio;
    const bool pages=p.scan && p.count>5;
    const bool back=xEdge || (down&KEY_B) || (tap && hitRect(tx,ty,8,166,pages?61:113,23));
    bool redraw=false;
    if (p.state!=ProbeState::Results)
    {
        if (back) p.cancel=true;
        DC_InvalidateRange(&sProbe,sizeof(sProbe));
        if (p.state==ProbeState::Running)
        {
            ++p.frames;
            const unsigned stage=box.online.stage;
            if (box.radioStage==2) p.hadSignal=true;
            if (stage>p.peak) { p.peak=stage; redraw=true; }
            if (box.online.myIp) p.ip=box.online.myIp;
            if (p.scan && sProbe.report.channel!=p.channel)
            {
                p.channel=sProbe.report.channel;
                redraw=true;
            }
            const unsigned n=sProbe.report.count;
            if (n!=p.count && n<=BOOT_WIFI_LIMIT) { p.count=n; redraw=true; }
            p.error=box.radioStage==3 || box.radioStage==4;
            // Count radio VBlanks, not interface redraws. Allow a full
            // passive dwell on all 13 channels, then stop before the next sweep.
            const unsigned ticks=sProbe.report.ticks;
            const bool complete=p.scan ? ticks>=195 :
                (stage==ONL_READY && sProbe.report.rttUs);
            if (p.cancel || p.error || complete || ticks>=1200 || p.frames>=(p.scan?360:1440))
            {
                if (stage==ONL_READY) p.rtt=sProbe.report.rttUs;
                if (!p.hadSignal) p.error=true;
                box.outHead.aux=0;
                DC_FlushRange(&box.outHead,sizeof(box.outHead));
                p.state=ProbeState::Releasing;
                redraw=true;
            }
        }
        else if (sProbe.report.released)
        {
            p.state=ProbeState::Results;
            redraw=true;
        }
        if (p.state!=ProbeState::Results)
        {
            if (redraw) drawProbe();
            return;
        }
    }
    if (back || p.cancel)
    {
        sOverlay=Overlay::None;
        drawBottomPanel();
        return;
    }
    if ((down&KEY_R) || (tap && hitRect(tx,ty,pages?175:126,166,pages?73:122,23)))
    {
        startProbe(p.scan || p.badConfig);
        return;
    }
    if (p.count)
    {
        const unsigned last=p.count-1;
        const bool prev=(down&KEY_LEFT) || (pages && tap && hitRect(tx,ty,73,166,47,23));
        const bool next=(down&KEY_RIGHT) || (pages && tap && hitRect(tx,ty,124,166,47,23));
        bool choose=down&KEY_A;
        if (down&KEY_UP) p.selected=p.selected?p.selected-1:last;
        else if (down&KEY_DOWN) p.selected=(p.selected+1)%p.count;
        else if (prev) p.selected=(p.selected<5?last:p.selected-5);
        else if (next) p.selected=(p.selected+5>=p.count?0:p.selected+5);
        else if (tap && hitRect(tx,ty,8,40,240,110))
        {
            unsigned row=p.selected/5*5+(ty-40)/22;
            if (row<p.count) { p.selected=row; choose=true; }
        }
        if (choose)
        {
            openSsid(true);
            apName(p.selected,sEdit.text);
            drawSsid();
            return;
        }
        if (tap || down) redraw=true;
    }
    if (redraw) drawProbe();
}

// Consume every event while an overlay is open, including the one closing it.
// Neither a tap nor the A/B key may also launch the selected game.
static bool handleOverlay(u16 down,bool xEdge,bool tap,int tx,int ty)
{
    if (sOverlay==Overlay::None) return false;
    if (sOverlay==Overlay::Tools)
    {
        handleProbe(down,xEdge,tap,tx,ty);
        return true;
    }
    if ((down & KEY_B) || xEdge || (sOverlay==Overlay::Lobby && (tap || (down & KEY_A))))
    {
        sOverlay=Overlay::None;
        drawBottomPanel();
        return true;
    }
    if (sOverlay==Overlay::Lobby) return true;
    if (sOverlay==Overlay::Ssid)
    {
        handleSsid(down,tap,tx,ty);
        return true;
    }
    int action=-1;
    if (tap)
    {
        for (int i=0;i<16;++i)
            if (hitRect(tx,ty,padX[i%4],padY[i/4],i%4==3?72:52,27))
            {
                sPadKey=i;
                action=actions[i];
                break;
            }
    }
    else if (down & KEY_START) action=Save;
    else if (down & KEY_A) action=actions[sPadKey];
    else if (down & KEY_LEFT) sPadKey=(sPadKey&12)|((sPadKey+3)&3);
    else if (down & KEY_RIGHT) sPadKey=(sPadKey&12)|((sPadKey+1)&3);
    else if (down & KEY_UP) sPadKey=(sPadKey+12)%16;
    else if (down & KEY_DOWN) sPadKey=(sPadKey+4)%16;
    else return true;
    if (action==Cancel || (action==Save && sDraft && sDraft<=ROOM_MAX &&
        (sDraft==sSettings.room || setNetwork(LinkUiMode::Wifi,sDraft))))
    {
        sOverlay=Overlay::None;
        drawBottomPanel();
        return true;
    }
    if (action>=0 && action<Cancel)
    {
        if (action==Erase) sDraft/=10;
        else if (action==Clear) sDraft=0;
        else if (action==10) sDraft=ROOM_DEFAULT;
        else
        {
            const u32 value=sReplace ? 0 : sDraft;
            if (action==11 && value<=ROOM_MAX/100) sDraft=value*100;
            else if (action<10 && value<=ROOM_MAX/10) sDraft=value*10+action;
        }
        sReplace=false;
    }
    drawPad();
    return true;
}

static void handleBottomTouch(int tx,int ty)
{
    if (hitRect(tx,ty,87,1,78,18)) { startProbe(true); return; }
    if (hitRect(tx,ty,169,1,79,18)) { startProbe(false); return; }
    if (hitRect(tx,ty,8,47,240,20) && bottomRowEnabled(1)) { openSsid(!onlineMode()); return; }
    if (hitRect(tx,ty,167,69,81,101) && bottomRowEnabled(4)) { openLobby(); return; }
    if (hitRect(tx,ty,8,69,154,48) && bottomRowEnabled(2)) { openRoom(); return; }
    LinkUiMode mode=sSettings.linkMode;
    if (hitRect(tx,ty,48,23,95,22)) mode=LinkUiMode::Local;
    else if (hitRect(tx,ty,147,23,95,22)) mode=LinkUiMode::Wifi;
    else if (hitRect(tx,ty,14,141,68,24) && !sSettings.screenTop) setScreen(true);
    else if (hitRect(tx,ty,87,141,69,24) && sSettings.screenTop) setScreen(false);
    else return;
    if (mode!=sSettings.linkMode)
    {
        setNetwork(mode,sSettings.room);
        sBottomRow=0;
    }
    drawBottomPanel();
}

static void handleBottomKeys(u16 down,bool xEdge)
{
    if (down & (KEY_L|KEY_R)) { startProbe(down&KEY_L); return; }
    if (xEdge || (down & KEY_B)) sBottomFocused=false;
    else if (down & (KEY_UP|KEY_DOWN))
    {
        do { sBottomRow=(sBottomRow+((down & KEY_UP)?4:1))%5; }
        while (!bottomRowEnabled(sBottomRow));
    }
    else if (down & (KEY_LEFT|KEY_RIGHT|KEY_A))
    {
        if (!bottomRowEnabled(sBottomRow)) return;
        if (sBottomRow==0)
        {
            const auto mode=wifiSelected() ? LinkUiMode::Local : LinkUiMode::Wifi;
            setNetwork(mode,sSettings.room);
        }
        else if (sBottomRow==1) { openSsid(!onlineMode()); return; }
        else if (sBottomRow==2) { openRoom(); return; }
        else if (sBottomRow==3) setScreen(!sSettings.screenTop);
        else if (sBottomRow==4) { openLobby(); return; }
    }
    else return;
    drawBottomPanel();
}

static void toggleLang(bool redrawBottom)
{
    sLang = isEn() ? UiLang::Zh : UiLang::En;
    saveLang();
    if (redrawBottom)
        drawBottomPanel();
}

// =========================================================================
// Fatal Boot Error Screen (missing/corrupt BIOS)
// =========================================================================
static void drawFatalBootError(BiosStatus st)
{
    fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
    fillRect(0, 0, SCREEN_W, 22, COL_HEADER);
    int badgeX = drawLangBadge(5);
    drawTextUtf8(8, 5, badgeX - 4, tr("GBARunner3 v1.6 启动失败", "GBARunner3 v1.6 Boot Error"), COL_ERR);
    fillRect(8, 44, 240, 68, COL_CARD);
    drawRectOutline(8, 44, 240, 68, COL_ERR);
    const char* detail = biosErrorText(st);
    drawTextUtf8(14, 56, 244, detail ? detail : tr("缺少 /_gba/bios.bin 请先放入GBA BIOS", "Missing /_gba/bios.bin (GBA BIOS)"), COL_ERR);
    drawTextUtf8(14, 82, 244, tr("请修复后重启掌机", "Please fix and reboot console"), COL_TEXT);
    fillRect(0, 174, SCREEN_W, 18, COL_FOOTER);
    drawTextUtf8(8, 177, 248, tr("/_gba/bios.bin (16384B)  SEL:EN", "/_gba/bios.bin (16384B)  SEL:中文"), COL_MUTED);
    fillRectFb(FB_SUB, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
}

static void showFatalBootError(BiosStatus st)
{
    initUiVideo();
    drawFatalBootError(st);
    while (readKeys() != 0)
        waitVBlank();
    u16 prev = 0;
    while (true)
    {
        waitVBlank();
        u16 cur = readKeys();
        u16 down = cur & ~prev;
        prev = cur;
        if (down & KEY_SELECT)
        {
            sLang = isEn() ? UiLang::Zh : UiLang::En;
            drawFatalBootError(st);
        }
    }
}

// =========================================================================
// Dual-Option Startup Menu (when Slot-2 GBA cart is present)
// =========================================================================
struct CartProfile
{
    const char* code;
    const char* title;
    const char* zh;
    const char* en;
    u16 accent;
    u16 panel;
    bool wireless;
};

constexpr CartProfile games[] = {
    {"BPR", "POKEMON FIRE", "宝可梦 火红", "Pokemon FireRed", COL_FIRE,COL_FIRE_BG,true},
    {"BPG", "POKEMON LEAF", "宝可梦 叶绿", "Pokemon LeafGreen", COL_LEAF,COL_LEAF_BG,true},
    {"AXV", "POKEMON RUBY", "宝可梦 红宝石", "Pokemon Ruby", COL_RUBY,COL_RUBY_BG,false},
    {"AXP", "POKEMON SAPP", "宝可梦 蓝宝石", "Pokemon Sapphire", COL_SAPP,COL_SAPP_BG,false},
    {"BPE", "POKEMON EMER", "宝可梦 绿宝石", "Pokemon Emerald", COL_EMER,COL_EMER_BG,true}
};
constexpr CartProfile other = {"","","","",COL_ACCENT, COL_HEADER, false};

static const CartProfile& profile(const Slot2CartInfo& cart)
{
    for (const auto& g : games)
        if (!memcmp(g.code, cart.gameCode, 3) && cart.gameCode[3] && strchr("JEFDIS", cart.gameCode[3])
            && !strcmp(g.title, cart.title))
            return g;
    return other;
}

static const char* region(char c)
{
    switch (c)
    {
        case 'J': return tr("日版","Japan");
        case 'E': return tr("美版","USA");
        case 'F': return tr("法版","France");
        case 'D': return tr("德版","Germany");
        case 'I': return tr("意版","Italy");
        case 'S': return tr("西班牙版","Spain");
        case 'P': return tr("欧版","Europe");
        case 'K': return tr("韩版","Korea");
        case 'C': return tr("中国版","China");
        default: return tr("其他","Other");
    }
}

enum class PatchStatus { None, Found, Invalid, Unavailable };
static PatchStatus patchStatus;
static CartSave cartSave;

static PatchStatus checkPatch(const Slot2CartInfo& cart)
{
    if (!sFatMounted || strchr(cart.id, '_')) return PatchStatus::Unavailable;
    char path[48] = "/_gba/titles/";
    strcat(path,cart.id);
    strcat(path,".patch");
    FRESULT fr = f_open(&sTempFile, path, FA_READ);
    if (fr == FR_NO_FILE || fr == FR_NO_PATH) return PatchStatus::None;
    if (fr != FR_OK) return PatchStatus::Unavailable;
    u8 header[36];
    UINT n = 0;
    bool match = f_read(&sTempFile, header, sizeof(header), &n) == FR_OK &&
        n == sizeof(header) && !memcmp(header,"PATCHGR3",8) &&
        !memcmp(header + 12,cart.gameCode,4) && header[16] == cart.version;
    f_close(&sTempFile);
    return match ? PatchStatus::Found : PatchStatus::Invalid;
}

static const char* patchLabel()
{
    switch (patchStatus)
    {
        case PatchStatus::Found: return tr("已检测","Found");
        case PatchStatus::Invalid: return tr("不匹配","Invalid");
        case PatchStatus::None: return tr("未检测到","None");
        default: return "--";
    }
}

static const char* saveLabel()
{
    switch (cartSave)
    {
        case CartSave::Sram32: return "SRAM 32KB";
        case CartSave::Flash64: return "FLASH 64KB";
        case CartSave::Flash128: return "FLASH 128KB";
        case CartSave::Eeprom: return "EEPROM";
        default: return tr("未识别","Unknown");
    }
}

static void drawCartTitle(const Slot2CartInfo& cart)
{
    const auto& g = profile(cart);
    fillRect(0,0,256,192,COL_BG);
    fillRect(0,0,256,21,g.panel);
    drawTextUtf8(8,5,184,"GBARunner3  v1.6",COL_TEXT);
    drawLangBadge(5);
    fillRect(7,26,242,38,g.panel);
    fillRect(7,26,3,38,g.accent);
    // Compact cartridge pictogram and contact strip.
    fillRect(17,34,27,21,g.accent);
    fillRect(20,37,21,12,g.panel);
    fillRect(17,34,4,3,g.panel);
    fillRect(40,34,4,3,g.panel);
    drawTextUtf8(22,37,41,"GBA",g.accent);
    for (int x = 21; x < 41; x+=4) fillRect(x,52,2,3,g.panel);
    drawTextUtf8(52,30,244, &g == &other ? (cart.title[0] ? cart.title : "GBA") : tr(g.zh,g.en),COL_TEXT);
    drawTextUtf8(52,47,106,cart.id,g.accent);
    drawTextUtf8(106,47,184,region(cart.gameCode[3]),COL_MUTED);
    drawTextUtf8(199,47,245,"SLOT 2",g.accent);
}

static void drawSlot2Menu(const Slot2CartInfo& cart, int selected)
{
    const auto& g = profile(cart);
    drawCartTitle(cart);
    fillRect(7,68,242,43,COL_CARD);
    drawTextUtf8(13,74,54,tr("存档","Save"),COL_MUTED);
    drawTextUtf8(54,74,127,saveLabel(),COL_TEXT);
    drawTextUtf8(133,74,176,tr("来源","From"),COL_MUTED);
    drawTextUtf8(176,74,247,tr("实体卡带","Cartridge"),COL_TEXT);
    drawTextUtf8(13,93,54,tr("联机","Link"),COL_MUTED);
    drawTextUtf8(54,93,130,&g == &other ? "--" : (g.wireless ? tr("无线+有线","RFU + Cable") : tr("有线","Cable")),COL_TEXT);
    drawTextUtf8(133,93,176,tr("补丁","Patch"),COL_MUTED);
    drawTextUtf8(176,93,247,patchLabel(),patchStatus == PatchStatus::Found ? COL_GREEN :
        patchStatus == PatchStatus::Invalid ? COL_ERR : COL_TEXT);
    for (int i = 0; i < 2; ++i)
    {
        const int x = 7 + 123*i;
        fillRect(x,116,119,25, i == selected ? g.panel : COL_CARD);
        drawRectOutline(x,116,119,25,i == selected ? g.accent : COL_BORDER);
        const char* action = i ? tr("[B] 选择 SD 游戏","[B] Browse SD") : tr("[A] 启动卡带","[A] Boot cart");
        drawTextUtf8(x+(119-measureTextUtf8(action))/2,123,x+118,action,i == selected ? COL_TEXT : COL_MUTED);
    }
    const char* backup = tr("[Y] 备份卡带存档到 SD 卡", "[Y] Back up cart save to SD");
    fillRect(7,145,242,22,COL_CARD);
    drawTextUtf8((256-measureTextUtf8(backup))/2,150,248,backup,g.accent);
    fillRect(0,174,256,18,COL_FOOTER);
    const char* err = biosErrorText(sBiosStatus);
    drawTextUtf8(7,177,252,err ? err : tr("SD 游戏同编号时可使用卡带存档","Matching SD games may use cart saves"),err ? COL_ERR : COL_MUTED);
}

static const char* backupMessage(BackupResult status)
{
    switch (status)
    {
        case BackupResult::Ok: return tr("备份完成，文件已校验", "Backup verified");
        case BackupResult::Unsupported: return tr("存档为空或类型不支持", "Empty or unsupported save");
        case BackupResult::WrongCart: return tr("卡带信息不匹配", "Cartridge mismatch");
        case BackupResult::ReadError: return tr("卡带存档读取失败", "Cart save read failed");
        case BackupResult::VerifyError: return tr("文件校验失败", "SD verification failed");
        case BackupResult::Full: return tr("备份编号已满", "Backup numbers exhausted");
        default: return tr("请检查 SD 卡和剩余空间", "Check SD card and free space");
    }
}

static void backupDialog(const Slot2CartInfo& cart)
{
    const bool banked = cartSave == CartSave::Flash128;
    bool canBackup = sFatMounted && !strchr(cart.id,'_') && (cartSave == CartSave::Sram32 ||
        cartSave == CartSave::Flash64 || (banked && isGen3Cart(cart)));
    drawCartTitle(cart);
    fillRect(7,70,242,96,COL_CARD);
    drawTextUtf8(14,78,245,tr("备份卡带存档","Back up cartridge save"),COL_TEXT);
    drawTextUtf8(14,95,245,saveLabel(),COL_ACCENT);
    if (canBackup)
    {
        drawTextUtf8(14,115,245,banked ? tr("仅限原装卡，需切换闪存区","Original carts only. Switches banks.") :
            tr("请勿拔卡或关机","Keep the cartridge inserted."),COL_DIR);
        drawTextUtf8(14,133,245,banked ? tr("改版卡或烧录卡请取消","Cancel for repro or flash carts.") :
            tr("保留已有备份","Existing backups are kept."),COL_TEXT);
    }
    else
        drawTextUtf8(14,115,245,sFatMounted ? tr("此卡暂不支持备份","Backup unavailable for this cart") :
            tr("请检查 SD 卡","Check SD card"),COL_ERR);
    drawTextUtf8(8,177,250,canBackup ? tr("A 确认备份   B 取消","A Confirm backup   B Cancel") :
        tr("B 返回","B Back"),COL_MUTED);
    while (readKeys()) waitVBlank();
    for (;;)
    {
        waitVBlank();
        const u16 keys = readKeys();
        if (keys & KEY_B) break;
        if (!canBackup || !(keys & KEY_A)) continue;
        drawCartTitle(cart);
        drawTextUtf8(12,95,248,tr("备份中，请勿关机或拔卡","Saving... Keep power on and cart in."), COL_DIR);
        waitVBlank();
        char path[48] = {};
        BackupResult status = backupCart(cart, cartSave, path);
        drawCartTitle(cart);
        drawTextUtf8(12,85,246,backupMessage(status),status == BackupResult::Ok ? COL_GREEN : COL_ERR);
        if (status == BackupResult::Ok) drawTextUtf8(12,109,248,path,COL_TEXT);
        drawTextUtf8(8,177,248,tr("B 返回","B Back"),COL_MUTED);
        canBackup = false;
    }
    while (readKeys()) waitVBlank();
}

static bool runSlot2Menu(const Slot2CartInfo& cart)
{
    int selected = 0;
    patchStatus = checkPatch(cart);
    cartSave = isGen3Cart(cart) ? CartSave::Flash128 : scanSaveTag(cart);
    sBottomFocused = false;
    drawSlot2Menu(cart, selected);
    drawBottomPanel();

    while (readKeys() != 0)
        waitVBlank();

    u16 prev = 0;
    bool prevX = false;
    bool prevY = pollArm7Input().yDown;
    bool prevPen = false;
    while (true)
    {
        waitVBlank();
        u16 cur = readKeys();
        u16 down = cur & ~prev;
        prev = cur;

        Arm7Input a7 = pollArm7Input();
        bool xEdge = a7.xDown && !prevX;
        bool penEdge = a7.penDown && !prevPen;
        const bool yEdge = a7.yDown && !prevY;
        prevY = a7.yDown;
        prevX = a7.xDown;
        prevPen = a7.penDown;

        if (handleOverlay(down,xEdge,penEdge,a7.tx,a7.ty)) continue;
        if (penEdge)
        {
            handleBottomTouch(a7.tx,a7.ty);
            continue;
        }

        if (down & KEY_SELECT)
        {
            toggleLang(true);
            drawSlot2Menu(cart, selected);
            continue;
        }

        if (sBottomFocused)
        {
            handleBottomKeys(down, xEdge);
            continue;
        }

        if (yEdge)
        {
            backupDialog(cart);
            prev = readKeys();
            prevY = pollArm7Input().yDown;
            drawSlot2Menu(cart, selected);
            continue;
        }
        if (xEdge)
        {
            sBottomFocused = true;
            drawBottomPanel();
        }
        else if (down & (KEY_UP | KEY_DOWN))
        {
            selected ^= 1;
            drawSlot2Menu(cart, selected);
        }
        else if (down & KEY_B)
        {
            return false; // Enter SD ROM Picker
        }
        else if (down & KEY_A)
        {
            if (selected == 0)
            {
                if (!sFatMounted || sBiosStatus != BiosStatus::Ok)
                    continue;
                return true; // PatchSlot2Cart
            }
            return false; // SD ROM Picker
        }
    }
}

// =========================================================================
// SD .gba / .agb ROM Picker
// =========================================================================
static bool endsWithGbaOrAgb(const char* name)
{
    size_t len = strlen(name);
    if (len < 4) return false;
    const char* ext = name + len - 4;
    return strcasecmp(ext, ".gba") == 0 || strcasecmp(ext, ".agb") == 0;
}

static bool shouldSkipEntry(const char* name, bool isDir)
{
    if (!name || !name[0]) return true;
    if (name[0] == '.') return true;
    if (isDir)
    {
        if (strcasecmp(name, "System Volume Information") == 0) return true;
        if (strcasecmp(name, "_nds") == 0) return true;
        if (strcasecmp(name, "_gba") == 0) return true;
    }
    return false;
}

static int compareEntries(const PickerEntry& a, const PickerEntry& b)
{
    if (a.isDir != b.isDir)
        return a.isDir ? -1 : 1;
    int cmp = strcasecmp(a.displayName, b.displayName);
    if (cmp != 0)
        return cmp;
    return (int)a.dirSeq - (int)b.dirSeq;
}

static void sortEntries()
{
    for (int i = 1; i < sEntryCount; ++i)
    {
        PickerEntry key = sEntries[i];
        int j = i - 1;
        while (j >= 0 && compareEntries(sEntries[j], key) > 0)
        {
            sEntries[j + 1] = sEntries[j];
            --j;
        }
        sEntries[j + 1] = key;
    }
}

static bool dirExists(const char* path)
{
    if (strcmp(path, "/") == 0) return true;
    memset(&sTempDir, 0, sizeof(sTempDir));
    if (f_opendir(&sTempDir, path) == FR_OK)
    {
        f_closedir(&sTempDir);
        return true;
    }
    return false;
}

static void loadInitialDir()
{
    strcpy(sCurrentDir, "/");

    memset(&sTempFile, 0, sizeof(sTempFile));
    if (f_open(&sTempFile, "/_gba/lastdir.txt", FA_OPEN_EXISTING | FA_READ) == FR_OK)
    {
        char buf[MAX_PATH_LEN];
        UINT br = 0;
        if (f_read(&sTempFile, buf, sizeof(buf) - 1, &br) == FR_OK && br > 0)
        {
            buf[br] = '\0';
            while (br > 0 && (buf[br - 1] == '\r' || buf[br - 1] == '\n' || buf[br - 1] == ' '))
                buf[--br] = '\0';
            if (buf[0] == '/' && dirExists(buf))
            {
                strcpy(sCurrentDir, buf);
                f_close(&sTempFile);
                return;
            }
        }
        f_close(&sTempFile);
    }

    if (dirExists("/roms/gba"))
        strcpy(sCurrentDir, "/roms/gba");
    else if (dirExists("/gba"))
        strcpy(sCurrentDir, "/gba");
}

static void saveLastDir(const char* dir)
{
    memset(&sTempFile, 0, sizeof(sTempFile));
    if (f_open(&sTempFile, "/_gba/lastdir.txt", FA_CREATE_ALWAYS | FA_WRITE) == FR_OK)
    {
        UINT len = (UINT)strlen(dir);
        UINT bw = 0;
        if (f_write(&sTempFile, dir, len, &bw) == FR_OK && bw == len)
            (void)f_sync(&sTempFile);
        (void)f_close(&sTempFile);
    }
}

static void scanCurrentDir()
{
    sEntryCount = 0;
    sDirOverflow = false;
    memset(&sTempDir, 0, sizeof(sTempDir));
    if (f_opendir(&sTempDir, sCurrentDir) != FR_OK)
        return;

    u32 rawIdx = 0;
    while (true)
    {
        memset(&sTempFinfo, 0, sizeof(sTempFinfo));
        if (f_readdir(&sTempDir, &sTempFinfo) != FR_OK || sTempFinfo.fname[0] == '\0')
            break;
        u32 curIdx = rawIdx++;
        if (curIdx > 0xFFFFu)
        {
            sDirOverflow = true;
            break;
        }
        bool isDir = (sTempFinfo.fattrib & AM_DIR) != 0;
        if (shouldSkipEntry(sTempFinfo.fname, isDir))
            continue;
        if (!isDir && !endsWithGbaOrAgb(sTempFinfo.fname))
            continue;
        if (sEntryCount >= MAX_ENTRIES)
        {
            sDirOverflow = true;
            break;
        }
        sEntries[sEntryCount].isDir = isDir;
        sEntries[sEntryCount].dirSeq = (u16)curIdx;
        copyUtf8Truncated(sEntries[sEntryCount].displayName, MAX_NAME_LEN, sTempFinfo.fname);
        ++sEntryCount;
    }
    f_closedir(&sTempDir);
    sortEntries();
}

static bool resolveFullNameByDirSeq(u16 targetDirSeq, bool expectDir, char* outName, size_t outSize)
{
    memset(&sTempDir, 0, sizeof(sTempDir));
    if (f_opendir(&sTempDir, sCurrentDir) != FR_OK)
        return false;

    bool ok = false;
    u32 rawIdx = 0;
    while (true)
    {
        memset(&sTempFinfo, 0, sizeof(sTempFinfo));
        if (f_readdir(&sTempDir, &sTempFinfo) != FR_OK || sTempFinfo.fname[0] == '\0')
            break;
        if (rawIdx == targetDirSeq)
        {
            bool isDir = (sTempFinfo.fattrib & AM_DIR) != 0;
            size_t flen = strlen(sTempFinfo.fname);
            if (isDir == expectDir && flen > 0 && flen < outSize &&
                (isDir || endsWithGbaOrAgb(sTempFinfo.fname)))
            {
                memcpy(outName, sTempFinfo.fname, flen + 1);
                ok = true;
            }
            break;
        }
        ++rawIdx;
    }
    f_closedir(&sTempDir);
    return ok;
}

static bool joinPathChecked(const char* dir, const char* name, char* outPath, size_t outSize)
{
    size_t nameLen = strlen(name);
    if (strcmp(dir, "/") == 0)
    {
        if (1 + nameLen + 1 > outSize)
            return false;
        outPath[0] = '/';
        memcpy(outPath + 1, name, nameLen + 1);
        return true;
    }
    size_t dirLen = strlen(dir);
    if (dirLen + 1 + nameLen + 1 > outSize)
        return false;
    memcpy(outPath, dir, dirLen);
    outPath[dirLen] = '/';
    memcpy(outPath + dirLen + 1, name, nameLen + 1);
    return true;
}

static void drawPicker(int cursor, int scroll, bool canReturnToMenu, bool mountFailed, PickerStatusErr statusErr)
{
    fillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
    fillRect(0, 0, SCREEN_W, 20, COL_HEADER);
    int badgeX = drawLangBadge(4);
    drawTextUtf8(6, 4, badgeX - 4, sCurrentDir, COL_ACCENT);

    if (mountFailed)
    {
        drawTextUtf8(12, 48, 244, biosErrorText(BiosStatus::MountFailed), COL_ERR);
    }
    else if (sEntryCount == 0)
    {
        drawTextUtf8(12, 48, 244, tr("当前目录无 .gba / .agb 文件", "No .gba / .agb files in this folder"), COL_MUTED);
        drawTextUtf8(12, 66, 244, tr("按 B 返回上级目录", "Press B to go up"), COL_MUTED);
    }
    else
    {
        for (int row = 0; row < VISIBLE_ROWS; ++row)
        {
            int idx = scroll + row;
            if (idx >= sEntryCount) break;
            int y = 24 + row * 13;
            bool sel = (idx == cursor);
            if (sel)
                fillRect(4, y - 1, 248, 13, COL_CARD_SEL);

            const PickerEntry& e = sEntries[idx];
            if (e.isDir)
            {
                drawTextUtf8(8, y, 42, "[DIR]", COL_DIR);
                drawTextUtf8(42, y, 248, e.displayName, sel ? COL_TEXT : COL_DIR);
            }
            else
            {
                drawTextUtf8(8, y, 248, e.displayName, sel ? COL_TEXT : COL_MUTED);
            }
        }
    }

    fillRect(0, 174, SCREEN_W, 18, COL_FOOTER);
    const char* biosErr = biosErrorText(sBiosStatus);
    const char* statusErrMsg = pickerStatusErrText(statusErr);
    if (statusErrMsg)
        drawTextUtf8(6, 177, 250, statusErrMsg, COL_ERR);
    else if (biosErr)
        drawTextUtf8(6, 177, 250, biosErr, COL_ERR);
    else if (sDirOverflow)
        drawTextUtf8(6, 177, 250, tr("目录超过256项，部分文件未显示", "Over 256 entries; some files hidden"), COL_DIR);
    else if (canReturnToMenu && strcmp(sCurrentDir, "/") == 0)
        drawTextUtf8(6, 177, 250, tr("A:打开  B:返回菜单  L/R:翻页  SEL:EN", "A:Open  B:Menu  L/R:Page  SEL:中文"), COL_MUTED);
    else
        drawTextUtf8(6, 177, 250, tr("A:启动  B:上级  L/R:翻页  SEL:EN", "A:Boot  B:Up  L/R:Page  SEL:中文"), COL_MUTED);
}

static bool runRomPicker(bool useDsiSd, bool canReturnToMenu, char* outRomPath, size_t outRomPathSize)
{
    sBottomFocused = false;
    if (!mountBootFs(useDsiSd))
    {
        strcpy(sCurrentDir, "/");
        drawPicker(0, 0, canReturnToMenu, true, PickerStatusErr::None);
        drawBottomPanel();
        while (readKeys() != 0)
            waitVBlank();
        u16 prev = 0;
        while (true)
        {
            waitVBlank();
            u16 cur = readKeys();
            u16 down = cur & ~prev;
            prev = cur;
            if (down & KEY_SELECT)
            {
                sLang = isEn() ? UiLang::Zh : UiLang::En;
                drawPicker(0, 0, canReturnToMenu, true, PickerStatusErr::None);
                drawBottomPanel();
            }
            else if (canReturnToMenu && (down & KEY_B))
                return false;
        }
    }

    loadInitialDir();
    scanCurrentDir();

    int cursor = 0;
    int scroll = 0;
    PickerStatusErr statusErr = PickerStatusErr::None;
    drawPicker(cursor, scroll, canReturnToMenu, false, statusErr);
    drawBottomPanel();

    while (readKeys() != 0)
        waitVBlank();

    u16 prev = 0;
    bool prevX = false;
    bool prevPen = false;
    int repeatTimer = 0;
    char fullName[260];

    while (true)
    {
        waitVBlank();
        u16 cur = readKeys();
        u16 down = cur & ~prev;
        prev = cur;

        Arm7Input a7 = pollArm7Input();
        bool xEdge = a7.xDown && !prevX;
        bool penEdge = a7.penDown && !prevPen;
        prevX = a7.xDown;
        prevPen = a7.penDown;

        if (handleOverlay(down,xEdge,penEdge,a7.tx,a7.ty)) continue;
        if (penEdge)
        {
            handleBottomTouch(a7.tx,a7.ty);
            continue;
        }

        if (down & KEY_SELECT)
        {
            toggleLang(true);
            drawPicker(cursor, scroll, canReturnToMenu, false, statusErr);
            continue;
        }

        if (sBottomFocused)
        {
            handleBottomKeys(down, xEdge);
            continue;
        }

        if (xEdge)
        {
            sBottomFocused = true;
            drawBottomPanel();
            continue;
        }

        bool dirty = false;
        u16 nav = down & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R);
        if (cur & (KEY_UP | KEY_DOWN))
        {
            if (down & (KEY_UP | KEY_DOWN))
                repeatTimer = 18;
            else if (--repeatTimer <= 0)
            {
                repeatTimer = 4;
                nav |= cur & (KEY_UP | KEY_DOWN);
            }
        }
        else
        {
            repeatTimer = 0;
        }

        if (sEntryCount > 0 && nav)
        {
            statusErr = PickerStatusErr::None;
            if (nav & KEY_UP)
            {
                cursor = (cursor > 0) ? (cursor - 1) : (sEntryCount - 1);
                dirty = true;
            }
            else if (nav & KEY_DOWN)
            {
                cursor = (cursor + 1 < sEntryCount) ? (cursor + 1) : 0;
                dirty = true;
            }
            else if (nav & (KEY_LEFT | KEY_L))
            {
                cursor -= VISIBLE_ROWS;
                if (cursor < 0) cursor = 0;
                dirty = true;
            }
            else if (nav & (KEY_RIGHT | KEY_R))
            {
                cursor += VISIBLE_ROWS;
                if (cursor >= sEntryCount) cursor = sEntryCount - 1;
                dirty = true;
            }
        }

        if ((down & KEY_A) && sEntryCount > 0)
        {
            const PickerEntry& e = sEntries[cursor];
            if (e.isDir)
            {
                char nextDir[MAX_PATH_LEN];
                if (!resolveFullNameByDirSeq(e.dirSeq, true, fullName, sizeof(fullName)) ||
                    !joinPathChecked(sCurrentDir, fullName, nextDir, sizeof(nextDir)))
                {
                    statusErr = PickerStatusErr::PathTooLong;
                    dirty = true;
                }
                else
                {
                    strcpy(sCurrentDir, nextDir);
                    statusErr = PickerStatusErr::None;
                    scanCurrentDir();
                    cursor = 0;
                    scroll = 0;
                    dirty = true;
                }
            }
            else
            {
                if (sBiosStatus != BiosStatus::Ok)
                {
                    statusErr = PickerStatusErr::None;
                    dirty = true;
                    continue;
                }
                if (!resolveFullNameByDirSeq(e.dirSeq, false, fullName, sizeof(fullName)) ||
                    !joinPathChecked(sCurrentDir, fullName, outRomPath, outRomPathSize))
                {
                    statusErr = PickerStatusErr::PathTooLong;
                    dirty = true;
                }
                else
                {
                    memset(&sTempFinfo, 0, sizeof(sTempFinfo));
                    if (f_stat(outRomPath, &sTempFinfo) != FR_OK || (sTempFinfo.fattrib & AM_DIR) != 0)
                    {
                        statusErr = PickerStatusErr::PathTooLong;
                        dirty = true;
                    }
                    else
                    {
                        saveLastDir(sCurrentDir);
                        return true;
                    }
                }
            }
        }
        else if (down & KEY_B)
        {
            statusErr = PickerStatusErr::None;
            if (strcmp(sCurrentDir, "/") == 0)
            {
                if (canReturnToMenu)
                    return false;
            }
            else
            {
                char* slash = strrchr(sCurrentDir, '/');
                if (slash && slash != sCurrentDir)
                    *slash = '\0';
                else
                    strcpy(sCurrentDir, "/");
                scanCurrentDir();
                cursor = 0;
                scroll = 0;
                dirty = true;
            }
        }

        if (dirty)
        {
            if (cursor < scroll)
                scroll = cursor;
            else if (cursor >= scroll + VISIBLE_ROWS)
                scroll = cursor - VISIBLE_ROWS + 1;
            drawPicker(cursor, scroll, canReturnToMenu, false, statusErr);
        }
    }
}

} // namespace

void bootUiGetNetwork(BootNetwork& out)
{
    out = {};
    if (sWifiReadFailed || !sSettings.wifiIniPresent ||
        !WifiIni::ipv4(sSettings.server, out.ip))
        return;
    out.length = strlen(sSettings.ssid);
    memcpy(out.ssid, sSettings.ssid, out.length);
    out.room = sSettings.room;
    out.port = sSettings.port;
    out.online = wifiSelected();
}

bool bootUiCheckBiosOrHalt(bool useDsiSd)
{
    if (!mountBootFs(useDsiSd) || sBiosStatus != BiosStatus::Ok)
    {
        BiosStatus st = sBiosStatus;
        unmountBootFs(useDsiSd);
        showFatalBootError(st);
    }
    unmountBootFs(useDsiSd);
    return true;
}

BootChoice bootUiRunLauncher(
    const Slot2CartInfo& cart,
    bool useDsiSd,
    char* outRomPath,
    size_t outRomPathSize)
{
    initUiVideo();
    mountBootFs(useDsiSd);

    BootChoice result = BootChoice::PatchSlot2Cart;
    while (true)
    {
        if (cart.present)
        {
            bool bootCart = runSlot2Menu(cart);
            if (bootCart)
            {
                result = BootChoice::PatchSlot2Cart;
                break;
            }
        }

        if (runRomPicker(useDsiSd, cart.present, outRomPath, outRomPathSize))
        {
            result = BootChoice::SavePickedRom;
            break;
        }
    }

    unmountBootFs(useDsiSd);
    shutdownUiVideo();
    return result;
}


bool isGen3Cart(const Slot2CartInfo& cart)
{
    return &profile(cart) != &other;
}
