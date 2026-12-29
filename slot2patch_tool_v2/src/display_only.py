#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
slot2patch v3: 美版汉化 ROM → Display-Only（纯显示层）净化模块。

支持游戏：
  - BPRE00: Pokemon FireRed (USA, Rev 0)
  - BPGE00: Pokemon LeafGreen (USA, Rev 0)
  - BPEE00: Pokemon Emerald (USA/Europe, Rev 0)
  - AXVE02: Pokemon Ruby (USA/Europe, Rev 2 / v1.2)
  - AXPE02: Pokemon Sapphire (USA/Europe, Rev 2 / v1.2)

核心原理：
  1. 从美版汉化 ROM 抽离中文物种名表 gSpeciesNames -> 空闲区 gSpeciesNames_CN_DisplayOnly。
  2. 将所有会写入正版卡带存档的源表（gSpeciesNames, sInGameTrades, 预设主角/劲敌名）
     从原版美版 ROM 覆写还原为纯英文。
  3. 将纯显示用途的 gSpeciesNames 指针重定向至 gSpeciesNames_CN_DisplayOnly。
  4. 将全游戏非显示/比较/起名/写回的 MON_DATA_NICKNAME 调用参数从 0x02 改为 0x82（Raw）。
  5. 注入两段纯 ARM7TDMI Thumb-1 位置无关 Hook（零外部编译器依赖）：
     - GetBoxMonData Hook (148 B, 零 LR 依赖)：0x82 走原版英文；0x02 非蛋且未改名时显示中文。
     - GetSpeciesName Hook (96 B, 内置 GBR3 0x02200000/0x05E00000 LR 归一化)：
       CreateBoxMon / 孵蛋写存档走英文，其余纯显示（汇总页/战斗/回顾）走中文。
"""
from __future__ import annotations

import argparse
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

ROM_BASE = 0x08000000
SPECIES_COUNT = 412
SPECIES_STRIDE = 11
SPECIES_TABLE_SIZE = SPECIES_COUNT * SPECIES_STRIDE  # 4532 bytes

# GetBoxMonData 入口原版前 8 字节 (push {r4-r7,lr}; mov r7,sl; mov r6,r9; mov r5,r8)
EXPECTED_GBMD_PROLOGUE = bytes.fromhex("f0b557464e464546")

# 经 arm-none-eabi-as -mcpu=arm7tdmi -mthumb 汇编验证的位置无关 Thumb-1 模板
# 末尾接 6 个 u32: orig_resume|1, SPECIES_COUNT, en_species, cn_species, str_cmp|1, str_cpy|1
GBMD_HOOK_CODE = bytes.fromhex(
    "822901d1022101e0022905d0f0b557464e464546194b1847f0b5040015000221"
    "fff7f4ff0600002d24d020002d210022fff7ecff00281dd120000b210022fff7"
    "e5ff002816d00e49884213d2c100420089180f1828000b49c9190c4b00f00cf8"
    "002807d128000849c919094b00f004f8401bf0bd3000f0bd1847c046"
)

# 末尾接 8 个 u32: 0x02200000, 0x05E00000, SPECIES_COUNT, en_lr1, en_lr2, en_species, cn_species, str_cpy|1
SPNAME_HOOK_CODE = bytes.fromhex(
    "10b572460e4bd31a5b0d01d10d4bd2180d4b994200d30021cb004c001b195c18"
    "0a4b9a4204d00a4b9a4201d00a4900e008490919094b00f001f810bd1847c046"
)


@dataclass(frozen=True)
class GameProfile:
    identity: str
    title: str
    species_table_off: int
    restore_ranges: tuple[tuple[str, int, int], ...]  # (label, start_off, length)
    get_box_mon_data: int
    get_species_name: int
    string_copy: int
    string_compare: int
    species_name_en_lrs: tuple[int, int]  # (CreateBoxMon ret LR, Egg hatch ret LR)
    raw_nickname_bl_sites: tuple[tuple[int, str], ...]
    # gSpeciesNames 指针重定向策略：
    # - 若 display_species_ptr_refs 非空，只重定向该白名单；
    # - 否则自动扫描全 ROM 指向原版 gSpeciesNames 的指针，排除 keep_en_species_ptr_refs 后全部重定向。
    display_species_ptr_refs: tuple[int, ...] = ()
    keep_en_species_ptr_refs: tuple[int, ...] = ()


PROFILES: dict[str, GameProfile] = {
    "BPRE00": GameProfile(
        identity="BPRE00",
        title="Pokemon FireRed (US Rev0)",
        species_table_off=0x245EE0,
        restore_ranges=(
            ("gSpeciesNames", 0x245EE0, SPECIES_TABLE_SIZE),
            ("sInGameTrades", 0x26CF8C, 540),
            ("PresetNames", 0x1C5758, 0x1C582D - 0x1C5758),
            ("gText_Box_Ptr", 0x08C850, 4),
            ("gText_Box", 0x4186CD, 4),
        ),
        get_box_mon_data=0x0803FD44,
        get_species_name=0x08040FD0,
        string_copy=0x08008D84,
        string_compare=0x08008E28,
        species_name_en_lrs=(0x0803DBBD, 0x08046DA1),
        raw_nickname_bl_sites=(
            (0x0803E3CA, "ConvertPokemonToBattleTowerPokemon"),
            (0x0804358C, "EvolutionRenameMon"),
            (0x080453CA, "DayCare_GetMonNickname #1"),
            (0x080453EA, "DayCare_GetMonNickname #2"),
            (0x080CBE68, "HasMonBeenRenamed"),
            (0x080CBFB4, "NameRaterWasNicknameChanged"),
            (0x080CBFFA, "ChangeBoxPokemonNickname #1"),
            (0x080CC008, "ChangeBoxPokemonNickname #2"),
            (0x080CC0AC, "ChangePokemonNickname #1"),
            (0x080CC0C4, "ChangePokemonNickname #2"),
            (0x0802DE78, "Cmd_trygivecaughtmonnick"),
            (0x080F2016, "Task_Hof_InitMonData"),
        ),
        display_species_ptr_refs=(
            0x08034D80, 0x08053ADC, 0x08053B44, 0x0806BCC4, 0x0806BD10,
            0x08093E8C, 0x0809F560, 0x080A0900, 0x080BD820, 0x080CB120,
            0x080CE0B4, 0x080CE6B8, 0x080E651C, 0x080F3324, 0x08104E70,
            0x08105FE0, 0x081066B0, 0x08113EFC, 0x08119458, 0x0811ACA0,
            0x0811AFF4, 0x0811B048, 0x08136318,
        ),
    ),
    "BPGE00": GameProfile(
        identity="BPGE00",
        title="Pokemon LeafGreen (US Rev0)",
        species_table_off=0x245EBC,
        restore_ranges=(
            ("gSpeciesNames", 0x245EBC, SPECIES_TABLE_SIZE),
            ("sInGameTrades", 0x26CF6C, 540),
            ("PresetNames", 0x1C5734, 0x1C5809 - 0x1C5734),
            ("gText_Box_Ptr", 0x08C824, 4),
            ("gText_Box", 0x418509, 4),
        ),
        get_box_mon_data=0x0803FD44,
        get_species_name=0x08040FD0,
        string_copy=0x08008D84,
        string_compare=0x08008E28,
        species_name_en_lrs=(0x0803DBBD, 0x08046DA1),
        raw_nickname_bl_sites=(
            (0x0803E3CA, "ConvertPokemonToBattleTowerPokemon"),
            (0x0804358C, "EvolutionRenameMon"),
            (0x080453CA, "DayCare_GetMonNickname #1"),
            (0x080453EA, "DayCare_GetMonNickname #2"),
            (0x080CBE3C, "HasMonBeenRenamed"),
            (0x080CBF88, "NameRaterWasNicknameChanged"),
            (0x080CBFCE, "ChangeBoxPokemonNickname #1"),
            (0x080CBFDC, "ChangeBoxPokemonNickname #2"),
            (0x080CC080, "ChangePokemonNickname #1"),
            (0x080CC098, "ChangePokemonNickname #2"),
            (0x0802DE78, "Cmd_trygivecaughtmonnick"),
            (0x080F1FEE, "Task_Hof_InitMonData"),
        ),
        display_species_ptr_refs=(
            0x08034D80, 0x08053ADC, 0x08053B44, 0x0806BCC4, 0x0806BD10,
            0x08093E60, 0x0809F534, 0x080A08D4, 0x080BD7F4, 0x080CB0F4,
            0x080CE088, 0x080CE68C, 0x080E64F4, 0x080F32FC, 0x08104E48,
            0x08105FB8, 0x08106688, 0x08113ED4, 0x08119430, 0x0811AC78,
            0x0811AFCC, 0x0811B020, 0x081362F0,
        ),
    ),
    "BPEE00": GameProfile(
        identity="BPEE00",
        title="Pokemon Emerald (US/EU Rev0)",
        species_table_off=0x3185C8,
        restore_ranges=(
            ("gSpeciesNames", 0x3185C8, SPECIES_TABLE_SIZE),
            ("sInGameTrades", 0x338ED0, 240),
            ("PresetNames", 0x5E8598, 0x5E8692 - 0x5E8598),
            ("gText_Box_Ptr", 0x0C77E4, 4),
            ("gText_Box", 0x5EBCC1, 4),
        ),
        get_box_mon_data=0x0806A674,
        get_species_name=0x0806B914,
        string_copy=0x08008BA0,
        string_compare=0x08008C44,
        species_name_en_lrs=(0x08067CB5, 0x080714F9),
        raw_nickname_bl_sites=(
            (0x0806888A, "ConvertPokemonToBattleTowerPokemon"),
            (0x0806D798, "EvolutionRenameMon"),
            (0x0806FA36, "DayCare_GetMonNickname #1"),
            (0x0806FA56, "DayCare_GetMonNickname #2"),
            (0x080ED11A, "TV_SaveMonNickname #1"),
            (0x080ED348, "TV_SaveMonNickname #2"),
            (0x080ED3DA, "TV_SaveMonNickname #3"),
            (0x080ED68E, "TV_SaveMonNickname #4"),
            (0x080EE542, "TV_SaveMonNickname #5"),
            (0x080EF74E, "TV_SaveMonNickname #6"),
            (0x080EF8A4, "HasMonBeenRenamed"),
            (0x080EFDAC, "NameRaterWasNicknameChanged"),
            (0x080EFE00, "ChangePokemonNickname #1"),
            (0x080EFE18, "ChangePokemonNickname #2"),
            (0x080EFEDE, "ChangeBoxPokemonNickname #1"),
            (0x080EFEEC, "ChangeBoxPokemonNickname #2"),
            (0x08056D34, "Cmd_trygivecaughtmonnick"),
            (0x081737BE, "Task_Hof_InitMonData"),
        ),
        keep_en_species_ptr_refs=(
            0x08000144,  # sGFRomHeader
            0x08038790,  # CreateNPCTrainerParty #1
            0x0803884C,  # CreateNPCTrainerParty #2
            0x080388E4,  # CreateNPCTrainerParty #3
            0x080389F4,  # CreateNPCTrainerParty #4
            0x0806B930,  # GetSpeciesName (已由 Hook 接管)
            0x0806D7E8,  # EvolutionRenameMon
            0x080EF8E8,  # HasMonBeenRenamed
            0x0813E564,  # CreateShedinja
        ),
    ),
    "AXVE02": GameProfile(
        identity="AXVE02",
        title="Pokemon Ruby (US/EU Rev2 / v1.2)",
        species_table_off=0x1F7184,
        restore_ranges=(
            ("gSpeciesNames", 0x1F7184, SPECIES_TABLE_SIZE),
            ("sInGameTrades", 0x215ADC, 180),
            ("PresetNames", 0x40DFC5, 45),
            ("gText_Box_Ptr", 0x096280, 4),
            ("gText_Box", 0x410C6B, 4),
        ),
        get_box_mon_data=0x0803CBFC,
        get_species_name=0x0803DDA0,
        string_copy=0x08006AB0,
        string_compare=0x08004F84,
        species_name_en_lrs=(0x0803A8FF, 0x08042A4B),
        raw_nickname_bl_sites=(
            (0x0803E0FE, "ConvertPokemonToBattleTowerPokemon"),
            (0x0803FB88, "EvolutionRenameMon"),
            (0x080412DA, "DayCare_GetMonNickname #1"),
            (0x080412FA, "DayCare_GetMonNickname #2"),
            (0x080BE31A, "TV_SaveMonNickname #1"),
            (0x080BE4C0, "TV_SaveMonNickname #2"),
            (0x080BE54C, "TV_SaveMonNickname #3"),
            (0x080BE73E, "TV_SaveMonNickname #4"),
            (0x080BF446, "TV_SaveMonNickname #5"),
            (0x080BF52C, "TV_SaveMonNickname #6"),
            (0x080BF9E8, "NameRaterWasNicknameChanged"),
            (0x080BFA3C, "ChangePokemonNickname #1"),
            (0x080BFA54, "ChangePokemonNickname #2"),
            (0x080BFB14, "ChangeBoxPokemonNickname"),
            (0x0802BDB8, "Cmd_trygivecaughtmonnick"),
            (0x081420B2, "Task_Hof_InitMonData"),
        ),
        keep_en_species_ptr_refs=(
            0x0800FA58,  # CreateNPCTrainerParty #1
            0x0800FB14,  # CreateNPCTrainerParty #2
            0x0800FBAC,  # CreateNPCTrainerParty #3
            0x0800FCC4,  # CreateNPCTrainerParty #4
            0x0803DDBC,  # GetSpeciesName (已由 Hook 接管)
            0x0803FBD8,  # EvolutionRenameMon
            0x08040D84,  # Mon write site
            0x080BF930,  # HasMonBeenRenamed
            0x08112420,  # CreateShedinja
        ),
    ),
    "AXPE02": GameProfile(
        identity="AXPE02",
        title="Pokemon Sapphire (US/EU Rev2 / v1.2)",
        species_table_off=0x1F7114,
        restore_ranges=(
            ("gSpeciesNames", 0x1F7114, SPECIES_TABLE_SIZE),
            ("sInGameTrades", 0x215A6C, 180),
            ("PresetNames", 0x40E025, 44),
            ("gText_Box_Ptr", 0x096280, 4),
            ("gText_Box", 0x410CCB, 4),
        ),
        get_box_mon_data=0x0803CBFC,
        get_species_name=0x0803DDA0,
        string_copy=0x08006AB0,
        string_compare=0x08004F84,
        species_name_en_lrs=(0x0803A8FF, 0x08042A4B),
        raw_nickname_bl_sites=(
            (0x0803E0FE, "ConvertPokemonToBattleTowerPokemon"),
            (0x0803FB88, "EvolutionRenameMon"),
            (0x080412DA, "DayCare_GetMonNickname #1"),
            (0x080412FA, "DayCare_GetMonNickname #2"),
            (0x080BE31A, "TV_SaveMonNickname #1"),
            (0x080BE4C0, "TV_SaveMonNickname #2"),
            (0x080BE54C, "TV_SaveMonNickname #3"),
            (0x080BE73E, "TV_SaveMonNickname #4"),
            (0x080BF446, "TV_SaveMonNickname #5"),
            (0x080BF52C, "TV_SaveMonNickname #6"),
            (0x080BF9E8, "NameRaterWasNicknameChanged"),
            (0x080BFA3C, "ChangePokemonNickname #1"),
            (0x080BFA54, "ChangePokemonNickname #2"),
            (0x080BFB14, "ChangeBoxPokemonNickname"),
            (0x0802BDB8, "Cmd_trygivecaughtmonnick"),
            (0x081420B2, "Task_Hof_InitMonData"),
        ),
        keep_en_species_ptr_refs=(
            0x0800FA58,  # CreateNPCTrainerParty #1
            0x0800FB14,  # CreateNPCTrainerParty #2
            0x0800FBAC,  # CreateNPCTrainerParty #3
            0x0800FCC4,  # CreateNPCTrainerParty #4
            0x0803DDBC,  # GetSpeciesName (已由 Hook 接管)
            0x0803FBD8,  # EvolutionRenameMon
            0x08040D84,  # Mon write site
            0x080BF930,  # HasMonBeenRenamed
            0x08112420,  # CreateShedinja
        ),
    ),
}


def rom_identity(path: Path) -> str:
    with path.open("rb") as f:
        f.seek(0xAC)
        code = f.read(4).decode("ascii", errors="replace")
        f.seek(0xBC)
        ver = f.read(1)[0]
    return f"{code}{ver:02X}"


def is_supported(identity: str) -> bool:
    return identity in PROFILES


def find_free_ff_space(rom: bytes | bytearray, needed: int, align: int = 16) -> int:
    """扫描 ROM 内任意足够大的连续 0xFF 空闲区（优先前 16MB 高地址，兼容 32MB 扩容与内部空洞）。"""
    guard = 64
    req = needed + guard * 2
    n = len(rom)
    # 优先在前 16MB 内寻找，再回退到 16MB..32MB
    ranges = [(min(n, 0x1000000), 0)]
    if n > 0x1000000:
        ranges.append((n, 0x1000000))
    for hi, lo in ranges:
        i = hi - 1
        while i >= lo:
            if rom[i] == 0xFF:
                end = i + 1
                while i >= lo and rom[i] == 0xFF:
                    i -= 1
                start = i + 1
                if end - start >= req:
                    alloc = (start + guard + align - 1) & ~(align - 1)
                    if alloc + needed + guard <= end:
                        return alloc
            else:
                i -= 1
    raise RuntimeError(f"找不到 {needed} 字节的连续 0xFF 空闲空间")


def build_gbmd_hook(prof: GameProfile, cn_species_addr: int) -> bytes:
    pool = struct.pack(
        "<6I",
        prof.get_box_mon_data + 8 + 1,
        SPECIES_COUNT,
        ROM_BASE + prof.species_table_off,
        cn_species_addr,
        prof.string_compare + 1,
        prof.string_copy + 1,
    )
    return GBMD_HOOK_CODE + pool


def build_spname_hook(prof: GameProfile, cn_species_addr: int) -> bytes:
    pool = struct.pack(
        "<8I",
        0x02200000,
        0x05E00000,
        SPECIES_COUNT,
        prof.species_name_en_lrs[0],
        prof.species_name_en_lrs[1],
        ROM_BASE + prof.species_table_off,
        cn_species_addr,
        prof.string_copy + 1,
    )
    return SPNAME_HOOK_CODE + pool


def purify_rom(orig_path: Path, cn_path: Path, out_path: Path, log_fn=print) -> dict:
    """
    将美版汉化 ROM 净化为 Display-Only（纯显示层）版本并写入 out_path。
    若该 ROM 不在支持列表或无需净化，返回 {"applied": False, "reason": ...}。
    """
    orig_id = rom_identity(orig_path)
    cn_id = rom_identity(cn_path)
    if orig_id != cn_id:
        return {"applied": False, "reason": f"identity 不一致 ({orig_id} vs {cn_id})"}
    if orig_id not in PROFILES:
        return {
            "applied": False,
            "reason": f"{orig_id} 不在 Display-Only 内置支持列表（当前支持: {', '.join(PROFILES)}）",
        }

    prof = PROFILES[orig_id]
    orig = orig_path.read_bytes()
    rom = bytearray(cn_path.read_bytes())

    # 若 gSpeciesNames 未被汉化修改，说明可能已是 Display-Only 版本
    sp_s = prof.species_table_off
    sp_e = sp_s + SPECIES_TABLE_SIZE
    if rom[sp_s:sp_e] == orig[sp_s:sp_e]:
        return {"applied": False, "reason": f"{orig_id} 的 gSpeciesNames 与原版一致，无需 Display-Only 净化"}

    # 校验 GetBoxMonData 入口未被破坏
    gbmd_off = prof.get_box_mon_data - ROM_BASE
    if rom[gbmd_off : gbmd_off + 8] != EXPECTED_GBMD_PROLOGUE:
        raise RuntimeError(
            f"{orig_id} 的 GetBoxMonData (0x{prof.get_box_mon_data:08X}) 已被其他代码修改，无法安全注入 Display-Only Hook"
        )

    # 1. 分配空闲空间
    alloc_off = find_free_ff_space(rom, SPECIES_TABLE_SIZE + 512, align=16)
    cn_species_off = alloc_off
    cn_species_addr = ROM_BASE + cn_species_off
    gbmd_hook_off = (cn_species_off + SPECIES_TABLE_SIZE + 15) & ~15
    gbmd_hook_addr = ROM_BASE + gbmd_hook_off

    # 2. 抽离中文物种名表到空闲区
    rom[cn_species_off : cn_species_off + SPECIES_TABLE_SIZE] = rom[sp_s:sp_e]

    # 3. 还原所有写存档源表
    restored = []
    for label, start, length in prof.restore_ranges:
        changed = rom[start : start + length] != orig[start : start + length]
        rom[start : start + length] = orig[start : start + length]
        restored.append(f"{label}({length}B{'*' if changed else ''})")

    # 4. 重定向纯显示 gSpeciesNames 指针
    en_ptr = struct.pack("<I", ROM_BASE + prof.species_table_off)
    cn_ptr = struct.pack("<I", cn_species_addr)
    repointed = 0
    if prof.display_species_ptr_refs:
        for addr in prof.display_species_ptr_refs:
            off = addr - ROM_BASE
            if rom[off : off + 4] == en_ptr:
                rom[off : off + 4] = cn_ptr
                repointed += 1
    else:
        keep_set = set(prof.keep_en_species_ptr_refs)
        scan_end = min(len(orig), len(rom)) - 4
        for off in range(0, scan_end, 4):
            addr = ROM_BASE + off
            if addr in keep_set:
                continue
            if orig[off : off + 4] == en_ptr and rom[off : off + 4] == en_ptr:
                rom[off : off + 4] = cn_ptr
                repointed += 1

    # 5. 将非显示/比较/起名/写回的 MON_DATA_NICKNAME 参数 0x02 -> 0x82
    patched_raw = 0
    for bl_addr, desc in prof.raw_nickname_bl_sites:
        bl_off = bl_addr - ROM_BASE
        found = None
        for back in (2, 4, 6, 8):
            if struct.unpack_from("<H", rom, bl_off - back)[0] == 0x2102:
                found = bl_off - back
                break
        if found is None:
            raise RuntimeError(f"{orig_id}: 未在 {desc} (0x{bl_addr:08X}) 前找到 movs r1, #2")
        struct.pack_into("<H", rom, found, 0x2182)
        patched_raw += 1

    # 6. 写入 GetBoxMonData Hook + GetSpeciesName Hook
    gbmd_code = build_gbmd_hook(prof, cn_species_addr)
    rom[gbmd_hook_off : gbmd_hook_off + len(gbmd_code)] = gbmd_code
    rom[gbmd_off : gbmd_off + 8] = struct.pack("<HHI", 0x4B00, 0x4718, gbmd_hook_addr | 1)

    sp_hook_off = (gbmd_hook_off + len(gbmd_code) + 15) & ~15
    sp_hook_addr = ROM_BASE + sp_hook_off
    sp_code = build_spname_hook(prof, cn_species_addr)
    rom[sp_hook_off : sp_hook_off + len(sp_code)] = sp_code
    sp_entry_off = prof.get_species_name - ROM_BASE
    rom[sp_entry_off : sp_entry_off + 8] = struct.pack("<HHI", 0x4B00, 0x4718, sp_hook_addr | 1)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(rom)

    info = {
        "applied": True,
        "identity": orig_id,
        "title": prof.title,
        "cn_species_addr": f"0x{cn_species_addr:08X}",
        "gbmd_hook_addr": f"0x{gbmd_hook_addr:08X}",
        "spname_hook_addr": f"0x{sp_hook_addr:08X}",
        "restored": restored,
        "repointed_display_refs": repointed,
        "raw_nickname_sites": patched_raw,
    }
    log_fn(f"==> [Display-Only v3] 已净化 {prof.title} ({orig_id}):")
    log_fn(f"    中文物种表 @ 0x{cn_species_addr:08X}, Hook @ 0x{gbmd_hook_addr:08X} / 0x{sp_hook_addr:08X}")
    log_fn(f"    已还原写存档源表: {', '.join(restored)}")
    log_fn(f"    纯显示指针重定向: {repointed} 处 | Raw 写回/比较保护: {patched_raw} 处")
    return info


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="美版汉化 ROM -> Display-Only 净化工具 (slot2patch v3)")
    ap.add_argument("--orig", required=True, help="原版美版 .gba")
    ap.add_argument("--cn", required=True, help="美版汉化 .gba")
    ap.add_argument("--out", required=True, help="输出净化后 .gba")
    args = ap.parse_args(argv)
    res = purify_rom(Path(args.orig), Path(args.cn), Path(args.out))
    if not res["applied"]:
        print(f"未执行净化: {res['reason']}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
