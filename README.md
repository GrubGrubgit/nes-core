# nes-core - shared NES hardware model for lifted MMC1 ports
One core, four games (recomp=BM, fq-recomp, jts-recomp, ng-recomp).
nes_runtime.h is the single hardware model: CPU state, NTSC odd/even
frame walls, PPU/NMI, pads, MMC1, OAM DMA, DMC service, sprite0, PPU/APU
event rings. Per-game tools/lift/runtime.h files are thin wrappers and live in the game repos (recomp, fq-recomp, jts-recomp, ng-recomp) — not here.
Rules: nothing tape-specific in core; shared HW behavior resolved once
against Mesen/HW truth, never tuned per game.
Game-hook contract (GAME_* macros) is documented at the top of nes_runtime.h. Wrappers may carry explicitly-marked LEGACY items (tape-fitted calibration, tracer quirks) only until a principled core behavior verifies green on that game; kill-tasks: principled DMC, TIMEBASE=2 for all, HW 002-clear.
