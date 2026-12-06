#ifndef LIFT_RUNTIME_H
#define LIFT_RUNTIME_H
// Fester's Quest: thin wrapper over the shared nes-core hardware model.
// b5_unwind / b6_tailchain: lift accommodations for FQ bank-5/bank-6 code
// idioms (single TU each); referenced by lifted code, owned here.
#define GAME_ID "fq"
#define GAME_TIMEBASE 1
#define GAME_2002_CLEAR 1
static int b5_unwind = 0;
static int b6_tailchain = 0;
#include "../../../nes-core/nes_runtime.h"
#endif
