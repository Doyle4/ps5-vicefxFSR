/* vt_golden.h - ViceTuner's own tables for its 16 looks: a snapshot for tests/lookfx_test.cpp (the V4 golden test,
 * ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.4). Made on the host from ViceTuner v2.3.0 (github.com/HSgod/ViceTuner,
 * commit 3bc7287, GPL-3.0; HSgod and contributors): their src/vt/vt_timecycle.c compiled as it is, then for each look
 * vt_sliders_from_preset, vt_sliders_clamp and vt_build_shm with the automatic LOD scale 1.0. Each entry: the
 * timecycle index, the mode (0 SET, 1 MUL, 2 ADD) and the value's float bits. Do not edit by hand. */
#pragma once
#include <stdint.h>
struct vt_golden_entry
{
    uint16_t idx, mode;
    uint32_t bits;
};
struct vt_golden
{
    uint32_t preset;
    const char *name;
    uint32_t count;
    vt_golden_entry e[64];
};
static const struct vt_golden VT_GOLDEN[VT_PRESET_COUNT] = {
    {0, "Stock", 0, {}},
    {1, "Vice City Neon", 13, {{679, 1, 0x3f970a3du}, {680, 1, 0x3f666666u}, {681, 1, 0x3f9c28f6u}, {683, 2, 0x3cf5c28fu}, {685, 2, 0x3d4ccccdu}, {654, 1, 0x3fcccccdu}, {794, 2, 0x3e4ccccdu}, {796, 2, 0x3e4ccccdu}, {797, 2, 0x3e4ccccdu}, {648, 1, 0x40066666u}, {1313, 1, 0x40266666u}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}}},
    {2, "Crisp & Clear", 11, {{654, 1, 0x3f8a3d71u}, {794, 2, 0x3dcccccdu}, {796, 2, 0x3dcccccdu}, {797, 2, 0x3dcccccdu}, {648, 1, 0x3e800000u}, {844, 1, 0x3f933333u}, {1329, 1, 0x3fa66666u}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {3, "Filmic Cinema", 13, {{838, 0, 0x3ea3d70au}, {839, 0, 0x3eb33333u}, {844, 0, 0x40a00000u}, {654, 1, 0x3f6147aeu}, {794, 2, 0xbe19999au}, {796, 2, 0xbe19999au}, {797, 2, 0xbe19999au}, {648, 1, 0x3fa00000u}, {683, 2, 0xbd30f27du}, {684, 2, 0xbd30f27du}, {685, 2, 0xbd30f27du}, {844, 1, 0x3fb33333u}, {655, 0, 0x00000000u}}},
    {4, "Clear Night", 12, {{472, 1, 0x40400000u}, {679, 1, 0x3f70a3d7u}, {680, 1, 0x3f7ae148u}, {681, 1, 0x3f8ccccdu}, {654, 1, 0x3fa00000u}, {794, 2, 0x3f0ccccdu}, {796, 2, 0x3f0ccccdu}, {797, 2, 0x3f0ccccdu}, {648, 1, 0x3fc00000u}, {1313, 1, 0x40333333u}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}}},
    {5, "Miami Sunset", 12, {{679, 1, 0x3f9eb852u}, {680, 1, 0x3f851eb8u}, {681, 1, 0x3f47ae14u}, {683, 2, 0x3d4ccccdu}, {654, 1, 0x3fb33333u}, {794, 2, 0x3e19999au}, {796, 2, 0x3e19999au}, {797, 2, 0x3e19999au}, {648, 1, 0x3fe00000u}, {1313, 1, 0x3fc00000u}, {844, 1, 0x3fa00000u}, {655, 0, 0x00000000u}}},
    {6, "OLED True Black", 13, {{654, 1, 0x3f9c28f6u}, {794, 2, 0xbd4ccccdu}, {796, 2, 0xbd4ccccdu}, {797, 2, 0xbd4ccccdu}, {648, 1, 0x3f866666u}, {683, 2, 0xbd9374bcu}, {684, 2, 0xbd9374bcu}, {685, 2, 0xbd9374bcu}, {844, 1, 0x3fc66666u}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {7, "Natural Daylight", 13, {{679, 1, 0x3f75c28fu}, {680, 1, 0x3f800000u}, {681, 1, 0x3f866666u}, {654, 1, 0x3f733333u}, {794, 2, 0xbd4ccccdu}, {796, 2, 0xbd4ccccdu}, {797, 2, 0xbd4ccccdu}, {648, 1, 0x3f333333u}, {1329, 1, 0x3f99999au}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {8, "Gritty Liberty", 15, {{679, 1, 0x3f666666u}, {680, 1, 0x3f733333u}, {681, 1, 0x3f851eb8u}, {838, 0, 0x3e8f5c29u}, {844, 0, 0x40733333u}, {654, 1, 0x3ee66666u}, {794, 2, 0xbe99999au}, {796, 2, 0xbe99999au}, {797, 2, 0xbe99999au}, {648, 1, 0x3f4ccccdu}, {683, 2, 0xbcb0f27du}, {684, 2, 0xbcb0f27du}, {685, 2, 0xbcb0f27du}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {9, "Neo-Noir B&W", 11, {{654, 1, 0x00000000u}, {794, 2, 0xbdcccccdu}, {796, 2, 0xbdcccccdu}, {797, 2, 0xbdcccccdu}, {648, 1, 0x3fb9999au}, {683, 2, 0xbd6bedfbu}, {684, 2, 0xbd6bedfbu}, {685, 2, 0xbd6bedfbu}, {844, 1, 0x3fc00000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {10, "Cyberpunk 2084", 16, {{679, 1, 0x3f4ccccdu}, {680, 1, 0x3f87ae14u}, {681, 1, 0x3fa147aeu}, {685, 2, 0x3d4ccccdu}, {654, 1, 0x3faccccdu}, {794, 2, 0x3d4ccccdu}, {796, 2, 0x3d4ccccdu}, {797, 2, 0x3d4ccccdu}, {648, 1, 0x3fe00000u}, {1313, 1, 0x40400000u}, {683, 2, 0xbd4e703au}, {684, 2, 0xbd4e703au}, {685, 2, 0xbd4e703au}, {844, 1, 0x3fa66666u}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}}},
    {11, "80s VHS Retro", 12, {{679, 1, 0x3f8f5c29u}, {680, 1, 0x3f70a3d7u}, {681, 1, 0x3f8a3d71u}, {654, 1, 0x3f933333u}, {794, 2, 0x3dcccccdu}, {796, 2, 0x3dcccccdu}, {797, 2, 0x3dcccccdu}, {648, 1, 0x3feccccdu}, {683, 2, 0x3d6bedfdu}, {684, 2, 0x3d6bedfdu}, {685, 2, 0x3d6bedfdu}, {844, 1, 0x3f59999au}}},
    {12, "Tropical HDR", 14, {{679, 1, 0x3f851eb8u}, {680, 1, 0x3f8a3d71u}, {681, 1, 0x3f8f5c29u}, {654, 1, 0x3fc66666u}, {794, 2, 0x3e800000u}, {796, 2, 0x3e800000u}, {797, 2, 0x3e800000u}, {648, 1, 0x3f666666u}, {844, 1, 0x3fcccccdu}, {1329, 1, 0x3faccccdu}, {741, 0, 0x00000000u}, {655, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {13, "Teal & Orange", 19, {{679, 1, 0x3f933333u}, {680, 1, 0x3f75c28fu}, {681, 1, 0x3f6147aeu}, {683, 2, 0xbca3d70au}, {685, 2, 0x3d4ccccdu}, {838, 0, 0x3e99999au}, {844, 0, 0x4099999au}, {654, 1, 0x3fa00000u}, {794, 2, 0xbd4ccccdu}, {796, 2, 0xbd4ccccdu}, {797, 2, 0xbd4ccccdu}, {648, 1, 0x3f99999au}, {683, 2, 0xbd1374bcu}, {684, 2, 0xbd1374bcu}, {685, 2, 0xbd1374bcu}, {844, 1, 0x3fa66666u}, {655, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {14, "Vintage Sepia", 13, {{679, 1, 0x3fa00000u}, {680, 1, 0x3f87ae14u}, {681, 1, 0x3f3851ecu}, {654, 1, 0x3e4ccccdu}, {794, 2, 0x3d4ccccdu}, {796, 2, 0x3d4ccccdu}, {797, 2, 0x3d4ccccdu}, {648, 1, 0x3f99999au}, {683, 2, 0x3cdd2f19u}, {684, 2, 0x3cdd2f19u}, {685, 2, 0x3cdd2f19u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
    {15, "Emerald Cinema", 15, {{679, 1, 0x3f47ae14u}, {680, 1, 0x3f99999au}, {681, 1, 0x3f5c28f6u}, {838, 0, 0x3e8f5c29u}, {654, 1, 0x3f266666u}, {794, 2, 0xbdcccccdu}, {796, 2, 0xbdcccccdu}, {797, 2, 0xbdcccccdu}, {648, 1, 0x3fa00000u}, {683, 2, 0xbd22339eu}, {684, 2, 0xbd22339eu}, {685, 2, 0xbd22339eu}, {741, 0, 0x00000000u}, {822, 0, 0x00000000u}, {823, 0, 0x00000000u}}},
};
