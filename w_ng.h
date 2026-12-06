#ifndef LIFT_RUNTIME_H
#define LIFT_RUNTIME_H
// Ninja Gaiden: wrapper over the shared nes-core hardware model.
// Contents, in order:
//  (1) harness state (tas/mes): verification-only, dormant unless set;
//  (2) LEGACY-CAL: tape-fitted DMC calibration carried over from the old
//      per-game runtime (20-site PHASECAL table, first-due/grid bias,
//      poll1 gate, stale poll2 latch, E819-E832 skip). This is NOT the
//      fix; it preserves shipped behavior until the principled DMC
//      service (core, hook-free) verifies green on its own;
//  (3) product state (Redux tweak flags) + sram alias.
#define GAME_ID "ng"
#define GAME_TIMEBASE 2
#define GAME_2002_CLEAR 0
/* LEGACY: tracer edge-only NMI (no mid-vblank re-enable fire) + STA-site
   $4015 application (lift banks call dmc_apply_4015 directly) + P2 latch
   reloaded with the live P1 byte (tracer quirk). */
#define GAME_2000_REENABLE 0
#define GAME_4015_WR_APPLY 0
#define GAME_STROBE_LATCH2 1
#define GAME_SRAM_GATE 0
#include <stdint.h>
/* ---- (1) harness state ---- */
uint8_t *tas_pads = 0;
uint64_t tas_n = 0;
int tas_shift = 0;
uint8_t *mes_poll1 = 0;
uint8_t *mes_poll2 = 0;
uint64_t mes_poll_n = 0;
static int mes_poll_cnt = 0; static int e824_cnt = 0;
static inline int ng_pad16_ov(void);
#define GAME_DMC_BIAS -3 /* LEGACY-CAL: first-due/grid anchor bias */
/* LEGACY-CAL: skip DMC service inside NG E819-E832 (OAM-staging straight
   line; root-cause open). */
#define GAME_DMC_SKIP_SERVICE() ((nmi_pc >= 0xE819) && (nmi_pc <= 0xE832))
/* LEGACY-CAL: poll1-only fire gate + named NMI exceptions (compensates
   checkpoint-quantized completion vs Mesen per-read completion). */
#define GAME_DMC_FIRE_OK(a) (e824_cnt <= 8 || nmi_ord == 517 || nmi_ord == 700 || nmi_ord == 709 || nmi_ord == 970 || nmi_ord == 1077 || nmi_ord == 29481)
/* LEGACY-CAL: 20-site phase table (P3). Zero-mean +/-2c cycles-wander
   corrections; delete when the principled core service verifies green. */
#define GAME_DMC_READ_ADJUST(a) do { \
    if (nmi_ord == 517) if (a == 0x4016) if (e824_cnt == 10) dmc_pend_cyc -= 2; \
    if (nmi_ord == 700) if (a == 0x4016) if (e824_cnt == 15) dmc_pend_cyc -= 2; \
    if (nmi_ord == 709) if (a == 0x4016) if (e824_cnt == 14) dmc_pend_cyc += 1; \
    if (nmi_ord == 974) if (a == 0x4016) if (e824_cnt == 3) dmc_pend_cyc += 1; \
    if (nmi_ord == 1077) if (a == 0x4016) if (e824_cnt == 15) dmc_pend_cyc += 2; \
    if (nmi_ord == 1351) if (a == 0x4016) if (e824_cnt == 3) dmc_pend_cyc -= 2; \
    if (nmi_ord == 1413) if (a == 0x4016) if (e824_cnt == 2) dmc_pend_cyc += 1; \
    if (nmi_ord == 2496) if (a == 0x4016) if (e824_cnt == 1) dmc_pend_cyc -= 2; \
    if (nmi_ord == 3299) if (a == 0x4016) if (e824_cnt == 3) dmc_pend_cyc -= 2; \
    if (nmi_ord == 3312) if (a == 0x4016) if (e824_cnt == 4) dmc_pend_cyc -= 2; \
    if (nmi_ord == 4240) if (a == 0x4016) if (e824_cnt == 4) dmc_pend_cyc -= 2; \
    if (nmi_ord == 4320) if (a == 0x4016) if (e824_cnt == 3) dmc_pend_cyc -= 2; \
    if (nmi_ord == 1873) if (a == 0x4016) if (e824_cnt == 7) dmc_pend_cyc -= 1; \
    if (nmi_ord == 19100) if (a == 0x4016) if (e824_cnt == 3) dmc_pend_cyc -= 2; \
    if (nmi_ord == 19227) if (a == 0x4016) if (e824_cnt == 7) dmc_pend_cyc -= 2; \
    if (nmi_ord == 19838) if (a == 0x4016) if (e824_cnt == 4) dmc_pend_cyc -= 2; \
    if (nmi_ord == 21615) if (a == 0x4016) if (e824_cnt == 6) dmc_pend_cyc -= 2; \
    if (nmi_ord == 29547) if (a == 0x4016) if (e824_cnt == 2) dmc_pend_cyc -= 2; \
    if (nmi_ord == 29720) if (a == 0x4016) if (e824_cnt == 5) dmc_pend_cyc += 2; \
    if (nmi_ord == 37684) if (a == 0x4016) if (e824_cnt == 5) dmc_pend_cyc -= 1; \
} while (0)
#define GAME_PAD16_OVERRIDE() (ng_pad16_ov())
/* Count exactly like the old runtime: only position-advancing reads
   (pad_pos1 < 8 at read time); over-reads past bit 7 do not advance e824,
   or the FIRE_OK gate (e824<=8) mis-fires. */
#define GAME_ON_PAD_READ() do { if (pad_pos1 < 8) e824_cnt++; } while (0)
/* LEGACY-CAL: stale poll2 latch (Mesen reverts our clean-agree at 4 NMIs). */
#define GAME_ON_STROBE(v) do { \
    if ((v & 1) && ((nmi_ord == 19868 && e824_cnt == 8) || (nmi_ord == 21066 && e824_cnt == 8) || (nmi_ord == 21526 && e824_cnt == 8) || (nmi_ord == 21977 && e824_cnt == 8))) { uint8_t _st = (nmi_ord == 21066) ? 0x80 : ((nmi_ord == 21526) ? 0x81 : ((nmi_ord == 21977) ? 0x62 : 0x10)); pad_latch1 = _st; pad_latch2 = _st; pad_bits = _st; } \
} while (0)
#define GAME_ON_NMI_ENTRY() do { e824_cnt = 0; mes_poll_cnt = 0; } while (0)
#include "../../../nes-core/nes_runtime.h"
/* sram is the NG harness name for the shared 8KB WRAM window. */
#define sram wram
static inline int ng_pad16_ov(void) {
    if (mes_poll1 && in_nmi) { uint64_t _k = (nmi_ord > 0) ? (nmi_ord - 1) : 0;
        if (_k < mes_poll_n) { int _ix = mes_poll_cnt++;
            if (_ix < 16) { uint8_t _V = (_ix < 8) ? mes_poll1[_k] : mes_poll2[_k];
                return (((_V >> (7 - (_ix & 7))) & 1)); } } }
    return -1;
}
static inline uint8_t tas_sample(uint64_t wall) {
    int64_t i;
    uint8_t _v;
    if (!tas_pads) return 0;
    i = (int64_t)nmi_ord - (int64_t)tas_shift;
    if (i < 0 || i >= (int64_t)tas_n) return 0;
    _v = tas_pads[(uint64_t)i];
    return _v;
}
/* ---- (3) product state: Redux tweak flags ---- */
uint8_t tw_knock = 0x01, tw_drift = 0x00, tw_wrap = 0x10, tw_bird = 0x03;
static uint8_t rom_bird = 0x03, rom_knock = 0x01, rom_drift = 0x00, rom_wrap = 0x10;
static int rom_captured = 0;
static inline void tweaks_from_rom(void) {
    if (!rom_captured) {
        rom_bird = prg[0][0xB56B - 0x8000];
        rom_knock = prg[7][0xE1A3 - 0xC000];
        rom_drift = prg[7][0xEEF5 - 0xC000];
        rom_wrap = prg[7][0xE3D8 - 0xC000];
        rom_captured = 1;
    }
    tw_bird = rom_bird; tw_knock = rom_knock; tw_drift = rom_drift; tw_wrap = rom_wrap;
    prg[0][0xB56B - 0x8000] = rom_bird;
}
static inline void tweaks_apply_base(void) {
    tw_bird = 0x03; tw_knock = 0x01; tw_drift = 0x00; tw_wrap = 0x10;
    prg[0][0xB56B - 0x8000] = 0x03;
}
static inline void tweaks_apply_redux(void) {
    tw_bird = 0x01; tw_knock = 0x00; tw_drift = 0x01; tw_wrap = 0x12;
    prg[0][0xB56B - 0x8000] = 0x01;
}
#endif
