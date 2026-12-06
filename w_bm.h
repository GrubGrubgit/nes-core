#ifndef LIFT_RUNTIME_H
#define LIFT_RUNTIME_H
// Blaster Master: thin wrapper over the shared nes-core hardware model.
// trim_L6CD / trim_8C00: lift accommodations (one-shot skips at two
// sites); referenced by lifted code, owned here.
#define GAME_ID "bm"
#define GAME_TIMEBASE 0
#define GAME_2002_CLEAR 1
static int trim_L6CD = 0;
static int trim_8C00 = 0;
/* unwind globals referenced by lifted body code (one-shot sites). */
int uw_LA100;
int uw_seq = 0; int uw_sid[4]; int uw_sidd = 0;
#include "../../../nes-core/nes_runtime.h"
#endif
