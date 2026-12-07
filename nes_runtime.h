#ifndef NES_CORE_RUNTIME_H
#define NES_CORE_RUNTIME_H
// nes-core: shared NES hardware model for lifted MMC1 ports (v1).
// One core, four games. Per-game files are thin wrappers defining GAME_ID,
// game-specific lift accommodations, and (only where explicitly marked
// LEGACY-CAL) tape-fitted calibration carried over from the old per-game
// runtimes pending principled replacement. Nothing tape-specific lives here.
//
// Game-hook contract (all optional unless noted; defaults are the
// Mesen-faithful behavior):
//   GAME_ID                 required: short game tag for diagnostics.
//   GAME_TIMEBASE           required: 0=flat-240 (BM), 1=flat-wrap (FQ/JTS),
//                           2=oddeven (NG). Kill task: all games to 2.
//   GAME_2002_CLEAR         $2002 read clears vblank (HW truth; default 1).
//                           0 selects the ack scheme (NG legacy).
//   GAME_DMC_BIAS           added to DMC first-due/grid anchors (default 0).
//   GAME_DMC_FIRE_OK(a)     extra fire gate on a $4016/$4017/$4015 read
//                           (default 1). LEGACY use only.
//   GAME_DMC_READ_ADJUST(a) pend adjustment at service time (default no-op).
//                           LEGACY use only.
//   GAME_PAD16_OVERRIDE()   returns >=0 to override the $4016 data bit,
//                           -1 for normal path (default -1).
//   GAME_ON_PAD_READ()      called on every $4016 data read (default no-op).
//   GAME_ON_NMI_ENTRY()     called once per fired NMI, after tas_entry_fn
//                           (default no-op).
//   GAME_ON_STROBE(v)       called on $4016 strobe-assert (default no-op).
//   GAME_DMC_SKIP_SERVICE() when nonzero, dmc_service() returns immediately
//                           (default 0). LEGACY use only.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
uint8_t ram[0x800];
uint8_t wram[0x2000];
#define stk (ram + 0x100)
uint8_t prg[8][0x4000];
uint8_t *swbank = prg[0];
uint8_t A, X, Y, S, P;
uint8_t pad_bits;
int pad_pos1, pad_pos2, strobe;
int uw_abort;
int uw_888C;
int uw_9488;
int uw_9434;
int uw_9007;
const char *uw_caller;
const char *uw_callee;
uint64_t cycles;
uint16_t _cycpp;
uint16_t nmi_pc;
uint64_t nmi_next_edge;
int nmi_armed;
int in_nmi;
void (*nmi_fire_fn)(void);
uint8_t (*pad_sample_fn)(uint64_t);
void (*nmi_log_fn)(const char *, uint64_t);
int (*uw_local_fn)(const char *, const char *, const char *);
void (*tas_entry_fn)(void);
uint64_t nmi_ord = 0;
#ifndef GAME_DMC_BIAS
#define GAME_DMC_BIAS 0
#endif
#ifndef GAME_DMC_FIRE_OK
#define GAME_DMC_FIRE_OK(a) (1)
#endif
#ifndef GAME_DMC_READ_ADJUST
#define GAME_DMC_READ_ADJUST(a) do {} while (0)
#endif
#ifndef GAME_PAD16_OVERRIDE
#define GAME_PAD16_OVERRIDE() (-1)
#endif
#ifndef GAME_ON_PAD_READ
#define GAME_ON_PAD_READ() do {} while (0)
#endif
#ifndef GAME_ON_NMI_ENTRY
#define GAME_ON_NMI_ENTRY() do {} while (0)
#endif
/* WR $2000 mid-vblank NMI re-enable fire (HW truth; default 1). The NG
   tracer model has edge-only NMI (no re-enable fire), so the NG wrapper (ng-recomp/tools/lift/runtime.h) sets 0
   as LEGACY until the boot storm is proven to survive HW truth. */#ifndef GAME_2000_REENABLE
#define GAME_2000_REENABLE 1
#endif
/* WR $4015 applies the DMC enable/disable effect at WR time (default 1).
   NG lifted banks call dmc_apply_4015() directly from the STA site (+3c,
   Mesen-anchored), so the NG wrapper (ng-recomp/tools/lift/runtime.h) sets 0 to avoid double application. */
#ifndef GAME_4015_WR_APPLY
#define GAME_4015_WR_APPLY 1
#endif
/* Strobe-reload value for the P2 latch (default 0 = HW open-bus, like BM/JTS
   as-shipped). Old FQ/NG reloaded P2 with the live P1 byte (tracer quirk);
   the NG wrapper (ng-recomp/tools/lift/runtime.h) sets 1 as LEGACY until proven irrelevant. */
#ifndef GAME_STROBE_LATCH2
#define GAME_STROBE_LATCH2 0
#endif
/* $6000-$7FFF SRAM gated by MMC CHR0 bit4 (default 1 = BM/FQ/JTS as-shipped).
   Old NG accessed SRAM unconditionally, so the NG wrapper (ng-recomp/tools/lift/runtime.h) sets 0 as LEGACY. */
#ifndef GAME_SRAM_GATE
#define GAME_SRAM_GATE 1
#endif
/* ---- MMC1 serial control (all four ports are MMC1; verified NG header
   mapper 1 + mmc_shift model). ---- */
int mmc_shift = 0, mmc_count = 0;
uint8_t mmc_ctrl = 0x0C;
/* ---- PPU state ---- */
uint8_t vram[0x800];
uint8_t pal[32];
uint16_t ppu_addr;
int ppu_latch;
uint8_t ppu_buf;
uint8_t oam[0x100];
uint8_t oam_addr;
uint8_t chr[131072];
uint8_t scx, scy;
int sc_latch;
uint8_t reg2000;
uint8_t chr0, chr1;
uint8_t reg2001;
uint8_t ppu_openbus;
uint8_t pad_latch1, pad_latch2;
static inline void setZN(uint8_t v) {
    P = (uint8_t)((P & 0x7D) | (v == 0 ? 0x02 : 0) | (v & 0x80));
}
/* ---- frame model (selected by GAME_TIMEBASE) ----
   0 = flat 29781c walls, snap at scan 240 (BM legacy);
   1 = flat 29781c walls, snap at wrap 260->-1 (FQ/JTS legacy);
   2 = NTSC odd/even walls, Mesen-faithful power-on (NG):
       wall0 = [0,29781): full first frame, no skip (render off at its
       scan -1, Mesen PPU Reset starts scan -1/dot 340, frameCount 1).
       walls k>=1: odd walls 29781c (even frameCount, full), even walls
       29780c (odd frameCount + render on from F3, 1-dot skip).
       Every wall's VBLANK at fc 27394 (Mesen scan 241/cyc 1: 82183 PPU
       cycles = 27394.33 cpu; MESNMI = vblank+7 entry cycles exactly).
   VBLANK_START (27394) <-> Mesen scan 241 in all schemes. The unification
   task is to move every game to 2 and delete the flag. */
#ifndef GAME_TIMEBASE
#error "GAME_TIMEBASE required: 0=flat-240 (BM), 1=flat-wrap (FQ/JTS), 2=oddeven (NG)"
#endif
#ifndef GAME_2002_CLEAR
#define GAME_2002_CLEAR 1
#endif
#define CYCLES_PER_FRAME 29781
#define WALL_LEN_ODD 29781
#define WALL_LEN_EVEN 29780
#define WALL_PAIR (29781 + 29780)
#define VBLANK_START (27394)
#define WALL0_END 29781
#define SPRITE0_CYCLE 6200
#if GAME_TIMEBASE == 2
static inline uint64_t wall_of(uint64_t c) {
    if (c < (uint64_t)WALL0_END) return 0;
    { uint64_t t = c - (uint64_t)WALL0_END;
      uint64_t q = t / (uint64_t)WALL_PAIR;
      uint64_t r = t % (uint64_t)WALL_PAIR;
      if (r < (uint64_t)WALL_LEN_ODD) return 1 + 2 * q;
      return 2 + 2 * q; }
}
static inline uint64_t fc_of(uint64_t c) {
    if (c < (uint64_t)WALL0_END) return c;
    { uint64_t t = c - (uint64_t)WALL0_END;
      uint64_t r = t % (uint64_t)WALL_PAIR;
      if (r < (uint64_t)WALL_LEN_ODD) return r;
      return r - (uint64_t)WALL_LEN_ODD; }
}
#else
static inline uint64_t wall_of(uint64_t c) {
    return c / (uint64_t)CYCLES_PER_FRAME;
}
static inline uint64_t fc_of(uint64_t c) {
    return c % (uint64_t)CYCLES_PER_FRAME;
}
#endif
static uint64_t wall_no = 0;
static uint64_t pad_wall = 0;
static uint64_t vbl_ack_wall = (uint64_t)-1; static uint64_t ppu_mclk = 0; static uint64_t mcpu_clk = 108; static uint64_t synced_cyc = 9; static int ppu_scan = -1; static int ppu_dot = 340; static uint32_t ppu_frame = 1; static uint8_t vblank_on = 0; static uint64_t vbl_clear_wall = (uint64_t)-1; static uint8_t cpu_nmi = 0; static uint8_t cpu_nmi_prev = 0; static uint8_t need_nmi = 0; static uint8_t vbl_prev = 0; static uint8_t frame_pad = 0; static uint8_t presnap2_ram[2048]; static uint64_t presnap2_cyc; static uint8_t presnap2_S, presnap2_P, presnap2_A, presnap2_X, presnap2_Y; static uint16_t presnap2_pc; static uint64_t presnap2_wall = (uint64_t)-1; static int presnap2_scan, presnap2_dot; static uint8_t presnap2_vbl; static uint8_t polled_pad = 0; static uint8_t nmi_pad_frozen = 0; static uint64_t last_poll_cyc = 9; static uint64_t max_poll_gap = 0; static const char *max_gap_site = "none"; static uint64_t max_gap_wall = 0; static uint64_t max_gap_cyc = 0;
static uint8_t vbl_flag_ack = 0;
static uint8_t prevent_vbl = 0;
static uint64_t w2000_cyc = 0; static uint8_t w2000_old = 0; static int w2000_has = 0; static int w2000_done = 1;
static inline void presnap_now(void) {
    int _pi; presnap2_wall = wall_no; presnap2_cyc = cycles; for (_pi = 0; _pi < 2048; _pi++) presnap2_ram[_pi] = ram[_pi]; presnap2_S = S; presnap2_P = P; presnap2_A = A; presnap2_X = X; presnap2_Y = Y; presnap2_pc = nmi_pc; presnap2_scan = ppu_scan; presnap2_dot = ppu_dot; presnap2_vbl = vblank_on;
}
#if GAME_TIMEBASE == 2
static inline int in_vblank_raw(void) {
    return (fc_of(cycles)) >= (uint64_t)VBLANK_START;
}
#else
static inline int in_vblank_raw(void) {
    return (cycles % CYCLES_PER_FRAME) >= (uint64_t)VBLANK_START;
}
#endif
static inline __attribute__((unused)) int in_vblank(void) {
    return in_vblank_raw() && (wall_no != vbl_ack_wall);
}
#if GAME_TIMEBASE == 2
static inline void ppu_step(void) {
    if (ppu_dot < 340) {
        ppu_dot++;
        if (ppu_scan < 240) {
            if (ppu_scan == -1) {
                if (ppu_dot == 1) { vblank_on = 0; cpu_nmi = 0; }
                else if (ppu_dot == 339 && (ppu_frame & 1) && (reg2001 & 0x18)) { ppu_dot = 340; }
            }
        } else if (ppu_scan == 241 && ppu_dot == 1) {
            /* NMI iff enabled at vblank entry (edge rule shared with the
               tracer). No dot-exact $2002-vs-set suppress: at lifted insn
               granularity that race is quantization noise. */
            vblank_on = 1; if (reg2000 & 0x80) { cpu_nmi = 1; }
        }
    } else {
        ppu_dot = 0;
        ppu_scan++;
        if (ppu_scan > 260) { ppu_scan = -1; wall_no++; ppu_frame++; pad_wall = wall_no - 1; presnap_now(); }
        if (pad_sample_fn && !in_nmi) polled_pad = pad_sample_fn(wall_no);
    }
}
#else
static inline void ppu_step(void) {
    if (ppu_dot < 340) {
        ppu_dot++;
        if (ppu_scan < 240) {
            if (ppu_scan == -1) {
                if (ppu_dot == 1) { vblank_on = 0; cpu_nmi = 0; }
                else if (ppu_dot == 339 && (ppu_frame & 1) && (reg2001 & 0x18)) { ppu_dot = 340; }
            }
        } else if (ppu_scan == 241 && ppu_dot == 1) {
            /* $2000-vs-vblank race (BM battle-tested): a write landing in
               the 4c window before this dot takes effect one entry late. */
            if (!prevent_vbl) { vblank_on = 1; { uint8_t eff2000 = reg2000; uint64_t setM = ppu_mclk + 4; if (w2000_has && setM > w2000_cyc * 12ULL && setM <= (w2000_cyc + 4) * 12ULL) eff2000 = w2000_old; if (eff2000 & 0x80) { cpu_nmi = 1; } } }
            prevent_vbl = 0;
        }
    } else {
        ppu_dot = 0;
        ppu_scan++;
        if (ppu_scan > 260) { ppu_scan = -1;
#if GAME_TIMEBASE == 1
            wall_no++; ppu_frame++; pad_wall = wall_no - 1; presnap_now();
#endif
        }
#if GAME_TIMEBASE == 0
        else if (ppu_scan == 240) { wall_no++; ppu_frame++; pad_wall = wall_no - 1; presnap_now(); } else if (ppu_scan == 241) { if (pad_sample_fn) polled_pad = pad_sample_fn(wall_no); }
#else
        else if (ppu_scan == 241) { if (pad_sample_fn) polled_pad = pad_sample_fn(wall_no); }
#endif
    }
    if (!w2000_done && (ppu_mclk + 4) >= (w2000_cyc + 4) * 12ULL) { w2000_done = 1; if ((reg2000 & 0x80) && vblank_on) { cpu_nmi = 1; } }
}
#endif
static inline void dmc_service(uint16_t a);
static inline void dmc_advance(uint64_t target);
static inline void dmc_span(uint16_t nrmask);
static uint16_t dmc_span_nrmask;
#if GAME_TIMEBASE == 2
static inline void sync_dots(void) {
    if (cycles != synced_cyc) {
        synced_cyc = cycles;
        dmc_advance(cycles);
        { uint64_t _fc = fc_of(cycles);
          uint64_t _w0 = wall_of(cycles);
          uint8_t _vb = (_fc >= (uint64_t)VBLANK_START) && (_w0 != vbl_clear_wall);
          /* F23 REVERTED 2026-12-06: edge+1 (VBLANK_START+1) tested worse:
             mespoll fires 4/8exact -> 2/8exact; poll-bus -1(exact) -> +1(2c late).
             Level fire at first checkpoint >= V stands (per-insn polls give
             insn-end granularity already). */
          if (_vb && !vbl_prev && (reg2000 & 0x80)) { cpu_nmi = 1; }
          if (!_vb && vbl_prev) { cpu_nmi = 0; }
          if (_vb && !vbl_prev) vbl_flag_ack = 0;
          vbl_prev = _vb;
          vblank_on = _vb;
          /* NMI level invariant: cpu_nmi tracks enable-AND-vblank, and all
             firings funnel through the single edge below. Rise-with-enable
             is recorded here: without it the handler WR-2000-enable looks
             like a re-enable edge and NMI fires twice per frame (BM f1801
             fork root cause). Mid-vblank re-enable still fires via the
             same edge. NG (REENABLE 0) unaffected: WR never sets cpu_nmi
             there, and rise/edge firing matches the old direct set. */
          if (cpu_nmi && !cpu_nmi_prev) { need_nmi = 1; }
          cpu_nmi_prev = cpu_nmi;
          { uint64_t _w = wall_of(cycles);
            if (_w != wall_no) { wall_no = _w; pad_wall = wall_no - 1;
              if (pad_sample_fn && !in_nmi) polled_pad = pad_sample_fn(wall_no);
              ppu_frame++;
              presnap_now(); } } } }
}
#else
static inline void sync_dots(void) {
    if (cycles != synced_cyc) {
        dmc_advance(cycles);
        mcpu_clk += (cycles - synced_cyc) * 12ULL;
        synced_cyc = cycles;
        uint64_t target = mcpu_clk - 1;
        while (ppu_mclk + 4 <= target) { ppu_step(); ppu_mclk += 4; }
        if (cpu_nmi && !cpu_nmi_prev) { need_nmi = 1; }
        cpu_nmi_prev = cpu_nmi;
    }
}
#endif
static inline void nmi_poll(const char *site);
static void nmi_fire_now(uint64_t frame, const char *site) {
    if (tas_entry_fn) tas_entry_fn();
    GAME_ON_NMI_ENTRY();
    frame_pad = pad_sample_fn ? pad_sample_fn(wall_no) : 0; pad_bits = frame_pad; nmi_pad_frozen = frame_pad;
    nmi_ord++;
    { uint8_t sP = P;
      uint8_t sS = S;
      in_nmi = 1;
      cycles += 1; sync_dots(); dmc_service(0xFFFF);
      cycles += 1; sync_dots(); dmc_service(0xFFFF);
      dmc_span(1); cycles += 1; sync_dots(); dmc_service(0xFFFF);
      dmc_span(1); cycles += 1; sync_dots(); dmc_service(0xFFFF);
      dmc_span(1); cycles += 1; sync_dots(); dmc_service(0xFFFF);
      cycles += 1; sync_dots(); dmc_service(0xFFFF);
      cycles += 1; sync_dots(); dmc_service(0xFFFF);
      stk[S] = (uint8_t)(nmi_pc >> 8); S = (uint8_t)(S - 1);
      stk[S] = (uint8_t)(nmi_pc & 0xFF); S = (uint8_t)(S - 1);
      stk[S] = (uint8_t)((P | 0x20) & 0xEF); S = (uint8_t)(S - 1);
      sync_dots();
      nmi_poll("auto");
      if (nmi_fire_fn) nmi_fire_fn();
      in_nmi = 0;
      /* S-NEUTRALITY: a correct NMI handler leaves S as found (HW-observed);
         never propagate emulator-side imbalance. */
      /* RTI-EXIT: no cycles here — the lifted RTI (FA1F cycles+=6) already
         charges the 6-cycle return. The old 6x tail double-counted (+6/NMI). */
      if (S != sS) { S = sS; }
      P = sP; }
    if (nmi_log_fn) nmi_log_fn(site, frame);
}
static inline void nmi_poll(const char *site) {
    if (!nmi_armed || !nmi_fire_fn) return;
    { uint64_t _gap = cycles - last_poll_cyc; if (_gap > max_poll_gap) { max_poll_gap = _gap; max_gap_site = site; max_gap_wall = wall_no; max_gap_cyc = cycles; } }
    last_poll_cyc = cycles;
    sync_dots();
    dmc_service(0xFFFF);
    if (wall_no != presnap2_wall) { presnap_now(); }
    if (in_nmi) return;
    if (need_nmi) {
        need_nmi = 0;
        nmi_fire_now(wall_no, site);
    }
}
static inline int vram_phys(uint16_t a) {
    uint16_t b = a;
    if (b >= 0x3000) b -= 0x1000;
    b -= 0x2000;
    int nt = (b >> 10) & 3;
    int off = b & 0x3FF;
    int mir = mmc_ctrl & 3;
    int phys;
    if (mir == 0) phys = 0;
    else if (mir == 1) phys = 1;
    else if (mir == 2) phys = (nt & 1);
    else phys = (nt >> 1);
    return phys * 0x400 + off;
}
static uint8_t ppu_memread(uint16_t a) {
    if (a < 0x2000) return 0;
    if (a >= 0x3F00) {
        int idx = (a - 0x3F00) & 0x1F;
        if ((idx & 3) == 0) idx &= 0x0F;
        return pal[idx];
    }
    return vram[vram_phys(a)];
}
static void ppu_memwrite(uint16_t a, uint8_t v) {
    if (a < 0x2000) return;
    if (a >= 0x3F00) {
        int idx = (a - 0x3F00) & 0x1F;
        if ((idx & 3) == 0) idx &= 0x0F;
        pal[idx] = v;
        return;
    }
    vram[vram_phys(a)] = v;
}
/* ---- PPU event ring (mid-frame raster splits for replay/render) ----
   WR() only appends (wall,scan)-tagged events, never clears. */
#define PPU_EV_MAX 256
typedef struct { uint8_t kind; uint8_t a; uint8_t b; int16_t scan; uint32_t wall; } PpuEv;
PpuEv ppu_ev[PPU_EV_MAX];
unsigned ppu_ev_head = 0;
unsigned ppu_ev_ovf = 0;
unsigned ppu_ev_total = 0;
/* app-owned cursors over the ring (NG replay renderer: last-drained head
   + render count). Written by the app, never by WR/push. */
unsigned ppu_ev_last = 0;
unsigned ppu_ev_renders = 0;
uint8_t b_reg2000 = 0, b_reg2001 = 0, b_scx = 0, b_scy = 0;
uint8_t b_chr0 = 0, b_chr1 = 0, b_ctrl = 0x0C;
static inline int ppu_ev_scan(void) {
    uint64_t fc = fc_of(cycles);
    long s = (long)((fc * 3u) / 341u) - 1L;
    if (s < -1L) s = -1L;
    if (s > 260L) s = 260L;
    return (int)s;
}
static inline void ppu_ev_push(uint8_t kind, uint8_t a, uint8_t b) {
    unsigned i = ppu_ev_head;
    if (i < (unsigned)PPU_EV_MAX) {
        ppu_ev[i].kind = kind; ppu_ev[i].a = a; ppu_ev[i].b = b;
        ppu_ev[i].scan = (int16_t)ppu_ev_scan(); ppu_ev[i].wall = (uint32_t)wall_no; ppu_ev_head = i + 1; ppu_ev_total++;
    } else ppu_ev_ovf++;
}
static inline void ppu_ev_reset(void) { ppu_ev_head = 0; }
/* ---- audio register stream (frontend APU synthesis) ---- */
typedef struct { uint16_t a; uint8_t v; uint8_t _r; uint32_t c; } ApuEv;
ApuEv apu_ring[256];
int apu_head;
/* app-visible write counters (NG status readout; zeroed by the app each
   frame after sampling). Incremented in WR()/MMC paths below. */
uint32_t dbg_ppu_w2000 = 0, dbg_ppu_w2001 = 0, dbg_ppu_w2005 = 0;
uint32_t dbg_mmc_commit = 0;
/* ---- pixel-accurate sprite0 hit (OAM0 vs BG overlap) ----
   First visible scanline where sprite 0 has an opaque pixel over an
   opaque BG pixel (x 0..255, left-clip honored, 8x8/8x16, H/V flip,
   8K/4K CHR banks). Cached per frame+state. No overlap -> SPRITE0_CYCLE
   fallback. chr[] tile memory is filled by engine glue for games that
   need it; all-zero chr[] computes no overlap (prior behavior). */
static int spr0_cache_scan = -2;
static int spr0_cache_x = 0;
static uint64_t spr0_cache_wall = (uint64_t)-1;
static uint8_t spr0_cache_key[11];
/* harness-visible hit-accounting (NG TAS harness log line). */
static uint64_t spr0_n_computed = 0, spr0_n_fallback = 0;
static inline int sprite0_bg_opaque(int xx, int yy) {
  int mir = mmc_ctrl & 3;
  int base = reg2000 & 3;
  int vx, vy, nt, tx, ty, bv;
  if (mir == 2) {
    vx = ((((base & 1) * 256) + scx + xx) % 512);
    vy = ((scy + yy) % 240);
    nt = (vx >= 256) ? 1 : 0;
    tx = ((vx & 255) >> 3); ty = (vy >> 3);
    bv = nt ? 1024 : 0;
  } else if (mir == 3) {
    vx = ((scx + xx) & 255);
    vy = ((((base >> 1) & 1) * 240) + scy + yy) % 480;
    nt = (vy >= 240) ? 1 : 0;
    tx = (vx >> 3); ty = (((nt ? (vy - 240) : vy)) >> 3);
    bv = nt ? 1024 : 0;
  } else {
    vx = ((scx + xx) & 255); vy = ((scy + yy) % 240);
    tx = (vx >> 3); ty = (vy >> 3);
    bv = (mir == 1) ? 1024 : 0;
  }
  {
    int t = vram[bv + ty * 32 + tx];
    int m8 = !(mmc_ctrl & 16);
    int b0 = m8 ? (chr0 & 254) : chr0;
    int b1 = m8 ? (chr0 & 254) : chr1;
    int bb = (reg2000 & 16) ? b1 : b0;
    int off = bb * 4096 + t * 16;
    int lo = chr[off + (vy & 7)];
    int hi = chr[off + (vy & 7) + 8];
    int col = vx & 7;
    int bit = ((lo >> (7 - col)) & 1) | (((hi >> (7 - col)) & 1) << 1);
    return (bit != 0);
  }
}
static inline int sprite0_hit_scan(void) {
  uint8_t key[11];
  int i, same, s, xx_first;
  key[0] = oam[0]; key[1] = oam[1]; key[2] = oam[2]; key[3] = oam[3];
  key[4] = reg2000; key[5] = reg2001; key[6] = scx; key[7] = scy;
  key[8] = chr0; key[9] = chr1; key[10] = mmc_ctrl;
  same = (spr0_cache_wall == wall_no);
  for (i = 0; same && i < 11; i++) if (key[i] != spr0_cache_key[i]) same = 0;
  if (same) return spr0_cache_scan;
  for (i = 0; i < 11; i++) spr0_cache_key[i] = key[i];
  spr0_cache_wall = wall_no;
  s = -1; xx_first = 0;
  if ((reg2001 & 24) == 24) {
    uint8_t oy = oam[0];
    if (oy < 239) {
      uint8_t ti = oam[1], at = oam[2];
      int ox = oam[3];
      int big = (reg2000 & 32) ? 1 : 0;
      int hh = big ? 16 : 8;
      int fx = (at & 64) ? 1 : 0, fy = (at & 128) ? 1 : 0;
      int m8 = !(mmc_ctrl & 16);
      int rb0 = m8 ? (chr0 & 254) : chr0;
      int rb1 = m8 ? (chr0 & 254) : chr1;
      int r;
      for (r = 0; r < hh && s < 0; r++) {
        int yy = ((int)oy) + 1 + r;
        if (yy < 0 || yy > 239) continue;
        {
          int rr = fy ? (hh - 1 - r) : r;
          int off, lo, hi, q;
          if (big) {
            int b4 = m8 ? (rb0 + (ti & 1)) : (((ti & 1) ? rb1 : rb0));
            off = b4 * 4096 + ((ti & 254) + (rr >> 3)) * 16;
          } else {
            int sb = m8 ? rb0 : (((reg2000 & 8) ? rb1 : rb0));
            off = sb * 4096 + ((int)ti) * 16;
          }
          lo = chr[off + (rr & 7)];
          hi = chr[off + (rr & 7) + 8];
          for (q = 0; q < 8; q++) {
            int xx = ox + q;
            int cc, v;
            if (xx < 0 || xx > 255) continue;
            if (!(reg2001 & 4) && xx < 8) continue;
            cc = fx ? (7 - q) : q;
            v = ((lo >> (7 - cc)) & 1) | (((hi >> (7 - cc)) & 1) << 1);
            if (!v) continue;
            if (!(reg2001 & 2) && xx < 8) continue;
            if (sprite0_bg_opaque(xx, yy)) { s = yy; xx_first = xx; break; }
          }
        }
      }
    }
  }
  spr0_cache_scan = s; spr0_cache_x = xx_first;
  return s;
}
static inline uint64_t sprite0_hit_cycle(void) {
  int s = sprite0_hit_scan();
  if (s < 0) { spr0_n_fallback++; return (uint64_t)SPRITE0_CYCLE; }
  spr0_n_computed++;
  return (uint64_t)((((uint64_t)s * 341u) + (uint64_t)(uint16_t)spr0_cache_x) / 3u);
}
/* ---- DMC sample-fetch hijack (Mesen-faithful) ----
   A pending fetch hijacks the next CPU READ of any kind (Mesen CPU.cpp
   ProcessPendingDma runs at the start of every MemoryRead, incl
   opcode/operand/dummy reads). Servicing happens at every lifted
   checkpoint: RD entry (real read addr, for $4016 side effects), WR
   entry via dmc_poll(), and nmi_poll() (pure-register stretches).
   Sentinel 0xFFFF = not-a-read. Steal cost is 3c/4c by trigger parity.
   Fire rule: due == data-1 at a $4016/$4017 read (same-cycle tie goes
   to the read, no double-clock, like Mesen). */
static uint8_t dmc_reg4010 = 0, dmc_reg4012 = 0, dmc_reg4013 = 0;
static uint8_t dmc_enabled = 0, dmc_loop = 0;
static uint16_t dmc_cur_addr = 0; static uint16_t dmc_bytes_left = 0;
static uint64_t dmc_pend_cyc = 0;
static uint64_t dmc_grid_cyc = 0;
static int dmc_steal_on = 1;
static int in_oam_dma = 0;
static uint16_t dmc_period = 427, dmc_timer = 427;
static uint8_t dmc_bits = 8, dmc_buf_empty = 1;
static int dmc_need_init = 0, dmc_xfer_pending = 0;
static uint64_t dmc_clk_prev = 0;
static uint64_t dmc_last_4016_bus = ~(uint64_t)0;
static uint64_t dmc_last_4017_bus = ~(uint64_t)0;
/* ---- DMC trigger-exact completion: principled model, no calibration ----
   Mesen completes a transfer at the first read STRICTLY after the due
   (tt=due+1; needHalt is set during due, first hijackable read is due+1;
   8/8 oracle eats have bus==due+1, exactly one such due per truth frame).
   Lifted spans report non-read cycles via dmc_span(); dmc_advance records
   recent spans and completes each due at its exact trigger with the Mesen
   steal: trigger-even costs 3c, trigger-odd 4c, short steal inside OAM DMA.
   Eat iff tt equals the RD-time 4016/17 bus (SKIPFIRST alias: no eat). */
#define DSPAN_N 32
static uint64_t dspan_s[DSPAN_N];
static uint16_t dspan_n[DSPAN_N];
static uint16_t dspan_m[DSPAN_N];
static int dspan_h = 0;
static int dspan_c = 0;
static uint16_t dmc_span_nrmask = 0;
/* Lift calls this right after spans holding non-read cycles, bit i set
   means span cycle i is a write or internal cycle. All-read spans need
   no call. */
static inline void dmc_span(uint16_t nrmask) { dmc_span_nrmask = nrmask; }
static inline void dspan_push(uint64_t s, uint64_t e) {
    if (e <= s) { dmc_span_nrmask = 0; return; }
    dspan_s[dspan_h] = s;
    dspan_n[dspan_h] = (uint16_t)((e - s) > 65535u ? 65535u : (e - s));
    dspan_m[dspan_h] = dmc_span_nrmask;
    dspan_h = (dspan_h + 1) & (DSPAN_N - 1);
    if (dspan_c < DSPAN_N) dspan_c++;
    dmc_span_nrmask = 0;
}
static inline int dmc_nonread(uint64_t c) {
    int i;
    for (i = 0; i < dspan_c; i++) {
        int k = (dspan_h - 1 - i) & (DSPAN_N - 1);
        if (c >= dspan_s[k] && c < dspan_s[k] + (uint64_t)dspan_n[k]) {
            uint64_t o = c - dspan_s[k];
            if (o >= 16u) return 0;
            return (int)((dspan_m[k] >> o) & 1u);
        }
    }
    return 0;
}
static inline uint64_t dmc_trigger(uint64_t due) {
    /* tt = first read AT-or-after due. PROBE SEMANTICS (audited
       2026-12-07 in mesen-src): MESPC logs _cycleCount at Exec entry
       (= insn start S, matches lifted nmi_poll sites 1:1 - every
       anchor 0 delta); MESPAD logs _cycleCount in ControlManager
       AFTER that cycle StartCpuCycle ticked, i.e. MESPAD = bus+1.
       True bus = site+3 (LDA abs) = WALK16+3 = MESPAD-1. The 8/8
       oracle eats have MESPAD == MESDUE+1, i.e. TRUE bus == due.
       So the hijacked read is the one AT due (strictly-greater
       in _cycleCount/MESPAD convention = at-or-after in true-bus
       convention). F9 strictly-greater scare (MESPAD==due+1 read as
       bus==due+1) was a convention error - buscheck 8/8 + spurcheck
       0/4 stand, reinterpreted: eats iff true-bus == due. Our bus
       (RD-at-site + 3) IS true-bus, our pend == MESDUE 1:1, so
       tt = due is the Mesen-faithful rule. DO NOT refit. Charge
       steal(tt); eat iff tt == RD-time 4016/17 bus. */
uint64_t tt = due;
    int g = 0;
    while (dmc_nonread(tt) && g++ < 24) tt++;
    return tt;
}
static inline unsigned dmc_steal_for(uint64_t trig) {
    /* In-OAM short steal (kept): oracle OAM-length regression (593 OAMs)
       shows NET +2 per mid-OAM due (1-due: 516/515; 2-dues: 517/518) -
       lump add must equal NET to avoid window feedback (add=3 verified
       2026-12-06 to catch edge dues -> OAM 520/521 runaways -> FIRE
       collapse). Post runs -1/dues (known); fixed properly only by a slot-
       sharing OAM machine (planned), not by lump. */
    if (in_oam_dma) return 2u;
    /* H-UNI 2026-12-07: uniform 4 (oamcost: mes due->FETCH = 4 eat or
       not, either parity). Old {even:3,odd:4} undercharged even non-eats
       by 1 and F1 eat+1 overcharged odd eats by 1 (f306 odd-eat step 29
       vs oracle 28). Eat costs 4 like everything else; the bit loss
       itself is free (halt-consume dummy). In-OAM stays 2 (slot-shared
       NET, oracle table). */
    (void)trig;
    return 4u;
}
static inline void dmc_finish_transfer(void) {
    dmc_buf_empty = 0; dmc_xfer_pending = 0;
    dmc_cur_addr++; if (dmc_cur_addr == 0) dmc_cur_addr = 0x8000;
    dmc_bytes_left--;
    if (dmc_bytes_left == 0) {
        if (dmc_loop) {
            dmc_bytes_left = (uint16_t)(((uint64_t)dmc_reg4013 * 16u + 1u) & 0xFFFFu);
            dmc_cur_addr = (uint16_t)(0xC000u | ((uint16_t)dmc_reg4012 << 6));
        } else dmc_enabled = 0;
    }
}
static inline void dmc_clock_tick(void) {
    if (--dmc_bits == 0) {
        dmc_bits = 8;
        if (!dmc_buf_empty) { dmc_buf_empty = 1; if (dmc_bytes_left > 0) dmc_xfer_pending = 1; }
    }
}
static inline void dmc_advance(uint64_t target) {
    dspan_push(dmc_clk_prev, target);
    int64_t toRun = (int64_t)target - (int64_t)dmc_clk_prev;
    if (toRun <= 0) { dmc_clk_prev = target; return; }
    if (dmc_need_init > 0) {
        int64_t n = toRun < (int64_t)dmc_need_init ? toRun : (int64_t)dmc_need_init;
        int64_t _ni0 = (int64_t)dmc_need_init;
        uint64_t _cp0 = dmc_clk_prev;
        int _wp0 = dmc_xfer_pending;
        dmc_need_init -= (int)n;
        if (dmc_need_init == 0 && dmc_buf_empty && dmc_bytes_left > 0) dmc_xfer_pending = 1;
        if (dmc_need_init == 0 && dmc_xfer_pending) { dmc_pend_cyc = _cp0 + (uint64_t)_ni0 + (uint64_t)GAME_DMC_BIAS; dmc_grid_cyc = dmc_pend_cyc; }
    }
{ uint64_t t = dmc_timer;
      { int _wp = dmc_xfer_pending; while (toRun > (int64_t)t) { toRun -= (int64_t)(t + 1); dmc_clk_prev += t + 1; int _wrap = (dmc_bits == 1); int _preP = dmc_xfer_pending; dmc_clock_tick(); if (_wrap) { dmc_grid_cyc = dmc_clk_prev; if (!_preP && dmc_xfer_pending && !_wp && dmc_need_init == 0) { dmc_pend_cyc = dmc_grid_cyc + (uint64_t)GAME_DMC_BIAS; _wp = 1; } } t = dmc_period; } }
      dmc_timer = (uint16_t)(t - (uint64_t)toRun); dmc_clk_prev = target; }
}
static const int DMC_RATE_CYC[16] = {428,380,340,320,286,254,226,214,190,160,142,128,106,84,72,54};
static inline int dmc_active_now(void) { return dmc_bytes_left > 0; }
#ifndef GAME_DMC_SKIP_SERVICE
#define GAME_DMC_SKIP_SERVICE() (0)
#endif
#ifndef GAME_ON_STROBE
#define GAME_ON_STROBE(v) do {} while (0)
#endif
static inline void dmc_service(uint16_t a) {
    /* NG LEGACY skip applies to sentinel (pure-register) servicing only;
       real reads in the window still service (they are hijack points). */
    if (a == 0xFFFF && GAME_DMC_SKIP_SERVICE()) return;
    if (dmc_steal_on && dmc_enabled && dmc_bytes_left > 0 && dmc_xfer_pending) {
        GAME_DMC_READ_ADJUST(a);
        uint64_t _rc = cycles; uint64_t _tt = dmc_trigger(dmc_pend_cyc);
        if (_rc < _tt) return;
        int _e16 = (_tt == dmc_last_4016_bus) && ((dmc_cur_addr & 0x1Fu) != 0x16u);
        int _e17 = (_tt == dmc_last_4017_bus) && ((dmc_cur_addr & 0x1Fu) != 0x17u);
        /* F8 race-decoupled eat: transfer completes at first service rc>=tt (any a), but Mesen eats iff the TRIGGER was a 016/017 bus read. Eat iff tt equals the RD-time 016/017 bus. SKIPFIRST alias: no eat. */
        int _exact = (_e16 || _e17);
        unsigned _scAdd = dmc_steal_for(_tt); /* Mesen trigger map: even 3, odd 4; in-OAM net walk +2 (oracle: mid-OAM fetch delta 4 on even trigger, 1 shared) */
        /* OAM-DMA short steal (Mesen-validated NG model): a fetch hijacking
           one of the 256 sprite byte-reads steals 1-2c, not the usual 3-4c. */
        /* F1 (Mesen ground truth 8/8 eats): a same-address eat costs steal+1, not steal (dummy consumes a controller bit; even-T net +4). SKIPFIRST alias path eats nothing, adds nothing. */ 
        int _eat = (_exact && GAME_DMC_FIRE_OK(a));
        unsigned _add = _scAdd; /* H-UNI: eat bit is free; total 4 via steal */ /* F1: eat costs steal+1 (mes even-T net +4); EXP-NOEAT1 falsified 2026-12-07 (fires identical, walk +/-2 only) */

        if (_eat) {
            if (_e16 && pad_pos1 < 8) pad_pos1++;
            if (_e17 && pad_pos2 < 8) pad_pos2++;
        }
        dmc_finish_transfer();
        /* F9: pending already cleared above; charging now recurses safely (dense service sees no pending). */
        cycles += _add; sync_dots();
    }
}
static inline void dmc_poll(void) {
    dmc_service(0xFFFF);
}
/* DMC $4015 effect applies at the STA-write cycle (+3), not the insn
   start. The lift calls this from the site after advancing 3 cycles. */
static inline void dmc_apply_4015(uint8_t v) {
    if (v & 0x10) {
        if (dmc_bytes_left == 0) {
            uint64_t _bytes = (uint64_t)dmc_reg4013 * 16u + 1u;
            dmc_loop = (dmc_reg4010 & 0x40) ? 1 : 0;
            dmc_enabled = 1;
            dmc_cur_addr = (uint16_t)(0xC000u | ((uint16_t)dmc_reg4012 << 6));
            dmc_bytes_left = (uint16_t)(_bytes & 0xFFFFu);
            /* Mesen-faithful enable (DeltaModulationChannel::SetEnabled/ProcessClock/Run):
               enable arms a 2/3-cycle start delay; the transfer starts at expiry
               only if the read buffer is empty. On a restart the old byte is still
               buffered, so the start waits for the bit-drain wrap on the old grid
               (never an immediate due). First enable (buffer boots empty) fires
               +2/3 as before. */
            dmc_need_init = (int)(((cycles & 1u) == 0u) ? 2 : 3); dmc_xfer_pending = 0;
        }
    } else { dmc_enabled = 0; dmc_bytes_left = 0; dmc_xfer_pending = 0; }
}
static uint8_t RD(uint16_t a) { sync_dots();
    /* F10: record 016/017 bus cycle at READ time (bus = PC+3 for absolute reads). The completing service (sentinel or tail, rc>=tt) eats iff tt equals this bus; recording at service time loses to dense sentinels. */
    if (a == 0x4016) dmc_last_4016_bus = cycles + 3u;
    if (a == 0x4017) dmc_last_4017_bus = cycles + 3u;
    /* NOTE: $4016 reads do NOT auto-service here. The hijack must be
       offered post-read (post-LDA timing, anchor 2); each game's lift
       inserts explicit dmc_service(0x4016) points after its poll reads
       (NG: bank7 tail + bank3 sites). Pre-read servicing would shift
       the anchor by the LDA cost. */
    if (a != 0x4016) dmc_service(a);

    if (a >= 0xC000) return prg[7][a - 0xC000];
    if (a >= 0x8000) return swbank[a - 0x8000];
    if (a < 0x2000) return ram[a & 0x7FF];
    if (a < 0x4000) {
        int r = a & 7;
        if (r == 2) {
#if GAME_2002_CLEAR
            /* HW-faithful: read clears the vblank flag (and can suppress a
               same-dot vblank entry). Kill task: prove NG's boot storm
               survives this and delete the ack scheme. */
            uint8_t v = 0;
            if (vblank_on) { v |= 0x80; }
            { uint64_t _fc = fc_of(cycles); if ((reg2001 & 0x18) && (_fc >= sprite0_hit_cycle())) { v |= 0x40; } }
            ppu_latch = 0;
            sc_latch = 0;
            if (ppu_scan == 241 && ppu_dot == 0) { prevent_vbl = 1; }
#if GAME_TIMEBASE == 2
            if (vblank_on) { vbl_clear_wall = wall_of(cycles); }
#endif
            vblank_on = 0;
            cpu_nmi = 0;
#else
            uint8_t v = 0;
            { uint64_t _fc = fc_of(cycles);
            if (vblank_on && !vbl_flag_ack) { v |= 0x80; }
            if ((reg2001 & 0x18) && (_fc >= sprite0_hit_cycle())) { v |= 0x40; } }
            ppu_latch = 0;
            sc_latch = 0;
            vbl_flag_ack = 1;
#endif
            ppu_openbus = (uint8_t)((ppu_openbus & 0x1F) | (v & 0xE0));
            return (uint8_t)(v | (ppu_openbus & 0x1F));
        }
        if (r == 4) { ppu_openbus = oam[oam_addr]; return ppu_openbus; }
        if (r == 7) {
            uint16_t rpc = ppu_addr;
            uint8_t out;
            if (rpc >= 0x3F00) {
                int idx = (rpc - 0x3F00) & 0x1F;
                if ((idx & 3) == 0) idx &= 0x0F;
                out = pal[idx];
                ppu_openbus = (uint8_t)((ppu_openbus & 0xC0) | (out & 0x3F));
                ppu_buf = ppu_memread(rpc & 0x2FFF);
            } else {
                out = ppu_buf;
                ppu_openbus = out;
                ppu_buf = ppu_memread(rpc);
            }
            ppu_addr = rpc + ((reg2000 & 4) ? 32 : 1);
            return out;
        }
        return ppu_openbus;
    }
    if (a == 0x4015) return (uint8_t)(dmc_active_now() ? 0x10 : 0x00);
    /* $4016/$4017 open bus: HW returns bus junk in upper bits (Mesen: 0x40
       constant, verified $20=0x40 pad0 / 0x41 RIGHT). Bit0 is the live pad
       bit. Port 2 with no controller reads 0 (like Mesen). */
    if (a == 0x4016) {
        if (strobe) {
            if (pad_sample_fn) { uint8_t live = in_nmi ? nmi_pad_frozen : polled_pad; return (uint8_t)((live & 1) | 0x40); }
            return (uint8_t)((pad_latch1 & 1) | 0x40);
        }
        { int _ov = GAME_PAD16_OVERRIDE();
          if (_ov >= 0) return (uint8_t)((_ov & 1) | 0x40);
          GAME_ON_PAD_READ();
          if (pad_pos1 < 8) { uint8_t _b = (uint8_t)(((pad_latch1 >> pad_pos1) & 1) | 0x40); pad_pos1++; return _b; } }
        return 0x40;
    }
    if (a == 0x4017) {
        if (strobe) return 0x40;
        if (pad_pos2 < 8) return (uint8_t)(((pad_latch2 >> (pad_pos2++)) & 1) | 0x40);
        return 0x40;
    }
    if (a >= 0x6000) return (GAME_SRAM_GATE && (chr0 & 0x10)) ? 0 : wram[a - 0x6000];
    return 0;
}
/* Harness-assigned flag (engine --wrtrace). Declared here so generated
   engine files compile; read nowhere (dead switch, do not revive). */
int tas_wr_trace = 0;
static void WR(uint16_t a, uint8_t v) { sync_dots(); dmc_poll();

    if (a < 0x2000) { ram[a & 0x7FF] = v; return; }
    if (a < 0x4000) {
        int r = a & 7;
        ppu_openbus = v;
        if (r == 0) {
            w2000_old = reg2000; w2000_cyc = cycles; w2000_has = 1; w2000_done = 0;
            reg2000 = v; ppu_ev_push(0, v, 0); dbg_ppu_w2000++;
            if (!(v & 0x80)) { cpu_nmi = 0; }
            else if (vblank_on && GAME_2000_REENABLE) { cpu_nmi = 1; }
        }
        else if (r == 1) { reg2001 = v; ppu_ev_push(1, v, 0); dbg_ppu_w2001++; }
        else if (r == 3) oam_addr = v;
        else if (r == 4) oam[oam_addr++] = v;
        else if (r == 5) { if (!sc_latch) scx = v; else scy = v; sc_latch ^= 1; ppu_ev_push(2, scx, scy); dbg_ppu_w2005++; }
        else if (r == 6) { if (!ppu_latch) ppu_addr = (uint16_t)((uint16_t)v << 8) | (ppu_addr & 0xFF); else ppu_addr = (uint16_t)(ppu_addr & 0xFF00) | v; ppu_latch ^= 1; }
        else if (r == 7) { ppu_memwrite(ppu_addr, v); ppu_addr += (reg2000 & 4) ? 32 : 1; }
        return;
    }
    if (a == 0x4014) {
        uint16_t base = (uint16_t)v << 8;
        int i;
        int _par = cycles & 1;
        if (_par) { cycles += 1; sync_dots(); dmc_service(0xFFFF); } in_oam_dma = 1; for (i = 0; i < 256; i++) { oam[i] = RD(base + i); dmc_span(2); cycles += 2; sync_dots(); dmc_service(0xFFFF); } in_oam_dma = 0;
        cycles += _par ? 0 : 2; sync_dots(); dmc_service(0xFFFF);
        return;
    }
    if (a == 0x4016) {
        if (v & 1) {
            pad_pos1 = 0; pad_pos2 = 0;
            if (pad_sample_fn) { uint8_t live = in_nmi ? nmi_pad_frozen : polled_pad; pad_latch1 = live; pad_latch2 = GAME_STROBE_LATCH2 ? live : 0; pad_bits = live; }
            else { pad_latch1 = 0; pad_latch2 = 0; }
            GAME_ON_STROBE(v);
        }
        strobe = v & 1;
        return;
    }
    if (a == 0x4017) return;
    if (a >= 0x4000 && a < 0x4018) {
        if (a == 0x4010) { dmc_reg4010 = v; dmc_period = (uint16_t)(DMC_RATE_CYC[v & 0x0F] - 1); }
        else if (a == 0x4012) dmc_reg4012 = v;
        else if (a == 0x4013) dmc_reg4013 = v;
        else if (a == 0x4015) { if (GAME_4015_WR_APPLY) dmc_apply_4015(v); }
        { int _ah = apu_head & 255;
        apu_ring[_ah].a = a; apu_ring[_ah].v = v;
        apu_ring[_ah].c = (uint32_t)(cycles & 0xFFFFFFFFu);
        apu_head++; }
    }
    if (a < 0x4020) return;
    if (a < 0x6000) return;
    if (a < 0x8000) { if (!(GAME_SRAM_GATE && (chr0 & 0x10))) wram[a - 0x6000] = v; return; }
    if (v & 0x80) { mmc_count = 0; mmc_ctrl |= 0x0C; swbank = prg[0]; return; }
    mmc_shift = ((v & 1) << 4) | (mmc_shift >> 1);
    if (++mmc_count == 5) {
        int reg = (a >> 13) & 3;
        if (reg == 0) { mmc_ctrl = (uint8_t)(mmc_shift & 0x1F); ppu_ev_push(5, mmc_ctrl, 0); }
        else if (reg == 1) { chr0 = (uint8_t)(mmc_shift & 0x1F); ppu_ev_push(3, chr0, 0); }
        else if (reg == 2) { chr1 = (uint8_t)(mmc_shift & 0x1F); ppu_ev_push(4, chr1, 0); }
        else if (reg == 3) swbank = prg[mmc_shift & 7];
        mmc_count = 0;
        mmc_shift = 0;
        dbg_mmc_commit++;
    }
    return;
}

#endif /* NES_CORE_RUNTIME_H */
