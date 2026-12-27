"""Rebind retail runtime table callbacks to native recovered symbols."""

import argparse
import csv
import hashlib
import json
import re
import struct
from pathlib import Path


RENAME_SYMBOLS = json.loads(
    Path(__file__).with_name("symbol_renames.json").read_text(encoding="utf-8")
)
RENAME_PATTERN = re.compile(
    r"(?<![A-Za-z0-9_])(?:"
    + "|".join(re.escape(name) for name in sorted(RENAME_SYMBOLS, key=len, reverse=True))
    + r")(?![A-Za-z0-9_])"
)


def rename_generated(code):
    return RENAME_PATTERN.sub(lambda match: RENAME_SYMBOLS[match.group()], code)


TABLE_SHA256 = "c63e6fbe0687f576ca961b4fb349eb84af5aeb947b1af03131661511fcd0cfac"
RECORDS = 401
STATE_COUNT = 90
PLAYER_SHA256 = "99a616e4ce04ed39df12be2b11ebe93e48749c1d1b1c1ccd328bed1d2316f932"
STATE_NAMES_SHA256 = "6f840a211a1897341fc2fcf5677a6e9fdfe78f930b628d8d3ec96a74dca42888"
STATE_NAMES_START, STATE_NAMES_END = 0x4563b0, 0x456888
STATE_TRACE_BYTES = 0x14
TILE_COUNT = 126
TILE_SHA256 = "874cee386db9d94089add7db070f1724e549e14a157d8c821f07efea35604482"
SCRIPT_SHA256 = "c53b5034c5556dce5cecb4fe9527db5711ca9db6f2a930256a5e0fd97abfefab"
SCRIPT_ROUTINES_SHA256 = "19af1ef070d0c4fc5d0b2f5630ce1468e05c2c80304185a694597faf8b25b4aa"
SCRIPT_ROUTINES = ("DAT_00458C90", "DAT_00458CA0", "DAT_00458CB0", "PTR_CLD_CheckCollisionNormal_00458cc0")
CORNER_SHA256 = "392043b65b80070681987a732130d7a9f38dc8f9b1af9105f01734fdbcb8eeac"
CORNER_START, CORNER_END = 0x457ee8, 0x4586a8
PLAYER_MOTION_SHA256 = "0ae7fbe76ea937af4a820c99775172d1ca9e0941df7a4f1a0ebce88099e1a2bb"
# The pinned PE has no relocation entries within these spans.
PLAYER_MOTION_SPANS = ((0x4586a8, 0x458a60), (0x45a6d8, 0x45a6e0), (0x45a710, 0x45aad8), (0x45aaec, 0x45ab68))
PLAYER_MOTION_LABELS = """
DAT_004586a8 D_004586C0 DAT_004586c0 DAT_004586d8 DAT_004586dc D_00458758 DAT_00458758
DAT_00458798 DAT_0045879C DAT_004587A0 DAT_004587A4 DAT_004587D8 D_004587DC
DAT_00458898 DAT_004588d0 DAT_004588D8 DAT_00458910 D_00458960 DAT_00458980 DAT_00458984 DAT_00458988
DAT_0045898c DAT_004589d0 DAT_004589d4
DAT_0045a6d8 DAT_0045a6dc DAT_0045A710 D_0045A790 DAT_0045A7D8 DAT_0045a890 DAT_0045a950
DAT_0045aa10 DAT_0045AA30 D_0045AA40 D_0045AA50 D_0045AA60 DAT_0045AA70
gPlayerTurnFrameIndices_0045aa80 s_GOB_KeepOutOfTiles_ERROR_0045aa9c DAT_0045AAEC DAT_0045ab14 D_0045AB38
""".split()
OBJECT_RUNTIME_SHA256 = "aaf9cc0bf9f80bc7a51e17847815a137edccb9686a5a880a68b531ada68ee71d"
# The gaps omit existing definitions and the two object callbacks at 0x458ed4.
OBJECT_RUNTIME_SPANS = ((0x458e28, 0x458ed4), (0x458edc, 0x458ee0), (0x458f14, 0x458f78),
                        (0x458fe8, 0x459118), (0x4592b0, 0x4593b8), (0x45b068, 0x45b098),
                        (0x45b0b0, 0x45b0d8))
OBJECT_RUNTIME_LABELS = """
s_REMOVING_OBJECT_00458e28 DAT_00458e3c D_00458E4C DAT_00458E6C DAT_00458E84 DAT_00458edc
s_ERROR______FREEING_ALL_OBJECTS__L_00458f14 s_landeddist_ld_old_ld_00458f48 DAT_00458f68
DAT_00458FE8 DAT_00459018 DAT_00459048 DAT_0045904c DAT_00459050 DAT_00459054
DAT_00459058 DAT_0045905c D_00459060 DAT_0045907c D_00459080 DAT_00459084 DAT_004590b0 DAT_004590e4
DAT_004592b0 DAT_004592b8 DAT_00459338 DAT_00459398
D_0045B068 DAT_0045b08c DAT_0045b090 DAT_0045b0b0 _DAT_0045b0b0
""".split()
OBJECT_EFFECTS_SHA256 = "22abda1a47aa9426065494e3f2e16f1d3f1bd0c7b856aa8d00c952047fd9b325"
OBJECT_EFFECTS_SPANS = ((0x453510, 0x454f50), (0x455e5c, 0x455eac), (0x45b268, 0x45b570),
                        (0x45b5e8, 0x45b5f0), (0x45b628, 0x45b808), (0x45c960, 0x45c990),
                        (0x45fb10, 0x45fe30))
OBJECT_EFFECTS_LABELS = """
D_00453510 s_Load_Level_ld_00455e5c FUN_00455E70 FUN_00455E90 FUN_00455E9C
DAT_0045b268 gObjectEffectPaletteHeader_0045b2e0 D_0045B2E4 D_0045B328 DAT_0045b5e8 DAT_0045b5ec
_DAT_0045B628 D_0045B6A8 D_0045B6C4 D_0045B6E0 D_0045B6FC D_0045B718 D_0045B72C
s_Bad_Contour_in_Object_Type___ld__0045b750 DAT_0045b798 DAT_0045b7a0 DAT_0045b7a4
DAT_0045b7a8 DAT_0045b7ac DAT_0045b7b0 DAT_0045b7b4 DAT_0045b7b8 DAT_0045b7c0
DAT_0045b7cc DAT_0045b7d0 DAT_0045b7d8_framecount_
FUN_0045C960 DAT_0045c988 gHuntDiveCoordinates_0045fb10
""".split()
OBJECT_PALETTES_SHA256 = "c05f75bfc4a56a7cc3607a5b1ee49789d46d719630d3f85a22e801a9ca13b07e"
COLLISION_EFFECTS_SHA256 = "bb5a8bac0c51b8169f6485c4c5912a6f89bcd1b0fcedf86e8f84cae7682337bb"
PICKUP_SELECTORS = (("gPickupContactSelector", 178), ("gPickupPowerSelector", 177),
                    ("gPickupCompletionSelector", 177))
COLLISION_EFFECTS_BASE, COLLISION_EFFECTS_END = 0x456888, 0x456af0
COLLISION_PALETTE_TABLE = 0x456ac8
VOICE_SHA256 = "43814e62833776b295060cde50f000dc490667084406a2263d25fb7be8735595"
VOICE_CLIPS, VOICE_POINTERS, VOICE_END = 0x4598b8, 0x459f30, 0x45a10c
SELECTOR_SHA256 = "f324b13e63ac6b509bc14650b12b7062791e6d496194dc21b878c0685adb34e5"
SELECTOR_BASE, SELECTOR_END = 0x45a1d4, 0x45a5c4
MENU_GRAPHICS_SHA256 = "581517b24f8240082409ee3ee593fa43f80ce15b646078fae4b2eede00458ef6"
PAUSE_BYTES = 138 * 27 * 2
STATIC_START, STATIC_END = 0x460258, 0x460710
TITLE_SHA256 = "24109cc0569ffaefc03596eeb474719dea062c99283d94b2b8d1e8b1b103e60b"
TITLE_BASE, TITLE_END, TITLE_COLORS = 0x455f64, 0x4560e8, 16
PASSWORD_BASE, PASSWORD_END = 0x45aba8, 0x45acc0
PLAYER_EFFECT_SHA256 = "2e4fbed55cd4b1430e0cf7a4a04a60f80edff2e34850234d76eeb1394cff40f2"
PLAYER_EFFECT_BASE, PLAYER_EFFECT_END = 0x458a60, 0x458c78
BUBBLE_MOTION_BASE, BUBBLE_MOTION_END = 0x45a6f8, 0x45a710
BREAKABLE_BASE, BREAKABLE_END = 0x459118, 0x4592b0
HUB_TV_SHA256 = "fff546e10a66136a4840aa4e255538abfa153385745ceaddfe009dfb8edd5dc6"
HUB_TV_SPANS = ((0x45acc8, 0x45add0), (0x45adf8, 0x45ae78), (0x45aed4, 0x45af24))
RESULTS_UI_SHA256 = "1f1748f504e812f921bdb72db3b53b7013f72bf6d5f02b122dbbb2e2deeb85ae"
RESULTS_UI_SPANS = ((0x4560f0, 0x4561c8), (0x456208, 0x4562a8))
ENCOUNTER_MOTION_SHA256 = "14382800683cef02f0fe6939712e50978fac5687ab088855bee675daccc2627a"
ENCOUNTER_MOTION_SPANS = ((0x45c990, 0x45ca38), (0x45f200, 0x45fb0c), (0x45ff10, 0x460028))
# Only fields consumed as native scalars are decoded. Strings, byte selectors and
# serialized palette headers/colors retain their little-endian representation.
RUNTIME_NATIVE_SCALARS = (
    (0x453510, 0x454f50, 2),  # Window color-keyed bitmap.
    (0x456160, 0x4561c8, 4),  # Results VoiceAnim records.
    (0x456208, 0x45624c, 4),
    (0x456b08, 0x457378, 4),  # Six player state arrays.
    (0x457ee8, 0x4588d0, 4),  # Corner and player motion.
    (0x4588d8, 0x458b90, 4),  # Skip the eight byte-sized remote masks.
    (0x458edc, 0x458ee0, 4),
    (0x459048, 0x459080, 4),  # Remote mask at 0x459080 is byte-addressed.
    (0x459118, 0x4591cc, 4),
    (0x4592b0, 0x4593b8, 4),
    (0x45a6d8, 0x45a6e0, 4),
    (0x45a6f8, 0x45aa70, 4),
    (0x45aa80, 0x45aa9c, 4),
    (0x45acc8, 0x45add0, 4),
    (0x45ae18, 0x45ae78, 4),  # Remote labels before this remain bytes.
    (0x45b08c, 0x45b098, 4),
    (0x45b0b0, 0x45b0d8, 4),
    (0x45b268, 0x45b2e0, 4),
    (0x45b328, 0x45b3a8, 4),  # Eight four-word spark records; strings follow.
    (0x45b5e8, 0x45b5f0, 4),
    (0x45b628, 0x45b6a8, 4),
    (0x45b798, 0x45b808, 4),
    (0x45c960, 0x45c9dc, 4),
    (0x45f200, 0x45fe30, 4),
    (0x45ff10, 0x45ffb8, 4),
    (0x45ffd4, 0x460028, 4),
) + tuple(
    (0x4560f4 + i * 12, 0x4560fc + i * 12, 4)
    for i in range(8)  # Four name bytes, then two native fields in each remap row.
)
CORNER_LABELS = """
DAT_00457EE8 FUN_00457F28 DAT_00457F68 DAT_00457F6C DAT_00457fe8 DAT_00457FEC DAT_00458068
DAT_004580a8 DAT_004580A8 DAT_00458148 DAT_0045814C DAT_004581c8 D_00458208 DAT_00458208
DAT_004582a8 DAT_004582A8 DAT_004582AC DAT_00458328 DAT_00458368 DAT_0045836c D_004583E8
DAT_004583e8 DAT_00458488 DAT_0045848c DAT_00458508 DAT_00458548 DAT_004585E8 DAT_004585EC FUN_00458668
""".split()
SCRIPT_SECTIONS = {
    "script-native": (0, 86, ("gScriptNativeFunctionTable_00458cd0",)),
    "script-events": (86, 27, ("gEventHandlersByNumber_0045f00c",)),
    "script-globals": (113, 89, ("D_0045B808", "FUN_0045B808")),
}
SCRIPT_GLOBAL_NAMES = """
DAT_004A2AC8 DAT_00456AF0 DAT_00456AF4 DAT_00456AF8 DAT_004A2964 DAT_00455C3C DAT_004A2994
CAMERA_XPos_004a2a38 CAMERA_YPos_004a2a1c DAT_004A2948 DAT_004A2A7C gInputBits_004a02c8
DAT_004A2804 DAT_004A284C FUN_004A2870 DAT_004A2800 DAT_004A287C DAT_004A27BC DAT_004A27CC
DAT_004A27C8 DAT_004A27C0 DAT_004A27C4 DAT_004A27D0 FUN_004A23C4 DAT_004A281C DAT_00456AFC
DAT_00456B00 DAT_004a2884 DAT_004A2A90 DAT_004A2940 DAT_00458c78_ButtonUnk10 DAT_00458C7C
DAT_004A27F8 DAT_004a282c_startxPos DAT_004A2830 DAT_00458C80 DAT_00458C84 DAT_00455B9C
DAT_00455BA0 DAT_00455BA4 DAT_00455BA8 DAT_00455BAC DAT_00455BB0 DAT_00455BB4 DAT_00455BB8
DAT_00455BBC DAT_00455BC0 DAT_00455BC4 DAT_00455BC8 DAT_00455BCC DAT_00455BD0 D_00455BD4
D_00455BD8 D_00455BDC D_00455BE0 DAT_004a2808_Flies DAT_004A02CC FUN_0045ACC0 DAT_00458C88
DAT_004A2ACC DAT_004A2A20 DAT_004A2950 DAT_004A2B04 DAT_004A2A24 DAT_00455C48 DAT_004593bc
DAT_004593c0 DAT_004593c4 DAT_004593c8 DAT_00455B8C DAT_00455B90 GEX_pGlob_004a2ad4
PTR_004a2a10 DAT_004A2A04 gBonusLevelState@0x004a29a0 DAT_004A2AC0 DAT_004A2AA0 DAT_004A27FC DAT_0045A6D0
DAT_0045a6d4 DAT_004a023c DAT_004A2ABC DAT_004A293C DAT_004A2978 DAT_00458c8c DAT_00455C4C
FUN_004A2970 DAT_004A27E4 DAT_00456b04
""".split()


def generate(data, inventory, source_root, kind):
    object_row = struct.Struct("<6I")
    tile_row = struct.Struct("<8I")
    if kind == "objects":
        expected_size, expected_hash = RECORDS * object_row.size, TABLE_SHA256
    elif kind == "tiles":
        expected_size, expected_hash = TILE_COUNT * tile_row.size, TILE_SHA256
    elif kind in SCRIPT_SECTIONS:
        expected_size = sum(count for _, count, _ in SCRIPT_SECTIONS.values()) * 4
        expected_hash = SCRIPT_SHA256
    elif kind == "script-routines":
        expected_size, expected_hash = len(SCRIPT_ROUTINES) * 16, SCRIPT_ROUTINES_SHA256
    elif kind == "corner-motion":
        expected_size, expected_hash = CORNER_END - CORNER_START, CORNER_SHA256
    elif kind == "player-motion":
        expected_size = sum(end - start for start, end in PLAYER_MOTION_SPANS)
        expected_hash = PLAYER_MOTION_SHA256
    elif kind == "object-runtime":
        expected_size = sum(end - start for start, end in OBJECT_RUNTIME_SPANS)
        expected_hash = OBJECT_RUNTIME_SHA256
    elif kind == "object-effects":
        expected_size = sum(end - start for start, end in OBJECT_EFFECTS_SPANS)
        expected_hash = OBJECT_EFFECTS_SHA256
    elif kind == "object-palettes":
        expected_size, expected_hash = 0x45b268 - 0x45b154, OBJECT_PALETTES_SHA256
    elif kind == "collision-effects":
        expected_size = sum(count for _, count in PICKUP_SELECTORS) + COLLISION_EFFECTS_END - COLLISION_EFFECTS_BASE + 8
        expected_hash = COLLISION_EFFECTS_SHA256
    elif kind == "voice-situations":
        expected_size, expected_hash = VOICE_END - VOICE_CLIPS, VOICE_SHA256
    elif kind == "level-selector":
        expected_size, expected_hash = SELECTOR_END - SELECTOR_BASE, SELECTOR_SHA256
    elif kind == "menu-graphics":
        expected_size, expected_hash = PAUSE_BYTES + STATIC_END - STATIC_START, MENU_GRAPHICS_SHA256
    elif kind == "title-data":
        expected_size = TITLE_END - TITLE_BASE + TITLE_COLORS * 4 + PASSWORD_END - PASSWORD_BASE
        expected_hash = TITLE_SHA256
    elif kind == "player-effects":
        expected_size = (PLAYER_EFFECT_END - PLAYER_EFFECT_BASE + BUBBLE_MOTION_END - BUBBLE_MOTION_BASE
                         + BREAKABLE_END - BREAKABLE_BASE)
        expected_hash = PLAYER_EFFECT_SHA256
    elif kind == "hub-tv":
        expected_size = sum(end - start for start, end in HUB_TV_SPANS)
        expected_hash = HUB_TV_SHA256
    elif kind == "results-ui":
        expected_size = sum(end - start for start, end in RESULTS_UI_SPANS)
        expected_hash = RESULTS_UI_SHA256
    elif kind == "encounter-motion":
        expected_size = sum(end - start for start, end in ENCOUNTER_MOTION_SPANS)
        expected_hash = ENCOUNTER_MOTION_SHA256
    elif kind == "state-names":
        expected_size = STATE_NAMES_END - STATE_NAMES_START + STATE_COUNT * 4 + STATE_TRACE_BYTES
        expected_hash = STATE_NAMES_SHA256
    else:
        expected_size, expected_hash = 8 * STATE_COUNT * 4, PLAYER_SHA256
    if len(data) != expected_size or hashlib.sha256(data).hexdigest() != expected_hash:
        raise ValueError(f"{kind} table is not from the supported retail revision")

    callbacks = {}
    with inventory.open(encoding="utf-8", newline="") as file:
        for row in csv.DictReader(file, delimiter="\t"):
            address = int(row["address"], 16)
            if address in callbacks:
                raise ValueError(f"duplicate inventory address {address:#x}")
            callbacks[address] = row

    lines = [
        "#define GEX_ASM_STRING_IMPL(value) #value",
        "#define GEX_ASM_STRING(value) GEX_ASM_STRING_IMPL(value)",
        "#define GEX_ASM_SYMBOL(name) GEX_ASM_STRING(__USER_LABEL_PREFIX__) #name",
        "#ifdef __wasm__",
        '#define GEX_ASM_SIZE(name) ".size " GEX_ASM_SYMBOL(name) ", . - " GEX_ASM_SYMBOL(name) "\\n"',
        "#else",
        '#define GEX_ASM_SIZE(name) ""',
        "#endif",
        "",
        "asm(",
        '    ".data\\n.balign 4\\n"',
    ]

    open_labels = []
    emitted_data = False

    def flush_sizes():
        nonlocal emitted_data
        for open_name in open_labels:
            lines.append(f"    GEX_ASM_SIZE({open_name})")
        open_labels.clear()
        emitted_data = False

    def label(name):
        if emitted_data:
            flush_sizes()
        lines.append(f'    ".globl " GEX_ASM_SYMBOL({name}) "\\n"')
        lines.append(f'    GEX_ASM_SYMBOL({name}) ":\\n"')
        open_labels.append(name)

    def words(values):
        nonlocal emitted_data
        if values:
            emitted_data = True
        lines.append('    ".long ' + ", ".join(f"{word:#x}" for word in values) + '\\n"')

    def byte_block(values):
        nonlocal emitted_data
        if values:
            emitted_data = True
        for i in range(0, len(values), 32):
            lines.append('    ".byte ' + ", ".join(str(byte) for byte in values[i:i + 32]) + '\\n"')

    def labeled_spans(spans, labels):
        offset = 0
        for start, end in spans:
            group = [(addr, name) for addr, name in labels if start <= addr < end]
            if not group or group[0][0] != start:
                raise ValueError(f"{kind}: unlabeled span at {start:#x}")
            for (addr, name), (limit, _) in zip(group, (*group[1:], (end, ""))):
                label(name)
                byte_block(data[offset + addr - start:offset + limit - start])
            offset += end - start

    def relocation(name):
        nonlocal emitted_data
        emitted_data = True
        lines.append(f'    ".long " GEX_ASM_SYMBOL({name}) "\\n"')

    def reference(address, location):
        if not address:
            words([0])
            return
        callback = callbacks.get(address)
        if not callback:
            raise ValueError(f"{location}: unknown callback {address:#x}")
        name, source = callback["name"], callback["source"]
        if not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII) or not (
            source_root / source
        ).is_file():
            raise ValueError(f"{location}: no usable source for callback {address:#x}")
        relocation(name)

    if kind == "script-native":
        offset, count, labels = SCRIPT_SECTIONS[kind]
        entries = struct.unpack_from(f"<{count}I", data, offset * 4)
        names = []
        for index, address in enumerate(entries):
            row = callbacks.get(address)
            if not row or not (source_root / row["source"]).is_file():
                raise ValueError(f"script callback {index}: unknown source {address:#x}")
            name = row["name"]
            if not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII):
                raise ValueError(f"script callback {index}: invalid symbol")
            names.append(name)
        output = ['#include "gex/engine/script_native.h"', 'extern "C" {']
        output.extend(f"unsigned char* {name}(unsigned char*, void*);" for name in dict.fromkeys(names))
        output.append(f"extern gex::ScriptNative const {labels[0]}[gex::script_native_count] = {{")
        output.extend(f"    &{name}," for name in names)
        output.extend(["};", "}"])
        return rename_generated("\n".join(output) + "\n")

    if kind == "objects":
        rows = list(object_row.iter_unpack(data))
        decls = []
        entries = []
        for index, row in enumerate(rows):
            ptrs = []
            for address in row[:4]:
                if not address:
                    ptrs.append("nullptr")
                    continue
                callback = callbacks.get(address)
                if not callback:
                    raise ValueError(f"object {index}: unknown callback {address:#x}")
                name, source = callback["name"], callback["source"]
                if not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII) or not (
                    source_root / source
                ).is_file():
                    raise ValueError(f"object {index}: no usable source for callback {address:#x}")
                if name not in decls:
                    decls.append(name)
                ptrs.append(f"reinterpret_cast<void*>(&{name})")
            entries.append(f"    {{ {', '.join(ptrs)}, {row[4]:#010x}u, {row[5]:#010x}u }},")
        output = ['#include "gex/game/object_definitions.h"', 'extern "C" {']
        output.extend(f"void {name}();" for name in decls)
        output.append(f"extern const gex::ObjectDefinition FUN_0045CA38[{len(rows)}] = {{")
        output.extend(entries)
        output.append("};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "tiles":
        rows = list(tile_row.iter_unpack(data))
        decls = []
        entries = []
        legacy_words = []
        for index, row in enumerate(rows):
            handlers = []
            for column, address in enumerate(row[2:], start=2):
                if not address:
                    handlers.append("nullptr")
                    continue
                callback = callbacks.get(address)
                if not callback:
                    raise ValueError(f"tile {index} column {column}: unknown callback {address:#x}")
                name, source = callback["name"], callback["source"]
                if not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII) or not (
                    source_root / source
                ).is_file():
                    raise ValueError(f"tile {index} column {column}: no usable source for callback {address:#x}")
                if name not in decls:
                    decls.append(name)
                handlers.append(f"reinterpret_cast<gex::TileHandler>(&{name})")
            entries.append(
                f"    {{ {row[0]:#010x}u, {row[1]:#010x}u, {{ {', '.join(handlers)} }} }},"
            )
            legacy_words.append(f"    {row[0]:#010x}u, {row[1]:#010x}u, 0u, 0u, 0u, 0u, 0u, 0u,")
        output = ['#include "gex/game/tile_attributes.h"', 'extern "C" {']
        output.extend(f"void {name}();" for name in decls)
        output.append(f"extern const gex::TileAttribute gex_tile_attributes_0045b9a0[{len(rows)}] = {{")
        output.extend(entries)
        output.append("};")
        output.append(f"extern const uint32_t D_0045B9A0[{len(rows) * 8}] = {{")
        output.extend(legacy_words)
        output.append("};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "script-routines":
        rows = list(struct.iter_unpack("<4I", data))
        decls = []
        output = ['extern "C" {']
        tables = []
        for name, row in zip(SCRIPT_ROUTINES, rows):
            ptrs = []
            for index, address in enumerate(row):
                if not address:
                    ptrs.append("nullptr")
                    continue
                callback = callbacks.get(address)
                if not callback:
                    raise ValueError(f"{name} slot {index}: unknown callback {address:#x}")
                cname, source = callback["name"], callback["source"]
                if not re.fullmatch(r"[a-zA-Z_]\w*", cname, re.ASCII) or not (
                    source_root / source
                ).is_file():
                    raise ValueError(f"{name} slot {index}: no usable source for callback {address:#x}")
                if cname not in decls:
                    decls.append(cname)
                ptrs.append(f"reinterpret_cast<void*>(&{cname})")
            tables.append(f"extern void* const {name}[4] = {{ {', '.join(ptrs)} }};")
        output.extend(f"void {cname}();" for cname in decls)
        output.extend(tables)
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind in SCRIPT_SECTIONS:
        offset, count, labels = SCRIPT_SECTIONS[kind]
        row = struct.unpack_from(f"<{count}I", data, offset * 4)
        if kind == "script-globals":
            globals_by_address = {}
            for entry in SCRIPT_GLOBAL_NAMES:
                if "@" in entry:
                    name, addr_str = entry.split("@", 1)
                    globals_by_address[int(addr_str, 16)] = name
                else:
                    globals_by_address[int(re.search(r"(?<=_)004[0-9a-fA-F]{5}(?=_|$)", entry)[0], 16)] = entry
            if len(globals_by_address) != count or globals_by_address.keys() != set(row):
                raise ValueError("script table references an unrecognized or duplicate global")
            output = ['extern "C" {']
            for name in dict.fromkeys(globals_by_address.values()):
                output.append(f"extern int {name};")
            output.append(f"extern void* const {labels[0]}[{count}] = {{")
            output.extend(f"    &{globals_by_address[address]}," for address in row)
            output.append("};")
            output.append("}")
            return rename_generated("\n".join(output) + "\n")
        decls = []
        ptrs = []
        for index, address in enumerate(row):
            if not address:
                ptrs.append("nullptr")
                continue
            callback = callbacks.get(address)
            if not callback:
                raise ValueError(f"{kind} slot {index}: unknown callback {address:#x}")
            cname, source = callback["name"], callback["source"]
            if not re.fullmatch(r"[a-zA-Z_]\w*", cname, re.ASCII) or not (
                source_root / source
            ).is_file():
                raise ValueError(f"{kind} slot {index}: no usable source for callback {address:#x}")
            if cname not in decls:
                decls.append(cname)
            ptrs.append(f"reinterpret_cast<void*>(&{cname})")
        output = ['extern "C" {']
        output.extend(f"void {cname}();" for cname in decls)
        output.append(f"extern void* const {labels[0]}[{count}] = {{")
        output.extend(f"    {ptr}," for ptr in ptrs)
        output.append("};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "corner-motion":
        labels = {}
        for name in CORNER_LABELS:
            labels.setdefault(int(name.rsplit("_", 1)[1], 16), []).append(name)
        addresses = sorted(set(labels) | {CORNER_END})
        for start, end in zip(addresses, addresses[1:]):
            for name in labels[start]:
                label(name)
            for offset in range(start, end, 32):
                count = min(32, end - offset) // 4
                words(struct.unpack_from(f"<{count}I", data, offset - CORNER_START))
    elif kind == "player-motion":
        labeled_spans(PLAYER_MOTION_SPANS, tuple(
            (int(name.rsplit("_", 1)[1], 16), name) for name in PLAYER_MOTION_LABELS
        ))
    elif kind == "object-runtime":
        labeled_spans(OBJECT_RUNTIME_SPANS, tuple(
            (int(name.rsplit("_", 1)[1], 16), name) for name in OBJECT_RUNTIME_LABELS
        ))
    elif kind == "object-effects":
        labeled_spans(OBJECT_EFFECTS_SPANS, tuple(
            (int(re.search(r"_0045([0-9a-f]{4})", name, re.I)[0][1:], 16), name)
            for name in OBJECT_EFFECTS_LABELS
        ))
    elif kind == "object-palettes":
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        output = ['extern "C" {',
                  f"static const unsigned char gAnimatedObjectPaletteData[] = {{ {byte_init(data[4:0xbc])} }};",
                  "extern const unsigned char* const gAnimatedObjectPalettes[1] = { gAnimatedObjectPaletteData };",
                  "struct alignas(4) GexObject94OverlayPalette {",
                  "    unsigned char header[4];",
                  "    unsigned char colors[32];",
                  "};",
                  f"static GexObject94OverlayPalette gObject94OverlayPaletteAStorage = {{ {{ {byte_init(data[0xc4:0xc8])} }}, {{ {byte_init(data[0xc8:0xe8])} }} }};",
                  f"static GexObject94OverlayPalette gObject94OverlayPaletteBStorage = {{ {{ {byte_init(data[0xec:0xf0])} }}, {{ {byte_init(data[0xf0:0x110])} }} }};",
                  "extern unsigned char* const gObject94OverlayPaletteA = gObject94OverlayPaletteAStorage.colors;",
                  "extern unsigned char* const gObject94OverlayPaletteB = gObject94OverlayPaletteBStorage.colors;",
                  "}"]
        return rename_generated("\n".join(output) + "\n")
    elif kind == "collision-effects":
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        output = ['extern "C" {']
        offset = 0
        for name, count in PICKUP_SELECTORS:
            output.append(f"extern const unsigned char {name}[{count}] = {{ {byte_init(data[offset:offset + count])} }};")
            offset += count
        lookup_end = 0x456998 - COLLISION_EFFECTS_BASE
        table = offset + COLLISION_PALETTE_TABLE - COLLISION_EFFECTS_BASE
        output.append(f"extern const unsigned char DAT_00456888[] = {{ {byte_init(data[offset:offset + lookup_end])} }};")
        palettes = data[offset + lookup_end:table]
        output.append(f"unsigned char DAT_00456998[] = {{ {byte_init(palettes)} }};")
        ptrs = []
        for address, in struct.iter_unpack("<I", data[table:table + 16]):
            if not (0x456998 <= address < COLLISION_PALETTE_TABLE and address % 4 == 0):
                raise ValueError(f"{kind}: invalid palette address {address:#x}")
            ptrs.append(f"DAT_00456998 + {address - 0x456998}")
        output.append(f"extern unsigned char* const PTRDAT_00456ac8[4] = {{ {', '.join(ptrs)} }};")
        tail = struct.unpack("<2I", data[-8:])
        output.append(f"extern const unsigned int DAT_00457ee0[2] = {{ {tail[0]:#x}u, {tail[1]:#x}u }};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "voice-situations":
        clip_bytes = VOICE_POINTERS - VOICE_CLIPS
        clips = [w for (w,) in struct.iter_unpack("<H", data[:clip_bytes])]
        ptrs = []
        for slot, (address,) in enumerate(struct.iter_unpack("<I", data[clip_bytes:])):
            if not address:
                ptrs.append("nullptr")
            else:
                offset = address - VOICE_CLIPS
                if offset < 0 or offset >= clip_bytes or offset % 2:
                    raise ValueError(f"voice situation {slot}: invalid clip pointer {address:#x}")
                for (clip,) in struct.iter_unpack("<H", data[offset:clip_bytes]):
                    if not clip:
                        break
                    if not 0x30 <= clip < 0x204:
                        raise ValueError(f"voice situation {slot}: invalid clip {clip}")
                else:
                    raise ValueError(f"voice situation {slot}: no end marker")
                ptrs.append(f"gVoiceClipsData + {offset // 2}")
        output = ['#include <cstdint>', 'extern "C" {',
                  f"static const uint16_t gVoiceClipsData[{len(clips)}] = {{ {', '.join(f'{c:#x}' for c in clips)} }};",
                  f"extern const uint16_t* const D_00459F30[{len(ptrs)}] = {{ {', '.join(ptrs)} }};",
                  "}"]
        return rename_generated("\n".join(output) + "\n")
    elif kind == "level-selector":
        tables = {0x45a408: 10, 0x45a458: 36}
        string_end = min(tables) - SELECTOR_BASE
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        output = ['#include <cstdint>',
                  'struct SelectorEntry { const char* name; uint32_t level; };',
                  'extern "C" {',
                  f"static const char gSelectorStrings[{string_end}] = {{ {byte_init(data[:string_end])} }};"]
        for address, count in tables.items():
            entries = []
            for index in range(count):
                name, level = struct.unpack_from("<2I", data, address - SELECTOR_BASE + index * 8)
                if index + 1 == count:
                    if name or level:
                        raise ValueError(f"level selector {address:#x}: missing end marker")
                    entries.append("{ nullptr, 0u }")
                else:
                    offset = name - SELECTOR_BASE
                    if not (0 <= offset < string_end and data[offset]
                            and data.find(b"\0", offset, string_end) >= 0 and 1 <= level <= 145):
                        raise ValueError(f"level selector {address:#x}: bad entry {index}")
                    entries.append(f"{{ gSelectorStrings + {offset}, {level}u }}")
            output.append(f"static const SelectorEntry gSelector_{address:x}[{count}] = {{ {', '.join(entries)} }};")
        counts = struct.unpack_from("<2I", data, 0x45a578 - SELECTOR_BASE)
        roots = struct.unpack_from("<2I", data, 0x45a580 - SELECTOR_BASE)
        if dict(zip(roots, counts)) != tables:
            raise ValueError("level selector roots do not match the entry tables")
        output.append(f"extern const uint32_t UINT_ARRAY_0045a578[2] = {{ {counts[0]}u, {counts[1]}u }};")
        output.append(f"extern const SelectorEntry* const D_0045A580[2] = {{ {', '.join(f'gSelector_{a:x}' for a in roots)} }};")
        for name, start, end in (("STR_0045A588", 0x45a588, 0x45a5a4),
                                 ("STR_0045A5A4", 0x45a5a4, 0x45a5bc),
                                 ("STR_0045A5BC", 0x45a5bc, SELECTOR_END)):
            output.append(f"extern const char {name}[{end - start}] = {{ {byte_init(data[start - SELECTOR_BASE:end - SELECTOR_BASE])} }};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "menu-graphics":
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        def word_init(chunk):
            return ", ".join(f"{w:#010x}u" for w, in struct.iter_unpack("<I", chunk))
        output = ['#include <cstdint>', 'extern "C" {',
                  f"unsigned char D_004517F0[{PAUSE_BYTES}] = {{ {byte_init(data[:PAUSE_BYTES])} }};"]
        static = data[PAUSE_BYTES:]
        def slice_static(start, end):
            return static[start - STATIC_START:end - STATIC_START]
        output.append(f"uint32_t DAT_00460258[{(0x460674 - 0x460258) // 4}] = {{ {word_init(slice_static(0x460258, 0x460674))} }};")
        output.append(f"uint32_t DAT_00460674 = {struct.unpack_from('<I', slice_static(0x460674, 0x460678))[0]:#010x}u;")
        output.append(f"uint32_t DAT_00460678[{(0x460688 - 0x460678) // 4}] = {{ {word_init(slice_static(0x460678, 0x460688))} }};")
        for addr in (0x460688, 0x4606b0, 0x4606d8):
            output.append(f"static uint32_t gStaticPalette_{addr:x}[10] = {{ {word_init(slice_static(addr, addr + 40))} }};")
        palettes = {0x460688, 0x4606b0, 0x4606d8}
        ptrs = []
        for addr in range(0x460700, 0x46070c, 4):
            value, = struct.unpack_from("<I", slice_static(addr, addr + 4))
            if value not in palettes:
                raise ValueError(f"invalid static palette reference {value:#x}")
            ptrs.append(f"gStaticPalette_{value:x}")
        output.append(f"extern uint32_t* const PTR_UINT_00460700[3] = {{ {', '.join(ptrs)} }};")
        output.append(f"uint32_t DAT_0046070c = {struct.unpack_from('<I', slice_static(0x46070c, 0x460710))[0]:#010x}u;")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "title-data":
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        str_end = 0x45601c - TITLE_BASE
        output = ['#include <cstdint>',
                  'struct TitleMenuEntry { const char* name; uint32_t value; };',
                  'extern "C" {',
                  f"static const char gTitleStrings[{str_end}] = {{ {byte_init(data[:str_end])} }};",
                  f"uint32_t DAT_0045601c_LevelMusicUnk = {struct.unpack_from('<I', data, str_end)[0]:#010x}u;",
                  f"uint32_t DAT_00456020_MusicOnUnk[{(0x456034 - 0x456020) // 4}] = {{ {', '.join(f'{w:#010x}u' for w, in struct.iter_unpack('<I', data[0x456020 - TITLE_BASE:0x456034 - TITLE_BASE]))} }};",
                  f"uint32_t DAT_00456034 = {struct.unpack_from('<I', data, 0x456034 - TITLE_BASE)[0]:#010x}u;"]
        def title_ptr(value):
            if not value:
                return "nullptr"
            offset = value - TITLE_BASE
            if not (0 <= offset < 0x456034 - TITLE_BASE and data[offset]
                    and data.find(b"\0", offset, 0x456034 - TITLE_BASE) >= 0):
                raise ValueError(f"invalid title string reference {value:#x}")
            return f"gTitleStrings + {offset}"
        entries = []
        for addr in range(0x456038, 0x4560e0, 8):
            ptr, val = struct.unpack_from("<2I", data, addr - TITLE_BASE)
            entries.append(f"{{ {title_ptr(ptr)}, {val:#010x}u }}")
        output.append(f"extern const TitleMenuEntry D_00456038[{len(entries)}] = {{ {', '.join(entries)} }};")
        p0, p1 = struct.unpack_from("<2I", data, 0x4560e0 - TITLE_BASE)
        output.append(f"extern const char* const D_004560E0[2] = {{ {title_ptr(p0)}, {title_ptr(p1)} }};")
        colors = struct.unpack_from(f"<{TITLE_COLORS}I", data, TITLE_END - TITLE_BASE)
        output.append(f"uint32_t DAT_004561C8[11] = {{ {', '.join(f'{c:#010x}u' for c in colors[:11])} }};")
        for name, value in zip(("DAT_004561f4", "DAT_004561f8", "DAT_004561fc", "DAT_00456200", "DAT_00456204"), colors[11:]):
            output.append(f"uint32_t {name} = {value:#010x}u;")
        password = data[TITLE_END - TITLE_BASE + TITLE_COLORS * 4:]
        pass_labels = (
            (0x45aba8, "gPasswordXorMask_0045aba8"), (0x45abac, "DAT_0045abac_LevelNumberList"),
            (0x45abad, "FUN_0045ABAD"), (0x45abb8, "DAT_0045abb8_RemoteID"),
            (0x45abcc, "DAT_0045abcc_HubTVIndex"), (0x45abd0, "DAT_0045abd0_RemoteID"),
            (0x45abd8, "gPasswordCharacterSet_0045abd8"), (0x45abd8, "DAT_0045ABD8"),
            (0x45abe8, "D_0045ABE8"), (0x45abfc, "D_0045ABFC"),
            (0x45ac14, "D_0045AC14"), (0x45ac2c, "D_0045AC2C"),
            (0x45ac44, "s_stream_value_now_2x_0045ac44"),
            (0x45ac5c, "s_Error_numbits_d_too_small_for_v_0045ac5c"),
            (0x45ac88, "s_Put_value_d_d_d_2x_addr_0045ac88"), (0x45acac, "DAT_0045ACAC"),
        )
        for i, (addr, name) in enumerate(pass_labels):
            end = next((next_addr for next_addr, _ in pass_labels[i + 1:] if next_addr > addr), PASSWORD_END)
            chars = ", ".join(f"static_cast<char>({b:#04x})" for b in password[addr - PASSWORD_BASE:end - PASSWORD_BASE])
            output.append(f"extern const char {name}[{end - addr}] = {{ {chars} }};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    elif kind == "player-effects":
        labels = (
            (0x458a60, "DAT_00458a60"), (0x458a64, "DAT_00458a64"), (0x458a68, "DAT_00458a68"),
            (0x458ad8, "DAT_00458ad8"), (0x458adc, "DAT_00458adc"),
            (0x458b5c, "DAT_00458b5c"), (0x458b60, "DAT_00458b60"), (0x458b70, "DAT_00458b70"),
            (0x458b74, "DAT_00458b74"), (0x458b78, "DAT_00458b78"), (0x458b7c, "DAT_00458b7c"),
            (0x458b80, "DAT_00458b80"), (0x458b84, "DAT_00458b84"), (0x458b88, "DAT_00458b88"),
            (0x458b8c, "gPlayerBubblePIXC_00458b8c"), (0x458b90, "DAT_00458B90"),
            (0x458bb8, "s_Error_InitPlayerSideInside90Tran_00458bb8"),
            (0x458be4, "s_Bad_Initial_Side_Stick_Angle_00458be4"),
            (0x458c04, "DAT_00458C04"), (0x458c20, "DAT_00458c20"),
            (0x458c3c, "s_duplicate_GX_at___ld___ld__00458c3c"),
            (0x458c58, "s_ERROR__player_already_introed__00458c58"),
        )
        for (addr, name), (end, _) in zip(labels, (*labels[1:], (PLAYER_EFFECT_END, ""))):
            label(name)
            byte_block(data[addr - PLAYER_EFFECT_BASE:end - PLAYER_EFFECT_BASE])
        for addr in range(BUBBLE_MOTION_BASE, BUBBLE_MOTION_END, 4):
            label(f"D_{addr:08X}")
            words(struct.unpack_from("<I", data, PLAYER_EFFECT_END - PLAYER_EFFECT_BASE + addr - BUBBLE_MOTION_BASE))
        breakable = data[PLAYER_EFFECT_END - PLAYER_EFFECT_BASE + BUBBLE_MOTION_END - BUBBLE_MOTION_BASE:]
        labels = (
            (0x459118, "DAT_00459118"), (0x459178, "DAT_00459178"), (0x4591a0, "DAT_004591a0"),
            (0x4591c4, "DAT_004591C4"), (0x4591c8, "DAT_004591C8"), (0x4591cc, "D_004591CC"),
            (0x4591fc, "D_004591FC"), (0x459230, "D_00459230"),
            (0x459248, "D_00459248"), (0x45927c, "D_0045927C"),
        )
        for (addr, name), (end, _) in zip(labels, (*labels[1:], (BREAKABLE_END, ""))):
            label(name)
            byte_block(breakable[addr - BREAKABLE_BASE:end - BREAKABLE_BASE])
    elif kind == "hub-tv":
        labels = (
            (0x45acc8, "DAT_0045ACC8"), (0x45acd0, "DAT_0045ACD0"),
            (0x45acd0, "DAT_0045acd0_animationFrame"), (0x45acf0, "DAT_0045ACF0"),
            (0x45acf4, "DAT_0045ACF4"), (0x45acf8, "D_0045ACF8"), (0x45ad00, "DAT_0045AD00"),
            (0x45ad00, "DAT_0045ad00"), (0x45ad20, "DAT_0045AD20"), (0x45ad24, "DAT_0045AD24"),
            (0x45ad28, "D_0045AD28"), (0x45ad30, "DAT_0045AD30"), (0x45ad58, "DAT_0045AD58"),
            (0x45ad80, "DAT_0045AD80"), (0x45ada8, "DAT_0045ADA8"),
            (0x45adf8, "DAT_0045adf8"), (0x45adff, "DAT_0045adff"), (0x45ae18, "DAT_0045ae18"),
            (0x45ae58, "DAT_0045ae58"), (0x45aed4, "s_ERROR__Remote_is_not_for_TV_in_t_0045aed4"),
            (0x45af04, "s_ERROR__Couldn_t_find_GX_on_map_0045af04"),
        )
        labeled_spans(HUB_TV_SPANS, labels)
    elif kind == "results-ui":
        labeled_spans(RESULTS_UI_SPANS, (
            (0x4560f0, "D_004560F0"), (0x4560f4, "D_004560F4"), (0x4560f8, "DAT_004560F8"),
            (0x456158, "DAT_00456158"), (0x456160, "gResultsVoiceAnim_00456160"),
            (0x456168, "DAT_00456168"), (0x456208, "DAT_00456208"), (0x456220, "DAT_00456220"),
            (0x456224, "DAT_00456224"), (0x456228, "DAT_00456228"), (0x45624c, "D_0045624C"),
            (0x456260, "D_00456260"), (0x456274, "D_00456274"),
        ))
    elif kind == "encounter-motion":
        labeled_spans(ENCOUNTER_MOTION_SPANS, (
            (0x45c990, "DAT_0045C990"), (0x45c994, "DAT_0045C994"), (0x45c998, "DAT_0045C998"),
            (0x45c99c, "DAT_0045C99C"), (0x45c9a0, "DAT_0045C9A0"),
            (0x45c9a8, "gTurtleBossAttackX"), (0x45c9c0, "gTurtleBossAttackY"),
            (0x45c9d4, "DAT_0045c9d4"), (0x45c9d8, "DAT_0045c9d8"), (0x45c9dc, "D_0045C9DC"),
            (0x45f200, "gTurtleBossHeadingLookupTable"), (0x45f688, "gTurtleBossDistanceLookupTable"),
            (0x45ff10, "DAT_0045FF10"), (0x45ff38, "DAT_0045FF38"), (0x45ff60, "DAT_0045FF60"),
            (0x45ff88, "DAT_0045FF88"), (0x45ffb4, "DAT_0045FFB4"), (0x45ffb8, "DAT_0045FFB8"),
            (0x45ffc4, "DAT_0045FFC4"), (0x45ffcc, "DAT_0045FFCC"),
            (0x45ffd4, "gObject305FadeActive"), (0x45ffd8, "gObject307FadePhase"),
            (0x45ffdc, "gObject287SpawnThreshold"), (0x45ffe0, "DAT_0045FFE0"),
            (0x45ffe4, "DAT_0045FFE4"), (0x45ffe8, "DAT_0045ffe8"), (0x460008, "gObject271ContactOffset_00460008"),
        ))
    elif kind == "state-names":
        strings_end = STATE_NAMES_END - STATE_NAMES_START
        def byte_init(chunk):
            return ", ".join(f"{b:#04x}" for b in chunk)
        ptrs = []
        for address, in struct.iter_unpack("<I", data[strings_end:-STATE_TRACE_BYTES]):
            offset = address - STATE_NAMES_START
            if not (0 <= offset < strings_end and data[offset] and data.find(b"\0", offset, strings_end) >= 0):
                raise ValueError(f"state name pointer outside the string table: {address:#x}")
            ptrs.append(f"gStateNamesPool + {offset}")
        output = ['extern "C" {',
                  f"static const char gStateNamesPool[{strings_end}] = {{ {byte_init(data[:strings_end])} }};",
                  f"extern const char* const stateNames_00457648[{len(ptrs)}] = {{ {', '.join(ptrs)} }};",
                  f"extern const char stateTraceFormat_0045aad8[{STATE_TRACE_BYTES}] = {{ {byte_init(data[-STATE_TRACE_BYTES:])} }};",
                  "}"]
        return rename_generated("\n".join(output) + "\n")
    elif kind == "player-dispatch":
        values = struct.unpack(f"<{8 * STATE_COUNT}I", data)
        labels = (("DAT_00456b08",), ("DAT_00456c70",), ("DAT_00456dd8",),
            ("INT_ARRAY_00456f40", "DAT_00456f40"), ("DAT_004570a8",), ("DAT_00457210",),
            ("DAT_00457378",), ("DAT_004574E0",))
        decls = []
        tables = []
        for table in range(6, 8):
            row = values[table * STATE_COUNT:(table + 1) * STATE_COUNT]
            ptrs = []
            for index, address in enumerate(row):
                if not address:
                    ptrs.append("nullptr")
                    continue
                callback = callbacks.get(address)
                if not callback:
                    raise ValueError(f"{labels[table][0]} state {index}: unknown callback {address:#x}")
                cname, source = callback["name"], callback["source"]
                if not re.fullmatch(r"[a-zA-Z_]\w*", cname, re.ASCII) or not (
                    source_root / source
                ).is_file():
                    raise ValueError(f"{labels[table][0]} state {index}: no usable source for callback {address:#x}")
                if cname not in decls:
                    decls.append(cname)
                ptrs.append(f"reinterpret_cast<StateFunc>(&{cname})")
            tables.append((labels[table][0], ptrs))
        output = ['#include "gex/game/object.h"', 'using StateFunc = void (*)(GXObject *);', 'extern "C" {']
        output.extend(f"void {cname}();" for cname in decls)
        for name, ptrs in tables:
            output.append(f"StateFunc {name}[{len(ptrs)}] = {{ {', '.join(ptrs)} }};")
        output.append("}")
        return rename_generated("\n".join(output) + "\n")
    else:
        values = struct.unpack(f"<{8 * STATE_COUNT}I", data)
        labels = (("DAT_00456b08",), ("DAT_00456c70",), ("DAT_00456dd8",),
            ("INT_ARRAY_00456f40", "DAT_00456f40"), ("DAT_004570a8",), ("DAT_00457210",),
            ("DAT_00457378",), ("DAT_004574E0",))
        tables = range(6) if kind == "player-data" else range(6, 8)
        for table in tables:
            for name in labels[table]:
                label(name)
            row = values[table * STATE_COUNT:(table + 1) * STATE_COUNT]
            if kind == "player-data":
                for index in range(0, STATE_COUNT, 8):
                    words(row[index:index + 8])
            else:
                for index, address in enumerate(row):
                    reference(address, f"{labels[table][0]} state {index}")
    flush_sizes()
    lines.extend(['    ".text\\n"', ");", ""])
    return rename_generated("\n".join(lines))


def generate_runtime_loader(inventory, source_root, masm=None):
    """Generate a single TU with zero-initialized storage and a runtime loader from GEX.exe.

    Reads only tools/functions.tsv, tools/symbol_renames.json, and repo sources — zero retail bytes.
    """
    header_extern_c = set()
    for hdr in (source_root / "include" / "gex").rglob("*.h"):
        clean = re.sub(r"//.*?$|/\*.*?\*/", "", hdr.read_text(encoding="utf-8", errors="ignore"), flags=re.S | re.M)
        for m in re.finditer(r'extern\s+"C"\s*\{', clean):
            depth = 1
            pos = m.end()
            while pos < len(clean) and depth > 0:
                if clean[pos] == "{":
                    depth += 1
                elif clean[pos] == "}":
                    depth -= 1
                pos += 1
            block = clean[m.end():pos - 1]
            for fm in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", block):
                header_extern_c.add(fm.group(1))

    src_cache = {}

    def is_extern_c_def(src_path, name):
        clean = src_cache.get(src_path)
        if clean is None:
            clean = re.sub(
                r"//.*?$|/\*.*?\*/",
                "",
                src_path.read_text(encoding="utf-8", errors="ignore"),
                flags=re.S | re.M,
            )
            src_cache[src_path] = clean
        m = re.search(rf"(?m)^[^\n;{{}}]*\b{re.escape(name)}\s*\([^;{{}}]*\)\s*\{{", clean)
        if not m:
            return False
        line_before = m.group(0)
        if re.search(r"\bstatic\b", line_before):
            return False
        if name in header_extern_c or re.search(r'extern\s+"C"', line_before):
            return True
        for em in re.finditer(r'extern\s+"C"\s*\{', clean):
            depth = 1
            pos = em.end()
            while pos < len(clean) and depth > 0:
                if clean[pos] == "{":
                    depth += 1
                elif clean[pos] == "}":
                    depth -= 1
                pos += 1
            block = clean[em.end():pos - 1]
            if re.search(rf"\b{re.escape(name)}\s*\(", block):
                return True
        return False

    excluded_callback_sources = {
        "src/engine/audio/sound_release_directsound_resources.cpp",
        "src/game/core/game_unpause.cpp",
        "src/game/core/game_pause.cpp",
        "src/game/core/game_wait_for_freeze_handshake.cpp",
        "src/game/core/vsprintf.cpp",
        "src/game/input/cheat_match_recent_input.cpp",
        "src/game/input/read_analog_value.cpp",
        "src/game/input/read_axis_from_analog.cpp",
        "src/game/input/read_axis_from_mouse.cpp",
        "src/game/input/read_axis_from_keyboard.cpp",
        "src/game/input/read_axis_from_unknown.cpp",
    }

    callbacks = []
    seen_addrs = set()
    with inventory.open(encoding="utf-8", newline="") as file:
        for row in csv.DictReader(file, delimiter="\t"):
            src = row["source"]
            if not (src.startswith("src/engine/") or src.startswith("src/game/")):
                continue
            if src.startswith("src/engine/render/software/") or src in excluded_callback_sources:
                continue
            src_path = source_root / src
            if not src_path.is_file():
                continue
            raw_name = row["name"]
            if not re.fullmatch(r"[a-zA-Z_]\w*", raw_name, re.ASCII):
                continue
            name = RENAME_SYMBOLS.get(raw_name, raw_name)
            if not is_extern_c_def(src_path, name):
                continue
            address = int(row["address"], 16)
            if address in seen_addrs:
                continue
            seen_addrs.add(address)
            callbacks.append((address, name))
    callbacks.sort(key=lambda item: item[0])

    globals_by_address = []
    for entry in SCRIPT_GLOBAL_NAMES:
        if "@" in entry:
            raw_name, addr_str = entry.split("@", 1)
            addr = int(addr_str, 16)
        else:
            raw_name = entry
            addr = int(re.search(r"(?<=_)004[0-9a-fA-F]{5}(?=_|$)", entry)[0], 16)
        globals_by_address.append((addr, RENAME_SYMBOLS.get(raw_name, raw_name)))
    globals_by_address.sort(key=lambda item: item[0])

    # Collect all asm zero-initialized contiguous spans: (span_start, span_end, [(addr, renamed_label), ...])
    asm_spans = []

    def add_span_group(spans, raw_labels):
        by_addr = {}
        for addr, raw_name in raw_labels:
            by_addr.setdefault(addr, []).append(RENAME_SYMBOLS.get(raw_name, raw_name))
        for start, end in spans:
            addrs = sorted(a for a in by_addr if start <= a < end)
            if not addrs or addrs[0] != start:
                raise ValueError(f"unlabeled span at {start:#x}")
            entries = []
            for a in addrs:
                for n in by_addr[a]:
                    entries.append((a, n))
            asm_spans.append((start, end, entries))

    # player-data (6 * 90 * 4 bytes)
    player_data_labels = [
        (0x456b08, "DAT_00456b08"), (0x456c70, "DAT_00456c70"), (0x456dd8, "DAT_00456dd8"),
        (0x456f40, "INT_ARRAY_00456f40"), (0x456f40, "DAT_00456f40"),
        (0x4570a8, "DAT_004570a8"), (0x457210, "DAT_00457210"),
    ]
    add_span_group(((0x456b08, 0x457378),), player_data_labels)
    add_span_group(((CORNER_START, CORNER_END),), [(int(n.rsplit("_", 1)[1], 16), n) for n in CORNER_LABELS])
    add_span_group(PLAYER_MOTION_SPANS, [(int(n.rsplit("_", 1)[1], 16), n) for n in PLAYER_MOTION_LABELS])
    add_span_group(OBJECT_RUNTIME_SPANS, [(int(n.rsplit("_", 1)[1], 16), n) for n in OBJECT_RUNTIME_LABELS])
    add_span_group(
        OBJECT_EFFECTS_SPANS,
        [(int(re.search(r"_0045([0-9a-f]{4})", n, re.I)[0][1:], 16), n) for n in OBJECT_EFFECTS_LABELS],
    )
    add_span_group(
        ((PLAYER_EFFECT_BASE, PLAYER_EFFECT_END), (BUBBLE_MOTION_BASE, BUBBLE_MOTION_END), (BREAKABLE_BASE, BREAKABLE_END)),
        [
            (0x458a60, "DAT_00458a60"), (0x458a64, "DAT_00458a64"), (0x458a68, "DAT_00458a68"),
            (0x458ad8, "DAT_00458ad8"), (0x458adc, "DAT_00458adc"),
            (0x458b5c, "DAT_00458b5c"), (0x458b60, "DAT_00458b60"), (0x458b70, "DAT_00458b70"),
            (0x458b74, "DAT_00458b74"), (0x458b78, "DAT_00458b78"), (0x458b7c, "DAT_00458b7c"),
            (0x458b80, "DAT_00458b80"), (0x458b84, "DAT_00458b84"), (0x458b88, "DAT_00458b88"),
            (0x458b8c, "gPlayerBubblePIXC_00458b8c"), (0x458b90, "DAT_00458B90"),
            (0x458bb8, "s_Error_InitPlayerSideInside90Tran_00458bb8"),
            (0x458be4, "s_Bad_Initial_Side_Stick_Angle_00458be4"),
            (0x458c04, "DAT_00458C04"), (0x458c20, "DAT_00458c20"),
            (0x458c3c, "s_duplicate_GX_at___ld___ld__00458c3c"),
            (0x458c58, "s_ERROR__player_already_introed__00458c58"),
        ]
        + [(addr, f"D_{addr:08X}") for addr in range(BUBBLE_MOTION_BASE, BUBBLE_MOTION_END, 4)]
        + [
            (0x459118, "DAT_00459118"), (0x459178, "DAT_00459178"), (0x4591a0, "DAT_004591a0"),
            (0x4591c4, "DAT_004591C4"), (0x4591c8, "DAT_004591C8"), (0x4591cc, "D_004591CC"),
            (0x4591fc, "D_004591FC"), (0x459230, "D_00459230"),
            (0x459248, "D_00459248"), (0x45927c, "D_0045927C"),
        ],
    )
    add_span_group(
        HUB_TV_SPANS,
        [
            (0x45acc8, "DAT_0045ACC8"), (0x45acd0, "DAT_0045ACD0"),
            (0x45acd0, "DAT_0045acd0_animationFrame"), (0x45acf0, "DAT_0045ACF0"),
            (0x45acf4, "DAT_0045ACF4"), (0x45acf8, "D_0045ACF8"), (0x45ad00, "DAT_0045AD00"),
            (0x45ad00, "DAT_0045ad00"), (0x45ad20, "DAT_0045AD20"), (0x45ad24, "DAT_0045AD24"),
            (0x45ad28, "D_0045AD28"), (0x45ad30, "DAT_0045AD30"), (0x45ad58, "DAT_0045AD58"),
            (0x45ad80, "DAT_0045AD80"), (0x45ada8, "DAT_0045ADA8"),
            (0x45adf8, "DAT_0045adf8"), (0x45adff, "DAT_0045adff"), (0x45ae18, "DAT_0045ae18"),
            (0x45ae58, "DAT_0045ae58"), (0x45aed4, "s_ERROR__Remote_is_not_for_TV_in_t_0045aed4"),
            (0x45af04, "s_ERROR__Couldn_t_find_GX_on_map_0045af04"),
        ],
    )
    add_span_group(
        RESULTS_UI_SPANS,
        [
            (0x4560f0, "D_004560F0"), (0x4560f4, "D_004560F4"), (0x4560f8, "DAT_004560F8"),
            (0x456158, "DAT_00456158"), (0x456160, "gResultsVoiceAnim_00456160"),
            (0x456168, "DAT_00456168"), (0x456208, "DAT_00456208"), (0x456220, "DAT_00456220"),
            (0x456224, "DAT_00456224"), (0x456228, "DAT_00456228"), (0x45624c, "D_0045624C"),
            (0x456260, "D_00456260"), (0x456274, "D_00456274"),
        ],
    )
    add_span_group(
        ENCOUNTER_MOTION_SPANS,
        [
            (0x45c990, "DAT_0045C990"), (0x45c994, "DAT_0045C994"), (0x45c998, "DAT_0045C998"),
            (0x45c99c, "DAT_0045C99C"), (0x45c9a0, "DAT_0045C9A0"),
            (0x45c9a8, "gTurtleBossAttackX"), (0x45c9c0, "gTurtleBossAttackY"),
            (0x45c9d4, "DAT_0045c9d4"), (0x45c9d8, "DAT_0045c9d8"), (0x45c9dc, "D_0045C9DC"),
            (0x45f200, "gTurtleBossHeadingLookupTable"), (0x45f688, "gTurtleBossDistanceLookupTable"),
            (0x45ff10, "DAT_0045FF10"), (0x45ff38, "DAT_0045FF38"), (0x45ff60, "DAT_0045FF60"),
            (0x45ff88, "DAT_0045FF88"), (0x45ffb4, "DAT_0045FFB4"), (0x45ffb8, "DAT_0045FFB8"),
            (0x45ffc4, "DAT_0045FFC4"), (0x45ffcc, "DAT_0045FFCC"),
            (0x45ffd4, "gObject305FadeActive"), (0x45ffd8, "gObject307FadePhase"),
            (0x45ffdc, "gObject287SpawnThreshold"), (0x45ffe0, "DAT_0045FFE0"),
            (0x45ffe4, "DAT_0045FFE4"), (0x45ffe8, "DAT_0045ffe8"), (0x460008, "gObject271ContactOffset_00460008"),
        ],
    )

    out = [
        '// Auto-generated runtime retail table storage and loader (contains zero retail data).',
        '#include "gex/engine/script_native.h"',
        '#include "gex/game/object.h"',
        '#include "gex/game/object_definitions.h"',
        '#include "gex/game/retail_data.h"',
        '#include "gex/game/tile_attributes.h"',
        '#include "gex/engine/retail_scalar_data.h"',
        '',
        '#include <algorithm>',
        '#include <array>',
        '#include <cstdint>',
        '#include <cstdio>',
        '#include <cstring>',
        '#include <vector>',
        '',
        '#define GEX_ASM_STRING_IMPL(value) #value',
        '#define GEX_ASM_STRING(value) GEX_ASM_STRING_IMPL(value)',
        '#define GEX_ASM_SYMBOL(name) GEX_ASM_STRING(__USER_LABEL_PREFIX__) #name',
        '#ifdef __wasm__',
        '#define GEX_ASM_SIZE(name) ".size " GEX_ASM_SYMBOL(name) ", . - " GEX_ASM_SYMBOL(name) "\\n"',
        '#else',
        '#define GEX_ASM_SIZE(name) ""',
        '#endif',
        '',
    ]

    # Emit zero-initialized asm spans in .data
    out.append('#ifndef _MSC_VER')
    out.append('asm(')
    out.append('    ".data\\n.balign 4\\n"')
    if masm is not None:
        masm.extend(("OPTION CASEMAP:NONE", ".data"))
    span_decls = []
    for idx, (start, end, entries) in enumerate(asm_spans):
        anchor = f"gex_retail_span_{idx}"
        span_decls.append((anchor, start, end - start))
        out.append('    ".balign 4\\n"')
        out.append(f'    ".globl " GEX_ASM_SYMBOL({anchor}) "\\n"')
        out.append(f'    GEX_ASM_SYMBOL({anchor}) ":\\n"')
        if masm is not None:
            masm.extend(("ALIGN 4", f"PUBLIC {anchor}", f"{anchor} LABEL BYTE"))
        by_addr = {}
        for a, n in entries:
            by_addr.setdefault(a, []).append(n)
        addrs = sorted(by_addr)
        for i, addr in enumerate(addrs):
            next_addr = addrs[i + 1] if i + 1 < len(addrs) else end
            size = next_addr - addr
            for n in by_addr[addr]:
                out.append(f'    ".globl " GEX_ASM_SYMBOL({n}) "\\n"')
                out.append(f'    GEX_ASM_SYMBOL({n}) ":\\n"')
                if masm is not None:
                    masm.extend((f"PUBLIC {n}", f"{n} LABEL BYTE"))
            out.append(f'    ".space {size}, 0\\n"')
            if masm is not None:
                masm.append(f"BYTE {size} DUP (0)")
            for n in by_addr[addr]:
                out.append(f'    GEX_ASM_SIZE({n})')
        out.append(f'    GEX_ASM_SIZE({anchor})')
    out.append('    ".text\\n"')
    out.append(');')
    out.append('#endif')
    if masm is not None:
        masm.extend(("END", ""))
    out.append('')

    def sym(name):
        return RENAME_SYMBOLS.get(name, name)

    # Struct definitions matching generate()
    out.extend([
        'using StateFunc = void (*)(GXObject *);',
        'using ErasedFn = void (*)();',
        'struct SelectorEntry { const char *name; uint32_t level; };',
        'struct TitleMenuEntry { const char *name; uint32_t value; };',
        'struct alignas(4) GexObject94OverlayPalette { unsigned char header[4]; unsigned char colors[32]; };',
        '',
        'extern "C" {',
    ])

    for anchor, _, _ in span_decls:
        out.append(f'extern unsigned char {anchor}[];')

    # Callback extern declarations (skip functions already declared in included headers)
    included_decls = set()
    for rel in (
        "include/gex/engine/archive_file.h",
        "include/gex/engine/script_native.h",
        "include/gex/game/object.h",
        "include/gex/game/object_intro.h",
        "include/gex/game/object_definitions.h",
        "include/gex/game/retail_data.h",
        "include/gex/game/tile_attributes.h",
    ):
        hdr_path = source_root / rel
        if hdr_path.is_file():
            hclean = re.sub(r"//.*?$|/\*.*?\*/", "", hdr_path.read_text(encoding="utf-8", errors="ignore"), flags=re.S | re.M)
            for fm in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", hclean):
                included_decls.add(fm.group(1))
    for _, name in callbacks:
        if name not in included_decls:
            out.append(f'void {name}();')
    # Script global extern declarations
    for _, name in dict.fromkeys(globals_by_address):
        out.append(f'extern int {name};')

    # Zero-initialized C++ table definitions (all non-const so they live in .bss/.data and are writable at runtime)
    out.extend([
        f'gex::ScriptNative {sym("gScriptNativeFunctionTable_00458cd0")}[gex::script_native_count] = {{}};',
        f'void *{sym("gEventHandlersByNumber_0045f00c")}[27] = {{}};',
        f'void *{sym("D_0045B808")}[89] = {{}};',
        f'void *{sym("DAT_00458C90")}[4] = {{}};',
        f'void *{sym("DAT_00458CA0")}[4] = {{}};',
        f'void *{sym("DAT_00458CB0")}[4] = {{}};',
        f'void *{sym("PTR_CLD_CheckCollisionNormal_00458cc0")}[4] = {{}};',
        f'gex::ObjectDefinition {sym("FUN_0045CA38")}[{RECORDS}] = {{}};',
        f'gex::TileAttribute {sym("gex_tile_attributes_0045b9a0")}[{TILE_COUNT}] = {{}};',
        f'uint32_t {sym("D_0045B9A0")}[{TILE_COUNT * 8}] = {{}};',
        f'StateFunc {sym("DAT_00457378")}[{STATE_COUNT}] = {{}};',
        f'StateFunc {sym("DAT_004574E0")}[{STATE_COUNT}] = {{}};',
        # object-palettes
        'static unsigned char gAnimatedObjectPaletteData[0xb8] = {};',
        f'const unsigned char *{sym("gAnimatedObjectPalettes")}[1] = {{ gAnimatedObjectPaletteData }};',
        'static GexObject94OverlayPalette gObject94OverlayPaletteAStorage = {};',
        'static GexObject94OverlayPalette gObject94OverlayPaletteBStorage = {};',
        f'unsigned char *{sym("gObject94OverlayPaletteA")} = gObject94OverlayPaletteAStorage.colors;',
        f'unsigned char *{sym("gObject94OverlayPaletteB")} = gObject94OverlayPaletteBStorage.colors;',
        # collision-effects
        f'unsigned char {sym("gPickupContactSelector")}[178] = {{}};',
        f'unsigned char {sym("gPickupPowerSelector")}[177] = {{}};',
        f'unsigned char {sym("gPickupCompletionSelector")}[177] = {{}};',
        f'unsigned char {sym("DAT_00456888")}[{0x456998 - COLLISION_EFFECTS_BASE}] = {{}};',
        f'unsigned char {sym("DAT_00456998")}[{COLLISION_PALETTE_TABLE - 0x456998}] = {{}};',
        f'unsigned char *{sym("PTRDAT_00456ac8")}[4] = {{}};',
        f'unsigned int {sym("DAT_00457ee0")}[2] = {{}};',
        # voice-situations
        f'static uint16_t gVoiceClipsData[{(VOICE_POINTERS - VOICE_CLIPS) // 2}] = {{}};',
        f'const uint16_t *{sym("D_00459F30")}[{(VOICE_END - VOICE_POINTERS) // 4}] = {{}};',
        # level-selector
        f'static char gSelectorStrings[{0x45a408 - SELECTOR_BASE}] = {{}};',
        'static SelectorEntry gSelector_45a408[10] = {};',
        'static SelectorEntry gSelector_45a458[36] = {};',
        f'uint32_t {sym("UINT_ARRAY_0045a578")}[2] = {{}};',
        f'const SelectorEntry *{sym("D_0045A580")}[2] = {{}};',
        f'char {sym("STR_0045A588")}[{0x45a5a4 - 0x45a588}] = {{}};',
        f'char {sym("STR_0045A5A4")}[{0x45a5bc - 0x45a5a4}] = {{}};',
        f'char {sym("STR_0045A5BC")}[{SELECTOR_END - 0x45a5bc}] = {{}};',
        # menu-graphics
        f'unsigned char {sym("D_004517F0")}[{PAUSE_BYTES}] = {{}};',
        f'uint32_t {sym("DAT_00460258")}[{(0x460674 - 0x460258) // 4}] = {{}};',
        f'uint32_t {sym("DAT_00460674")} = 0;',
        f'uint32_t {sym("DAT_00460678")}[{(0x460688 - 0x460678) // 4}] = {{}};',
        'static uint32_t gStaticPalette_460688[10] = {};',
        'static uint32_t gStaticPalette_4606b0[10] = {};',
        'static uint32_t gStaticPalette_4606d8[10] = {};',
        f'uint32_t *{sym("PTR_UINT_00460700")}[3] = {{}};',
        f'uint32_t {sym("DAT_0046070c")} = 0;',
        # title-data
        f'static char gTitleStrings[{0x45601c - TITLE_BASE}] = {{}};',
        f'uint32_t {sym("DAT_0045601c_LevelMusicUnk")} = 0;',
        f'uint32_t {sym("DAT_00456020_MusicOnUnk")}[{(0x456034 - 0x456020) // 4}] = {{}};',
        f'uint32_t {sym("DAT_00456034")} = 0;',
        f'TitleMenuEntry {sym("D_00456038")}[{(0x4560e0 - 0x456038) // 8}] = {{}};',
        f'const char *{sym("D_004560E0")}[2] = {{}};',
        f'uint32_t {sym("DAT_004561C8")}[11] = {{}};',
        f'uint32_t {sym("DAT_004561f4")} = 0;',
        f'uint32_t {sym("DAT_004561f8")} = 0;',
        f'uint32_t {sym("DAT_004561fc")} = 0;',
        f'uint32_t {sym("DAT_00456200")} = 0;',
        f'uint32_t {sym("DAT_00456204")} = 0;',
        # state-names
        f'static char gStateNamesPool[{STATE_NAMES_END - STATE_NAMES_START}] = {{}};',
        f'const char *{sym("stateNames_00457648")}[{STATE_COUNT}] = {{}};',
        f'char {sym("stateTraceFormat_0045aad8")}[{STATE_TRACE_BYTES}] = {{}};',
    ])

    pass_labels = (
        (0x45aba8, "gPasswordXorMask_0045aba8"), (0x45abac, "DAT_0045abac_LevelNumberList"),
        (0x45abad, "FUN_0045ABAD"), (0x45abb8, "DAT_0045abb8_RemoteID"),
        (0x45abcc, "DAT_0045abcc_HubTVIndex"), (0x45abd0, "DAT_0045abd0_RemoteID"),
        (0x45abd8, "gPasswordCharacterSet_0045abd8"), (0x45abd8, "DAT_0045ABD8"),
        (0x45abe8, "D_0045ABE8"), (0x45abfc, "D_0045ABFC"),
        (0x45ac14, "D_0045AC14"), (0x45ac2c, "D_0045AC2C"),
        (0x45ac44, "s_stream_value_now_2x_0045ac44"),
        (0x45ac5c, "s_Error_numbits_d_too_small_for_v_0045ac5c"),
        (0x45ac88, "s_Put_value_d_d_d_2x_addr_0045ac88"), (0x45acac, "DAT_0045ACAC"),
    )
    pass_specs = []
    for i, (addr, raw_name) in enumerate(pass_labels):
        end = next((next_addr for next_addr, _ in pass_labels[i + 1:] if next_addr > addr), PASSWORD_END)
        rname = sym(raw_name)
        if rname == "kPasswordLevelNumberList":
            end = addr + 7  # Overlaps gMenuPasswordDecodedBytes in the retail image.
        out.append(f'char {rname}[{end - addr}] = {{}};')
        pass_specs.append((rname, addr, end - addr))

    out.append('} // extern "C"')
    out.append('')

    # Lookup tables and runtime loader implementation
    out.extend([
        'namespace {',
        '',
        'struct CallbackEntry { uint32_t va; ErasedFn fn; };',
        'struct GlobalEntry { uint32_t va; void *ptr; };',
        '',
        f'const CallbackEntry kRetailCallbacks[{len(callbacks)}] = {{',
    ])
    for addr, name in callbacks:
        out.append(f'    {{ {addr:#010x}u, reinterpret_cast<ErasedFn>(&{name}) }},')
    out.extend([
        '};',
        '',
        f'const GlobalEntry kRetailGlobals[{len(globals_by_address)}] = {{',
    ])
    for addr, name in globals_by_address:
        out.append(f'    {{ {addr:#010x}u, &{name} }},')
    out.extend([
        '};',
        '',
        'bool gRetailTablesLoaded = false;',
        '',
        'bool lookup_callback(uint32_t va, ErasedFn &out_fn, const char *ctx) {',
        '    if (va == 0) { out_fn = nullptr; return true; }',
        '    const auto *begin = kRetailCallbacks;',
        f'    const auto *end = kRetailCallbacks + {len(callbacks)};',
        '    const auto *it = std::lower_bound(begin, end, va,',
        '        [](const CallbackEntry &e, uint32_t key) { return e.va < key; });',
        '    if (it == end || it->va != va) {',
        '        std::fprintf(stderr, "retail table %s: unknown callback VA 0x%08x\\n", ctx, va);',
        '        return false;',
        '    }',
        '    out_fn = it->fn;',
        '    return true;',
        '}',
        '',
        'bool lookup_global(uint32_t va, void *&out_ptr) {',
        '    const auto *begin = kRetailGlobals;',
        f'    const auto *end = kRetailGlobals + {len(globals_by_address)};',
        '    const auto *it = std::lower_bound(begin, end, va,',
        '        [](const GlobalEntry &e, uint32_t key) { return e.va < key; });',
        '    if (it == end || it->va != va) {',
        '        std::fprintf(stderr, "retail table script-globals: unknown global VA 0x%08x\\n", va);',
        '        return false;',
        '    }',
        '    out_ptr = it->ptr;',
        '    return true;',
        '}',
        '',
        'constexpr long data_offset(uint32_t va) { return static_cast<long>(0x4f000u + va - 0x451000u); }',
        'constexpr long text_offset(uint32_t va) { return static_cast<long>(0x400u + va - 0x401000u); }',
        '',
        'uint32_t read_le32(const uint8_t *p) {',
        '    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |',
        '           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);',
        '}',
        '',
        'uint16_t read_le16(const uint8_t *p) {',
        '    return static_cast<uint16_t>(p[0]) | static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);',
        '}',
        '',
        'bool read_exe_span(std::FILE *file, long offset, void *dst, std::size_t size, const char *exe_path) {',
        '    if (std::fseek(file, offset, SEEK_SET) != 0 || std::fread(dst, 1, size, file) != size) {',
        '        std::fprintf(stderr, "%s: failed reading %zu bytes at offset 0x%lx\\n", exe_path, size,',
        '                     static_cast<unsigned long>(offset));',
        '        return false;',
        '    }',
        '    return true;',
        '}',
        '',
        '} // namespace',
        '',
        'bool gex::retail_tables_loaded() { return gRetailTablesLoaded; }',
        '',
        'bool gex::load_retail_tables_from_exe_file(std::FILE *file, const char *exe_path) {',
        '    if (!file || !exe_path) return false;',
        '',
        '    // 1. Raw contiguous .data spans (zero-initialized asm blocks).',
    ])

    for anchor, start, size in span_decls:
        out.append(f'    if (!read_exe_span(file, data_offset({start:#010x}u), {anchor}, {size}u, exe_path)) return false;')
        for first, last, width in RUNTIME_NATIVE_SCALARS:
            begin, end = max(start, first), min(start + size, last)
            if begin >= end:
                continue
            if (begin - first) % width or (end - begin) % width:
                raise ValueError(f"unaligned native scalar range at {begin:#x}..{end:#x}")
            out.append(
                f'    gex::decode_retail_scalars<uint{width * 8}_t>('
                f'{anchor} + {begin - start}u, {(end - begin) // width}u);'
            )

    out.extend([
        '',
        '    // 2. script-native (86 entries at 0x458cd0)',
        '    {',
        '        std::array<uint8_t, 86 * 4> buf{};',
        '        if (!read_exe_span(file, data_offset(0x458cd0u), buf.data(), buf.size(), exe_path)) return false;',
        '        for (std::size_t i = 0; i < 86; ++i) {',
        '            ErasedFn fn = nullptr;',
        '            if (!lookup_callback(read_le32(buf.data() + i * 4), fn, "script-native") || !fn) return false;',
        f'            {sym("gScriptNativeFunctionTable_00458cd0")}[i] = reinterpret_cast<gex::ScriptNative>(fn);',
        '        }',
        '    }',
        '',
        '    // 3. script-events (27 entries at 0x45f00c)',
        '    {',
        '        std::array<uint8_t, 27 * 4> buf{};',
        '        if (!read_exe_span(file, data_offset(0x45f00cu), buf.data(), buf.size(), exe_path)) return false;',
        '        for (std::size_t i = 0; i < 27; ++i) {',
        '            ErasedFn fn = nullptr;',
        '            if (!lookup_callback(read_le32(buf.data() + i * 4), fn, "script-events")) return false;',
        f'            {sym("gEventHandlersByNumber_0045f00c")}[i] = reinterpret_cast<void *>(fn);',
        '        }',
        '    }',
        '',
        '    // 4. script-globals (89 entries at 0x45b808)',
        '    {',
        '        std::array<uint8_t, 89 * 4> buf{};',
        '        if (!read_exe_span(file, data_offset(0x45b808u), buf.data(), buf.size(), exe_path)) return false;',
        '        for (std::size_t i = 0; i < 89; ++i) {',
        '            void *ptr = nullptr;',
        '            if (!lookup_global(read_le32(buf.data() + i * 4), ptr)) return false;',
        f'            {sym("D_0045B808")}[i] = ptr;',
        '        }',
        '    }',
        '',
        '    // 5. script-routines (4 tables x 4 entries at 0x458c90)',
        '    {',
        '        std::array<uint8_t, 16 * 4> buf{};',
        '        if (!read_exe_span(file, data_offset(0x458c90u), buf.data(), buf.size(), exe_path)) return false;',
        f'        void **tables[4] = {{ {sym("DAT_00458C90")}, {sym("DAT_00458CA0")}, {sym("DAT_00458CB0")}, {sym("PTR_CLD_CheckCollisionNormal_00458cc0")} }};',
        '        for (std::size_t t = 0; t < 4; ++t) {',
        '            for (std::size_t i = 0; i < 4; ++i) {',
        '                ErasedFn fn = nullptr;',
        '                if (!lookup_callback(read_le32(buf.data() + (t * 4 + i) * 4), fn, "script-routines")) return false;',
        '                tables[t][i] = reinterpret_cast<void *>(fn);',
        '            }',
        '        }',
        '    }',
        '',
        f'    // 6. objects ({RECORDS} records at 0x45ca38)',
        '    {',
        f'        std::vector<uint8_t> buf({RECORDS} * 24u);',
        '        if (!read_exe_span(file, data_offset(0x45ca38u), buf.data(), buf.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < {RECORDS}; ++i) {{',
        '            const uint8_t *row = buf.data() + i * 24u;',
        '            ErasedFn f0 = nullptr, f1 = nullptr, f2 = nullptr, f3 = nullptr;',
        '            if (!lookup_callback(read_le32(row + 0), f0, "objects") ||',
        '                !lookup_callback(read_le32(row + 4), f1, "objects") ||',
        '                !lookup_callback(read_le32(row + 8), f2, "objects") ||',
        '                !lookup_callback(read_le32(row + 12), f3, "objects")) return false;',
        f'            {sym("FUN_0045CA38")}[i] = {{ reinterpret_cast<void *>(f0), reinterpret_cast<void *>(f1),',
        '                reinterpret_cast<void *>(f2), reinterpret_cast<void *>(f3),',
        '                read_le32(row + 16), read_le32(row + 20) };',
        '        }',
        '    }',
        '',
        f'    // 7. tiles ({TILE_COUNT} records at 0x45b9a0)',
        '    {',
        f'        std::vector<uint8_t> buf({TILE_COUNT} * 32u);',
        '        if (!read_exe_span(file, data_offset(0x45b9a0u), buf.data(), buf.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < {TILE_COUNT}; ++i) {{',
        '            const uint8_t *row = buf.data() + i * 32u;',
        f'            auto &attr = {sym("gex_tile_attributes_0045b9a0")}[i];',
        '            attr.flags = read_le32(row + 0);',
        '            attr.word1 = read_le32(row + 4);',
        '            for (std::size_t c = 0; c < 6; ++c) {',
        '                ErasedFn fn = nullptr;',
        '                if (!lookup_callback(read_le32(row + (c + 2) * 4), fn, "tiles")) return false;',
        '                attr.handlers[c] = reinterpret_cast<gex::TileHandler>(fn);',
        '            }',
        f'            {sym("D_0045B9A0")}[i * 8 + 0] = attr.flags;',
        f'            {sym("D_0045B9A0")}[i * 8 + 1] = attr.word1;',
        '        }',
        '    }',
        '',
        f'    // 8. player-dispatch (2 x {STATE_COUNT} entries at 0x457378)',
        '    {',
        f'        std::array<uint8_t, 2 * {STATE_COUNT} * 4> buf{{}};',
        '        if (!read_exe_span(file, data_offset(0x457378u), buf.data(), buf.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < {STATE_COUNT}; ++i) {{',
        '            ErasedFn f0 = nullptr, f1 = nullptr;',
        '            if (!lookup_callback(read_le32(buf.data() + i * 4), f0, "player-dispatch") ||',
        f'                !lookup_callback(read_le32(buf.data() + ({STATE_COUNT} + i) * 4), f1, "player-dispatch")) return false;',
        f'            {sym("DAT_00457378")}[i] = reinterpret_cast<StateFunc>(f0);',
        f'            {sym("DAT_004574E0")}[i] = reinterpret_cast<StateFunc>(f1);',
        '        }',
        '    }',
        '',
        '    // 9. object-palettes (0x45b154..0x45b268)',
        '    {',
        '        std::array<uint8_t, 0x45b268u - 0x45b154u> buf{};',
        '        if (!read_exe_span(file, data_offset(0x45b154u), buf.data(), buf.size(), exe_path)) return false;',
        '        std::memcpy(gAnimatedObjectPaletteData, buf.data() + 4, 0xb8u);',
        '        std::memcpy(gObject94OverlayPaletteAStorage.header, buf.data() + 0xc4, 4u);',
        '        std::memcpy(gObject94OverlayPaletteAStorage.colors, buf.data() + 0xc8, 32u);',
        '        std::memcpy(gObject94OverlayPaletteBStorage.header, buf.data() + 0xec, 4u);',
        '        std::memcpy(gObject94OverlayPaletteBStorage.colors, buf.data() + 0xf0, 32u);',
        '    }',
        '',
        '    // 10. collision-effects (.text selectors + .data palettes)',
        '    {',
        f'        if (!read_exe_span(file, text_offset(0x417284u), {sym("gPickupContactSelector")}, 178u, exe_path) ||',
        f'            !read_exe_span(file, text_offset(0x41735cu), {sym("gPickupPowerSelector")}, 177u, exe_path) ||',
        f'            !read_exe_span(file, text_offset(0x41742cu), {sym("gPickupCompletionSelector")}, 177u, exe_path) ||',
        f'            !read_exe_span(file, data_offset(0x456888u), {sym("DAT_00456888")}, sizeof({sym("DAT_00456888")}), exe_path) ||',
        f'            !read_exe_span(file, data_offset(0x456998u), {sym("DAT_00456998")}, sizeof({sym("DAT_00456998")}), exe_path)) return false;',
        '        std::array<uint8_t, 16> ptrs{};',
        '        if (!read_exe_span(file, data_offset(0x456ac8u), ptrs.data(), ptrs.size(), exe_path)) return false;',
        '        for (std::size_t i = 0; i < 4; ++i) {',
        '            const uint32_t addr = read_le32(ptrs.data() + i * 4);',
        '            if (addr < 0x456998u || addr >= 0x456ac8u || (addr & 3u) != 0) return false;',
        f'            {sym("PTRDAT_00456ac8")}[i] = {sym("DAT_00456998")} + (addr - 0x456998u);',
        '        }',
        '        std::array<uint8_t, 8> tail{};',
        '        if (!read_exe_span(file, data_offset(0x457ee0u), tail.data(), tail.size(), exe_path)) return false;',
        f'        {sym("DAT_00457ee0")}[0] = read_le32(tail.data() + 0);',
        f'        {sym("DAT_00457ee0")}[1] = read_le32(tail.data() + 4);',
        '    }',
        '',
        '    // 11. voice-situations (0x4598b8..0x45a10c)',
        '    {',
        f'        std::array<uint8_t, {VOICE_POINTERS - VOICE_CLIPS}> clips_raw{{}};',
        f'        std::array<uint8_t, {VOICE_END - VOICE_POINTERS}> ptrs_raw{{}};',
        f'        if (!read_exe_span(file, data_offset({VOICE_CLIPS:#010x}u), clips_raw.data(), clips_raw.size(), exe_path) ||',
        f'            !read_exe_span(file, data_offset({VOICE_POINTERS:#010x}u), ptrs_raw.data(), ptrs_raw.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < {(VOICE_POINTERS - VOICE_CLIPS) // 2}; ++i)',
        '            gVoiceClipsData[i] = read_le16(clips_raw.data() + i * 2);',
        f'        for (std::size_t i = 0; i < {(VOICE_END - VOICE_POINTERS) // 4}; ++i) {{',
        '            const uint32_t addr = read_le32(ptrs_raw.data() + i * 4);',
        '            if (addr == 0) {',
        f'                {sym("D_00459F30")}[i] = nullptr;',
        '            } else {',
        f'                if (addr < {VOICE_CLIPS:#010x}u || addr >= {VOICE_POINTERS:#010x}u || ((addr - {VOICE_CLIPS:#010x}u) & 1u) != 0) return false;',
        f'                {sym("D_00459F30")}[i] = gVoiceClipsData + (addr - {VOICE_CLIPS:#010x}u) / 2u;',
        '            }',
        '        }',
        '    }',
        '',
        '    // 12. level-selector (0x45a1d4..0x45a5c4)',
        '    {',
        f'        std::array<uint8_t, {SELECTOR_END - SELECTOR_BASE}> buf{{}};',
        f'        if (!read_exe_span(file, data_offset({SELECTOR_BASE:#010x}u), buf.data(), buf.size(), exe_path)) return false;',
        f'        constexpr std::size_t kStrEnd = {0x45a408 - SELECTOR_BASE}u;',
        '        std::memcpy(gSelectorStrings, buf.data(), kStrEnd);',
        '        auto fill_sel = [&](uint32_t table_va, SelectorEntry *dst, std::size_t count) -> bool {',
        '            for (std::size_t i = 0; i < count; ++i) {',
        f'                const uint8_t *e = buf.data() + (table_va - {SELECTOR_BASE:#010x}u) + i * 8u;',
        '                const uint32_t name_va = read_le32(e + 0);',
        '                const uint32_t level = read_le32(e + 4);',
        '                if (i + 1 == count) {',
        '                    if (name_va != 0 || level != 0) return false;',
        '                    dst[i] = { nullptr, 0u };',
        '                } else {',
        f'                    if (name_va < {SELECTOR_BASE:#010x}u || name_va - {SELECTOR_BASE:#010x}u >= kStrEnd) return false;',
        f'                    dst[i] = {{ gSelectorStrings + (name_va - {SELECTOR_BASE:#010x}u), level }};',
        '                }',
        '            }',
        '            return true;',
        '        };',
        '        if (!fill_sel(0x45a408u, gSelector_45a408, 10) || !fill_sel(0x45a458u, gSelector_45a458, 36)) return false;',
        f'        {sym("UINT_ARRAY_0045a578")}[0] = read_le32(buf.data() + (0x45a578u - {SELECTOR_BASE:#010x}u));',
        f'        {sym("UINT_ARRAY_0045a578")}[1] = read_le32(buf.data() + (0x45a57cu - {SELECTOR_BASE:#010x}u));',
        '        for (std::size_t i = 0; i < 2; ++i) {',
        f'            const uint32_t root = read_le32(buf.data() + (0x45a580u - {SELECTOR_BASE:#010x}u) + i * 4u);',
        f'            if (root == 0x45a408u) {sym("D_0045A580")}[i] = gSelector_45a408;',
        f'            else if (root == 0x45a458u) {sym("D_0045A580")}[i] = gSelector_45a458;',
        '            else return false;',
        '        }',
        f'        std::memcpy({sym("STR_0045A588")}, buf.data() + (0x45a588u - {SELECTOR_BASE:#010x}u), sizeof({sym("STR_0045A588")}));',
        f'        std::memcpy({sym("STR_0045A5A4")}, buf.data() + (0x45a5a4u - {SELECTOR_BASE:#010x}u), sizeof({sym("STR_0045A5A4")}));',
        f'        std::memcpy({sym("STR_0045A5BC")}, buf.data() + (0x45a5bcu - {SELECTOR_BASE:#010x}u), sizeof({sym("STR_0045A5BC")}));',
        '    }',
        '',
        '    // 13. menu-graphics (0x4517f0..0x45350c, 0x460258..0x460710)',
        '    {',
        f'        if (!read_exe_span(file, data_offset(0x4517f0u), {sym("D_004517F0")}, {PAUSE_BYTES}u, exe_path)) return false;',
        f'        gex::decode_retail_scalars<uint16_t>({sym("D_004517F0")}, {PAUSE_BYTES // 2}u);',
        f'        std::array<uint8_t, {STATIC_END - STATIC_START}> buf{{}};',
        f'        if (!read_exe_span(file, data_offset({STATIC_START:#010x}u), buf.data(), buf.size(), exe_path)) return false;',
        '        auto read_words = [&](uint32_t va, uint32_t *dst, std::size_t count) {',
        f'            const uint8_t *p = buf.data() + (va - {STATIC_START:#010x}u);',
        '            for (std::size_t i = 0; i < count; ++i) dst[i] = read_le32(p + i * 4u);',
        '        };',
        f'        std::memcpy({sym("DAT_00460258")}, buf.data(), 0x460674u - 0x460258u);',
        f'        read_words(0x460674u, &{sym("DAT_00460674")}, 1u);',
        f'        read_words(0x460678u, {sym("DAT_00460678")}, {(0x460688 - 0x460678) // 4}u);',
        f'        std::memcpy(gStaticPalette_460688, buf.data() + (0x460688u - {STATIC_START:#010x}u), 40u);',
        f'        std::memcpy(gStaticPalette_4606b0, buf.data() + (0x4606b0u - {STATIC_START:#010x}u), 40u);',
        f'        std::memcpy(gStaticPalette_4606d8, buf.data() + (0x4606d8u - {STATIC_START:#010x}u), 40u);',
        '        for (std::size_t i = 0; i < 3; ++i) {',
        f'            const uint32_t v = read_le32(buf.data() + (0x460700u - {STATIC_START:#010x}u) + i * 4u);',
        f'            if (v == 0x460688u) {sym("PTR_UINT_00460700")}[i] = gStaticPalette_460688;',
        f'            else if (v == 0x4606b0u) {sym("PTR_UINT_00460700")}[i] = gStaticPalette_4606b0;',
        f'            else if (v == 0x4606d8u) {sym("PTR_UINT_00460700")}[i] = gStaticPalette_4606d8;',
        '            else return false;',
        '        }',
        f'        read_words(0x46070cu, &{sym("DAT_0046070c")}, 1u);',
        '    }',
        '',
        '    // 14. title-data (0x455f64..0x4560e8, 0x4561c8..0x456208, 0x45aba8..0x45acc0)',
        '    {',
        f'        std::array<uint8_t, {TITLE_END - TITLE_BASE}> tbuf{{}};',
        f'        if (!read_exe_span(file, data_offset({TITLE_BASE:#010x}u), tbuf.data(), tbuf.size(), exe_path)) return false;',
        f'        constexpr std::size_t kTitleStrEnd = {0x45601c - TITLE_BASE}u;',
        '        std::memcpy(gTitleStrings, tbuf.data(), kTitleStrEnd);',
        f'        {sym("DAT_0045601c_LevelMusicUnk")} = read_le32(tbuf.data() + kTitleStrEnd);',
        f'        for (std::size_t i = 0; i < {(0x456034 - 0x456020) // 4}; ++i)',
        f'            {sym("DAT_00456020_MusicOnUnk")}[i] = read_le32(tbuf.data() + (0x456020u - {TITLE_BASE:#010x}u) + i * 4u);',
        f'        {sym("DAT_00456034")} = read_le32(tbuf.data() + (0x456034u - {TITLE_BASE:#010x}u));',
        '        auto title_ptr = [&](uint32_t va, const char *&out_p) -> bool {',
        '            if (va == 0) { out_p = nullptr; return true; }',
        f'            if (va < {TITLE_BASE:#010x}u || va >= 0x456034u) return false;',
        f'            out_p = gTitleStrings + (va - {TITLE_BASE:#010x}u);',
        '            return true;',
        '        };',
        f'        for (std::size_t i = 0; i < {(0x4560e0 - 0x456038) // 8}; ++i) {{',
        f'            const uint8_t *e = tbuf.data() + (0x456038u - {TITLE_BASE:#010x}u) + i * 8u;',
        '            const char *p = nullptr;',
        '            if (!title_ptr(read_le32(e + 0), p)) return false;',
        f'            {sym("D_00456038")}[i] = {{ p, read_le32(e + 4) }};',
        '        }',
        f'        if (!title_ptr(read_le32(tbuf.data() + (0x4560e0u - {TITLE_BASE:#010x}u)), {sym("D_004560E0")}[0]) ||',
        f'            !title_ptr(read_le32(tbuf.data() + (0x4560e4u - {TITLE_BASE:#010x}u)), {sym("D_004560E0")}[1])) return false;',
        f'        std::array<uint8_t, {TITLE_COLORS * 4}> cbuf{{}};',
        '        if (!read_exe_span(file, data_offset(0x4561c8u), cbuf.data(), cbuf.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < 11; ++i) {sym("DAT_004561C8")}[i] = read_le32(cbuf.data() + i * 4u);',
        f'        {sym("DAT_004561f4")} = read_le32(cbuf.data() + 11 * 4u);',
        f'        {sym("DAT_004561f8")} = read_le32(cbuf.data() + 12 * 4u);',
        f'        {sym("DAT_004561fc")} = read_le32(cbuf.data() + 13 * 4u);',
        f'        {sym("DAT_00456200")} = read_le32(cbuf.data() + 14 * 4u);',
        f'        {sym("DAT_00456204")} = read_le32(cbuf.data() + 15 * 4u);',
    ])
    for rname, addr, sz in pass_specs:
        out.append(f'        if (!read_exe_span(file, data_offset({addr:#010x}u), {rname}, {sz}u, exe_path)) return false;')
    out.extend([
        '    }',
        '',
        '    // 15. state-names (0x4563b0..0x456888, 0x457648..0x4577b0, 0x45aad8..0x45aaec)',
        '    {',
        f'        if (!read_exe_span(file, data_offset({STATE_NAMES_START:#010x}u), gStateNamesPool, sizeof(gStateNamesPool), exe_path) ||',
        f'            !read_exe_span(file, data_offset(0x45aad8u), {sym("stateTraceFormat_0045aad8")}, {STATE_TRACE_BYTES}u, exe_path)) return false;',
        f'        std::array<uint8_t, {STATE_COUNT * 4}> pbuf{{}};',
        '        if (!read_exe_span(file, data_offset(0x457648u), pbuf.data(), pbuf.size(), exe_path)) return false;',
        f'        for (std::size_t i = 0; i < {STATE_COUNT}; ++i) {{',
        '            const uint32_t addr = read_le32(pbuf.data() + i * 4u);',
        f'            if (addr < {STATE_NAMES_START:#010x}u || addr >= {STATE_NAMES_END:#010x}u) return false;',
        f'            {sym("stateNames_00457648")}[i] = gStateNamesPool + (addr - {STATE_NAMES_START:#010x}u);',
        '        }',
        '    }',
        '',
        '    gRetailTablesLoaded = true;',
        '    return true;',
        '}',
        '',
    ])
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", type=Path, nargs="?")
    parser.add_argument("source_root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--runtime-loader", action="store_true",
                        help="Generate zero-initialized runtime table storage and GEX.exe loader (no retail .bin required)")
    parser.add_argument("--masm-output", type=Path,
                        help="Emit the same zero-initialized runtime spans for MSVC x64")
    parser.add_argument("--kind", choices=("objects", "tiles", "player-data", "player-dispatch", "corner-motion",
        "voice-situations", "level-selector", "menu-graphics", "title-data", "player-effects", "hub-tv",
        "state-names", "results-ui", "encounter-motion", "script-routines", "player-motion", "object-runtime",
        "collision-effects", "object-effects", "object-palettes",
        *SCRIPT_SECTIONS))
    args = parser.parse_args()
    try:
        inventory = args.source_root / "functions.tsv"
        if not inventory.is_file():
            inventory = args.source_root / "tools" / "functions.tsv"
        if args.runtime_loader:
            masm = [] if args.masm_output else None
            code = generate_runtime_loader(inventory, args.source_root, masm)
            if args.masm_output:
                assembly = "\n".join(masm)
                if not args.masm_output.is_file() or args.masm_output.read_text(encoding="ascii") != assembly:
                    args.masm_output.write_text(assembly, encoding="ascii")
        else:
            if not args.kind or not args.table:
                parser.error("--kind and table path are required unless --runtime-loader is specified")
            code = generate(args.table.read_bytes(), inventory,
                args.source_root, args.kind)
        if not args.output.is_file() or args.output.read_text(encoding="ascii") != code:
            args.output.write_text(code, encoding="ascii")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
