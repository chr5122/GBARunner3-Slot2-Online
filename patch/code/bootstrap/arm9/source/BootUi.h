#pragma once

#include <nds.h>
#include "../../../core/common/BootNetwork.h"

void bootUiGetNetwork(BootNetwork& out);

enum class BootChoice
{
    PatchSlot2Cart,
    SavePickedRom
};

struct Slot2CartInfo
{
    bool present;
    char title[13];
    char gameCode[5];
    u8 version;
    char id[7]; // safe game code + hexadecimal revision
};

bool isGen3Cart(const Slot2CartInfo& cart);

// Validates /_gba/bios.bin (regular file, 16384 bytes, fully readable) for
// external launch paths (argc > 1, e.g. TWiLight Menu++). Returns true silently
// with zero video changes when valid; displays a diagnostic screen and never
// returns if invalid.
bool bootUiCheckBiosOrHalt(bool useDsiSd);

// Runs the v1.6 interactive launcher:
// - Validates /_gba/bios.bin up front before allowing either Slot-2 or SD launch.
// - If cart.present is true: shows the dual-option startup menu:
//     [Y] Inspect and confirm a new SD backup
//     [A] Boot Slot-2 Cart (Patch)
//     [B] Pick SD ROM (Save / Slot-2 Save)
// - If cart.present is false: goes straight into the SD .gba/.agb ROM picker.
// Returns BootChoice::PatchSlot2Cart or BootChoice::SavePickedRom (writing
// the full, untruncated UTF-8 absolute path into outRomPath).
BootChoice bootUiRunLauncher(
    const Slot2CartInfo& cart,
    bool useDsiSd,
    char* outRomPath,
    size_t outRomPathSize);
