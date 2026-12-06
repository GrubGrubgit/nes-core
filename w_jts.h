#ifndef LIFT_RUNTIME_H
#define LIFT_RUNTIME_H
// Journey to Silius: thin wrapper over the shared nes-core hardware model.
// jts_unwind + b4_rewind_*: lift accommodations for JTS bank-4 TXS
// stack-discard idiom (title sweep-final RTS-to-C09A); referenced by
// lifted code, owned here.
#define GAME_ID "jts"
#define GAME_TIMEBASE 1
#define GAME_2002_CLEAR 1
#include <setjmp.h>
#include <stdint.h>
int jts_unwind = 0; /* TXS-UNWIND: 6502 txs-stack-discard pending */
static jmp_buf b4_rewind_jb[4];
static int b4_rewind_depth = 0;
static int b4_rewind_armed = 0;
static unsigned b4_rewind_ret[4];
static uint8_t b4_rewind_saved_S[8];
static int b4_rewind_enter(unsigned hi, unsigned lo) {
    if (b4_rewind_depth >= 4) return 0;
    if (setjmp(b4_rewind_jb[b4_rewind_depth]) == 0) {
        b4_rewind_ret[b4_rewind_depth] = ((hi << 8) | lo) & 0xFFFF;
        b4_rewind_depth++;
        return 0;
    }
    return 1;
}
static void b4_rewind_leave(void) {
    if (b4_rewind_depth > 0) b4_rewind_depth--;
}
#include "../../../nes-core/nes_runtime.h"
#endif
