# nes-core - shared NES hardware model for lifted MMC1 ports
One core, four games (recomp=BM, fq-recomp, jts-recomp, ng-recomp).
nes_runtime.h is the single hardware model: CPU state, NTSC odd/even
frame walls, PPU/NMI, pads, MMC1, OAM DMA, DMC service, sprite0, PPU/APU
event rings. Per-game tools/lift/runtime.h files are thin wrappers.
Rules: nothing tape-specific in core; shared HW behavior resolved once
against Mesen/HW truth, never tuned per game.
