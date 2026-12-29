#pragma once

// First bytes of the launcher's existing 2 KiB argv area. Both ARM9 cores
// consume this before the GBA memory clear. No persistent RAM reservation.
struct BootNetwork {
    u32 ip, room;
    u16 port, length;
    u32 online;
    char ssid[32];
};
struct BootArguments {
    char *argv[4];
    u32 magic;
    BootNetwork wifi;
};
constexpr u32 kBootArgsMagic = 0x31414657u; // WFA1
constexpr u32 kBootArgsAddress = 0x02000000u;
constexpr unsigned kBootArgsBytes = 2048;
static_assert(sizeof(BootArguments) == 68);
