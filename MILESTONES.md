# Slipstream development log

## 0.6.2 · Portrait recording

Based on 0.6.1 (c15b390). The recording window uses F9 or the 9:16 title control and restores its previous dimensions. Web accepts ?portrait=1 and follows the browser viewport on rotation. Android accepts both orientations. Portrait uses a new projection, a stacked title screen, and a shared UI coordinate transform for visuals and input. Reuse Peaceful, Endless and the pause HUD switch for clean footage.

Validation on Linux included make test, three campaign route lengths, both 30-flight SDL runs (84,053 inputs each), saves, rollback, controls, supplies, room handoff, hidden HUD, 12 Peaceful rewinds and the new --verify portrait exercise. Examined first-person and chase frames at 720×1280 and after rotating to 390×844 and back to 1440×810. The WebGL build passed check.cjs --portrait and --peaceful with mouse and emulated mobile touch in headless Chrome. Confirmed the real canvas and CSS aspect and inspected the resulting screenshots. Windows and Android have build and package checks only. Android build 14 retains the previous signer. No physical Windows, phone or capture-card checks.

Reproduce with SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SLIPSTREAM_DISABLE_UPDATES=1 make test. For each of --portrait and --peaceful, use node tooling/web/check.cjs DIST PLAYWRIGHT_PATH FLAG and repeat with --touch. Save formats unchanged. Local rollback uses the previous tagged build and a backup of the existing profile. Retain the rollover settings, Rookfall window ownership and update manifest checks when merging the audio branch.

## Active goal

Sound design first in 0.7, including matched gameplay captures. Carry portrait support and its tests into each later milestone. See the project brief Slipstream-1.0-goal.md in the originating workspace. Keep Steam publication, store identity and outreach pending explicit decisions.

## 0.7 · In development, local checkpoints

- e9d9612 added 54 documented CC0 extracts and four groups of mixer changes. Sources and edit notes are in assets/audio. Reproduce the baseline by using tests/audition.cpp with the simulation and mixer of c15b390. Generate the seed 1 short pilot with work/campaign 1 0 work/stage. For both builds use work/audition work/stage-1.txt DESTINATION and run tooling/listen.py on the two directories. Capture at 48 kHz. The same 2,417 inputs produced 46 steps and four catches in both builds. A/B puts the old mix first, then the new one. The range drills switch at 5 s, the route at 16.785 s. Across 12 pairs the initial loudness differences were within 0.01 LU and the later airframe pass within 0.02 LU. The true peak target is −2 dBTP. Recheck under actual gameplay load and on speakers and headphones. The comparison is an offline game mixer render.
- 3c1de6f brought forward the portrait window and the medium-route cargo shortcut replay. Use make test-cargo in an isolated profile, separate from make test. The pilot takes the detaching upper pallet on 10 at 7.736 s and reaches the merge at 8.375 s. SDL replay finished all 30 flights in 119,382 inputs. Collision tests cover approaches, moving sections, stall launches, rewinds and protection for the low lane.
- G at the standalone menu starts a skippable missile lesson. Jump, board, jump off. The simulator holds the action for a late input. Verify with work/stunt and --verify intro. Eight landings plus simulated touch, skip, retry, pause and untouched checkpoint tests passed. It is not a new-player playtest.
- Flight 15 has a refuelling tanker. From the first wide wing after the raised cargo, jump toward the striped basket on the taxi side. Burst through it. Jump or dive to drop early, or let the clutch sling you onto the far deck. A first pass landed 141 of 180 simulated approaches. Corrected wing trim and wind drift, then verified all 180 with a search over burst timings. Check with work/refuel and --verify tanker. The test starts on the launch wing.
- These are local development checkpoints. Retain the tested 0.6.2 build while the six encounters are integrated. No save format change. Outstanding verification includes network convergence, controls on real phones, slower hardware, listening at low volume and longer sessions. Revisit threat warnings, presentation and recovery after integration.

### 0.7 · Offline playtest 1e2de16

Build with `make outputs/Slipstream-playtest`. The desktop playtest uses a separate Slipstream-07-test profile, keeps rooms and automatic updates off, and makes no submissions. Close it and run 0.6.2 (34a6e87) to return to the regular profile. No migration. Keep distribution local pending an explicit publishing decision.

At the title, use G for the missile ride or P and a flight number for practice. Use Standard for combat. F9 toggles portrait, Esc then H toggles the solo HUD, and V changes the camera. The two 36-second Peaceful samples use the same uninterrupted automated run at b85d61b, before final mastering. At full speed, 144 simulation ticks per second feed 60 frames per second at 1080×1920. Chase covers 0–546 m and first person covers 546–1,094 m. Both have in-game effects without music. A full decode checked both 2,160-frame files. These were made with an offline test driver. The in-game rolling clip exporter is scheduled for 0.9.

| Flight | Route to try | Automated checks |
| --- | --- | --- |
| 5 | Ride the crossing flight of couriers and transfer back to the convoy. | 240 approaches and 720 moving landings. |
| 10 | Take the detaching upper cargo or the safer lower lane. | 720 landings, including 45 reroutes. The medium SDL run used the shortcut at 7.736 s and reached the end of the campaign. |
| 15 | Burst into the marked drogue and release early or let it sling you across. | 360 catches and landings with tapped or held inputs. |
| 20 | Follow the steady markers through the blackout or burst from a lit rail. | 1,440 transfers plus missed timings, rewind and smooth sky checks. |
| 25 | Intercept the falling wing during the fighter passes. | 96 route checks, 3 spring-wing transfers, retry and off-screen direction indicators. |
| 30 | Break both shields, board Cathedral, hold E at the breaker and jump to safety. Fighting at range still works. | 72 sabotage and escape trials plus SDL boarding and escape. |

**Verification.** On Linux, offscreen SDL with an RTX 4060 Ti, make test passed at be069e7 with three campaign distances and two 84,166-input runs. The medium shortcut run passed 119,550 inputs. Timings are accelerated test runs, not gameplay frame rates. Run make test-cargo in a separate disposable profile. Standard and Peaceful Endless tests covered all three route lengths, both day seeds and over 3 km per run. Loopback rooms covered racing, five-scrap revives, Floormart and supplies. Two local clients on 5, 10 and 25 exercised late arrivals, moving decks and revive, alongside 45 delayed/repeated state trials. The offline preview excludes online features. After mastering, all six audio test programs passed. The extracted Linux binary passed portrait, intro, embedded credits and a 5,079-input flight. Windows was cross-built and inspected for format, archive integrity, profile separation and embedded credits. No Windows gameplay test.

**Listening.** At full music and effects volume, the seed 1 short replay originally reached full scale once on 30. A stereo-linked soft knee after dialogue now leaves quiet passages unchanged, catches transients immediately and releases over a 40 ms time constant. Use `make work/campaign work/audition`, `mkdir -p work/listen`, `work/campaign 1 0 work/listen/short` and `work/audition --campaign work/listen/short work/listen`. Inspect the stereo float files at 48 kHz with FFmpeg ebur128 and true peak enabled. Replay covered 84,166 inputs, all shops and 30 finishes. No clipped samples. The largest sample was 0.78467. Highest measured true peak was −2.0 dBTP. Flight loudness ranged from −15.6 to −13.8 LUFS. The mono fold-down retained at least 98.5% of stereo RMS. The 12 level-matched pairs compared with c15b390 are within 0.01 LU and no louder than −2.0 dBTP. The new shotgun cycle separates the short report, action and delayed latch. During the boss, sustained automatic fire still dominates the wind and can obscure smaller cues.

**Next checks.** Prioritize imminent threat timing and separation during automatic fire, missed attacks, cabin occlusion and long-session comfort. Check on headphones and speakers, profile slower hardware, test across real network links and validate touch on a physical phone. Revisit the first flight with uncoached players. Repeat the matched captures after the next audio change. Steam, rights and hidden-avatar checks remain open. No campaign save reset, public update or Steam submission.

## 0.7.0 · Local playable milestone, 1 January 2027

Game revision f12df5b. Documentation correction 712c334. Web was built from f12df5b and the other three targets from the same game sources with the revised guide. The local package, listening pairs, 60 fps captures, checks and hashes live together under wing07/release070.

The final pass added servo and sight movements for enemy locks, audible passing rounds, a damped cockpit perspective, progressive first-flight controls and a player-triggered engine break. Tests reproduced the port and starboard wing transfers on all three course lengths, including rewind and late release. This shortcut is optional, solo, and restricted to marked transports between set pieces. The recording follows the route on Flight 3, seed 1, medium length.

The Linux build passed make test, test-cargo, test-endless and test-rooms under isolated profiles. The campaign cleared on all three lengths. Two short SDL runs replayed 84,166 inputs each. The 119,550-input medium portrait replay took the cargo branch at 7.736 s. Endless and Daily passed 12 Standard and Peaceful cases beyond 3.2 km. Local room checks included rematches, five-scrap revives, Floormart, delayed snapshots, and carrying the second runner on flights 5, 10 and 25. The extracted archive passed firstread, portrait, intro and the 5,079-input long opening flight. Headless Chrome passed eight web cases including rotation, local updates, save continuity, simulated touch and audio at 44.1/48 kHz. Android build 15 passed signing continuity, ABI and packaging checks. The Windows executable and archive passed PE, dependency and content checks.

Thirty stereo campaign mixes at 48 kHz measured −15.6 to −14.0 LUFS, with a highest true peak of −2.0 dBTP, a maximum sample of 0.78378 and no clipped samples. Minimum mono/stereo RMS ratio was 0.9857. The game announced 126 locks and sounded 45 of 142 close passes. Eighteen 0.6.1/0.7 listening pairs are within 0.01 LU at the reported precision. The hijack clearly separates rotor, contact, cockpit, trigger and bailout. Sustained rotary fire still masks small details. Check long-session fatigue on headphones and speakers.

No save reset or public deployment. Physical phones, Windows runtime, weak devices, internet play, human onboarding, rights and Steam access remain open. Chrome reports SDL's deprecated ScriptProcessorNode. Next work is 0.8, starting with Sova's second radio voice and a replay of the discarded runner after a rewind.

## 0.7.1 · Flight depth

0.7.0 shipped as c5baef7. Keep this patch independent of the 0.8 branch. The lens operates on camera-relative coordinates. The city, character and aircraft passes write the same depth from interpolated reciprocal W. Shop icons retain orthographic depth. Airframe stencils share the skin, and intersecting counter, weapon and muzzle parts have separate geometry.

Reproduce with SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SLIPSTREAM_DISABLE_UPDATES=1 outputs/Slipstream --verify depth in a build tree with a work directory. On Linux and an RTX 4060 Ti, the original 24-bit projection let a backing 2 mm behind a tilted plate show through on 488,016 of 746,496 samples at 120 m. The revised renderer had zero failures at 4, 30, 120 and 240 m. Translating an identical jet and camera by more than four kilometres changed 22,834 red-channel samples across 15 comparisons in the original build and zero with camera-relative projection.

Two alternating runs of 240 offscreen frames per view at 1440 × 810 took 1.40–2.04 ms per frame on the original renderer and 1.43–2.09 ms with the revised projection, before the mesh edits. This is a desktop renderer comparison. It cannot predict phone performance or rule out all subpixel shimmer in the ink patterns. Keep the 0.7.0 release available for rollback.

## 0.8 · Echo line and rig counter

Starting at 6545556 the previous attempt can draw fire, replay shots and act as one springboard. On Flight 6 use C and Tab (YB and JOBS on touch). The two compared pilots in tests/echo.cpp use the same second take. Only the one that steps off its own echo at tick 213 lands beyond the first jet at tick 492. Six wrap cases, nonlethal hits, score, ammo, scrap, meter, finite copies and the no-echo modes are covered. The new sound signature uses the existing credited recordings. Stereo cues tested on their own and against a lock and radio in tests/echo_audio.cpp. Offline playback and listening are separate from physical speaker validation.

Lev offers one of three replaceable run rigs at six stops. All three are usable with a one-flight supply. The new shop places a full-width till below the attendant on narrow displays. Local Linux offscreen SDL checks covered a touch purchase and sale, supply selection, departure and the two-finger route split in portrait. Inspected Lev, Pat, the hold and three equipment offers. The automated test drives actual SDL handlers. Handheld hardware still needs a pass.

The launch and beacon now each store their own rig in save format 9. The old 8 format loads with no rig. Keep a copy of the pre-upgrade profile before opening a run in the full 0.8 build. Older versions require the original backup. The offline playtest executable uses separate files. The loadout, checkpoint and ATM tests check migration, invalid rig IDs, independent inventories, rollback and old balances.

### 0.7.0 deployment and 0.8 high route checks

The published 0.7.0 commit is c5baef7. Both aridlin.pl web entry points are serving web-6b55f6055a6e3688. Compared the bytes in headless Chrome and reached a live flight and leaderboard read from both. The mobile browser fixture checked rotation and the Peaceful recording controls. All eight GitHub assets matched the expected SHA-256 digests before and after the signed update went live. The 0.6.1 Linux updater installed the exact release and stayed current on a second check. Matched Windows and Android payloads from live GitHub without running them. The 0.8 work stays local and the playtest has a separate Slipstream-08-test profile.

On 0.8 a fixed-input pilot crossed 479 of 540 high paths. Early release returned to the lower fork in 494 of 540 attempts. No automatic boosts on the direct taxi lane. These are isolated movement fixtures starting from deck 4 with combat knockback suppressed, not campaign success rates. Checked Standard, Assist, Expert, flight seeds, rewind and saved rewards. Examined portrait and landscape captures from --verify thermal. The marker names the high route when aiming at it and switches to the landing target after cresting.

On Flight 12 Expert the same 40-tick strafe avoided a second Harrier shot on one side and crossed the marked lane on the other. The mortar pressure ring hit a grounded test pilot after the initial blast and cleared the one jumping over it. EMP cancelled the front. Verified GL captures on both aspect ratios and inspected the landing area and in-view warnings. These attacks require at least 150% spawn density and attack interval no higher than 80% in solo campaign combat. Standard, Assist, ranked and network games retain the original attacks.

### 0.8 · Borrowed pulse and breaking weather

From Flight 6, press C and Q (YB and EMP on touch) with a fresh echo between 6 and 42 metres away. Spend the echo as an extra EMP origin or keep it for a midair step. Both fields share a hit list. Checked overlapping enemies, ammunition, rewards, the position of the sound and the time limit. The released renderer changes from 0.7.1 are also in this playtest.

In a regular solo campaign, Flight 27 opens onto daylight between 42 and 80 percent of the route. Wind, lightning, rain and light across the deck follow your position, including on rewind. The delayed thunder roll uses the credited recording from the relay encounter. Checked nine formations with work/tempest. The stereo test in work/air_audio measured a delay of 0.862 seconds. Listened to the offline mix and verified that turning changed the cue's direction. Inspected landscape and portrait views from --verify tempest. Repeated the depth, echo, thermal, rigs and ace checks. Real speaker, headphone and handheld testing remain open.

Keep using the isolated outputs/Slipstream-playtest profile. Next compare a complete run with each rig and listen to matched gameplay through a crowded approach, a rewind and the storm exit before packaging 0.8.

### 0.8 · Custom Endless and the echo mix

The sliders beside Endless, or U on the title screen, open Course and Pilot. The menu and keypad work in portrait and landscape. Use seed 0888 with the Warzone sky and waves off to fly over the city without ground fire. A different recording setup uses Sunrise, Sweeping, Steady, Peaceful and Clean / First. F9 toggles portrait. Custom runs stay local. Quick E and Daily D retain stock launches. The selected setup is saved on flight start. The campaign, beacon, ranked boards, global difficulty and normal camera stay separate.

The flight pilot completed seven custom 180-deck replays. With waves off, the Warzone comparison fell from 53 AA shells to zero across the same first 174 decks. Both short and long slalom can be flown without supplies on 9999 in Peaceful. Expert with late waves and no supplies is punishing. The automated pilot stopped at deck 49 with one heart. With light waves the same pilot completed 180. This tests the route and one control strategy. It cannot certify balance for people.

After fixes to rewind limits, final-timeline ghosts, purchases at Peaceful support stops and mid-replay setting changes, four campaigns with seed 1 on Sport and Standard finished all 30 flights using Slip Coil, Deadeye, Flywheel or a rotating rig. The wider rig comparison included 14 campaigns across three routes, seeds 1, 17 and 57, with Assist, Standard and Expert represented. Human play and low-end device checks remain open.

Listened to matched effects-only and scored gameplay. Spaced echo shots and entry briefly lower the score, with priority for radio, damage and attack warnings. The first repeats are easier to distinguish. The final one remains recessed under a warning. A separate controller test found no repeated dip under automatic fire. The listening fixture in tests/weather_listen.sh reproduces the 0.7.1 and first 0.8 comparison. A second matched pair isolates the mix adjustment against 8386ab9.

Reproduce with make test, make test-endless, work/campaign --rig rotate 1 0 standard and outputs/Slipstream-playtest --verify planner in a build tree with a work directory. In the browser, checking for updates waits until the custom setup closes. The private Linux build uses Slipstream-08-test and no auto-update. Continue with 30 seconds of rolling flight replay on the next branch.
