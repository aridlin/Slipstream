# Slipstream development log

## 0.6.2 · Portrait recording

Based on 0.6.1 (c15b390). The recording window uses F9 or the 9:16 title control and restores its previous dimensions. Web accepts ?portrait=1 and follows the browser viewport on rotation. Android accepts both orientations. Portrait uses a new projection, a stacked title screen, and a shared UI coordinate transform for visuals and input. Reuse Peaceful, Endless and the pause HUD switch for clean footage.

Validation on Linux included make test, three campaign route lengths, both 30-flight SDL runs (84,053 inputs each), saves, rollback, controls, supplies, room handoff, hidden HUD, 12 Peaceful rewinds and the new --verify portrait exercise. Examined first-person and chase frames at 720×1280 and after rotating to 390×844 and back to 1440×810. The WebGL build passed check.cjs --portrait and --peaceful with mouse and emulated mobile touch in headless Chrome. Confirmed the real canvas and CSS aspect and inspected the resulting screenshots. Windows and Android have build and package checks only. Android build 14 retains the previous signer. No physical Windows, phone or capture-card checks.

Reproduce with SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SLIPSTREAM_DISABLE_UPDATES=1 make test. For each of --portrait and --peaceful, use node tooling/web/check.cjs DIST PLAYWRIGHT_PATH FLAG and repeat with --touch. Save formats unchanged. Local rollback uses the previous tagged build and a backup of the existing profile. Retain the rollover settings, Rookfall window ownership and update manifest checks when merging the audio branch.

## Active goal

Sound design first in 0.7, including matched gameplay captures. Carry portrait support and its tests into each later milestone. See the project brief Slipstream-1.0-goal.md in the originating workspace. Keep Steam publication, store identity and outreach pending explicit decisions.
