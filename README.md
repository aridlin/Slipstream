# Slipstream

**Linux and Windows x86-64, Android and WebGL 2 • 0.95.5**

You’re Sova. You swore an oath to Ukraine. Then Aurelia spoke four words that woke up a much older allegiance to DESTINY. You’ve taken your unit’s last supply of Ytterbium. Thirty flights stand between you and the border. Your orders come over the radio twice. The second voice is yours.

![A jump between a running jet and a flying wing](docs/flight.png)

## Flight School and campaign saves

Aurelia offers Sova a warm-up immediately after the Black Sun conversation, even with an existing save or Flight School medals. Skipping the conversation takes you to the offer. A normal Continue resumes your save directly. **Tutorial, part 1** is based on the concept and dialogue by **ErRAR_2008**. Press Enter or tap to reveal a line, then advance. Escape skips to the choice. **Yes** takes you into the simulator. **No** continues to the theft. Pause a drill and choose **Mission** to leave training early. Replay the scene from **Flight School → Briefing** with **T** or the controller's **X** button.

Press **L** at the title to switch between three campaigns. An existing save in this profile stays in Slot 1. Each campaign keeps its own bank, upgrades, suits, times and beacon. Starting over in an occupied slot needs a separate confirmation. Press **Enter** to cancel a replacement or **Y** to confirm. Back up the profile before downgrading. Older builds see only Slot 1. In a browser, use one tab per campaign.

Choose **Flight School** at the title or press **K**. All seven lessons are open, from the first deck jump through the missile ride. Retry instantly with **R**. Each result shows what earned the medal or why a move failed. Personal bests and optional hints stay separate from the campaign.

Press **I** on the title screen to inspect your flight suit. Clear flights 5, 15 and 30 to earn Courier, Static and Afterimage. Up and down turn the pilot. Tab spreads the wings. Press Enter to equip the design. Both pilots see each other's choices when playing together on matching builds.

An SDL game controller can navigate the title, fly, board, rescue a partner and operate the replay camera. Open **View** at the title or in solo pause for remapping and stick options. The preview guide includes [the controller layout and flight drills](tooling/preview.md).

The occasional radio exchange follows your actions. Jump off the previous flight or pulse it to change Sova's response. Each line appears in full while the character sounds play. An imminent warning cuts the voice. Peaceful, clean recording and replay playback omit these exchanges.

## Multiplayer

Choose **Multiplayer** on the title screen or press **P**. Host a Race or Co-op room and give the other pilot the six-digit code. They choose **Join with code**. Both players get the same Rush course and standard handling. Multiplayer starts with fresh gear and leaves solo saves and bank balances alone. Linux needs libcurl.so.4 to play online.

**Sprint** is a three-heat race over flights 1, 3 and 5. Press **S** in the lobby to host. Fresh kits and a short countdown replace the shop. The first finish received by the room wins each point. Both players choose Next Heat to continue or Rematch at the end. A rematch repeats the seed with scores reset. This requires the updated room service.

**Race** awards one point per stage to the first pilot across the finish. The most points after 30 stages wins. Both pilots get their own shop choices. If both go down, replay the stage with the original gear and score.

**Co-op** advances both pilots when either finishes. You each start with 5 scrap and share damage against the main enemy waves. While your ally is down, press **V** or tap **Revive** to spend 5 of your scrap and bring them back to a safe deck. If you finish while they are still down, both pilots skip that shop or supply stop. Floormart still delivers any gun due for collection. Revive before crossing to keep the full stop.

Choose **Ready** after shopping or select a supply to ready up. The next countdown starts when both pilots are ready. Pausing only stops your own flight. Leaving ends the room for both pilots.

In Race, line up directly behind a moving rival within 22 m. Drafting builds speed while airborne.

In Co-op, both pilots need version 0.6.0 or later for these moves.

- Hold a free hand’s grip within 4.8 m of a falling ally to pull them onto your wing. For a longer rescue, aim a harpoon at them within 46 m. Jump or dash to break away from a pull.
- Aim at your ally within 24 m. Press **B** to toss one scrap or **G** to throw a special gun. The receiver needs a free slot for a gun they don’t already own. The Riveter stays with its pilot.
- Stand on the forward fuselage of a full-size finned jet and hold **E** (Use). Steer with WASD and look up or down for altitude. The other pilot can keep moving and firing from the wing. Release Use to let the jet settle back into formation.

### Gunship crew

For an offline lesson, use the console commands `pilot` or `gunner`. On desktop you can also start with `--drill pilot` or `--drill gunner`. Hold **R** to retry. The other seat is scripted for practice.

With two updated clients in co-op, grab a gunship door with a free hand. Shoot the pilot first. Leave the minigun on its mount and hold **E** as the ship falls. You have eight seconds of fuel. **W** pushes ahead, **S** brakes, and **A/D** bank. Look up to climb. Jump or dash to bail out.

The second pilot can use **E** to catch the cable from up to 21 m away with a clear path. Track incoming drones and fire the mounted minigun. Your own weapons and scrap stay with you. If a drone locks on, the pilot can break its predicted path with a hard turn. Each hit costs 0.9 seconds of fuel. If the pilot leaves, the gunner gets a launch away from the hull.

For a rescue without the ship, the falling pilot can reach up with a free hand. Have the other pilot hold grip from the deck. Reaching together extends the catch to 7.6 m. A longer rescue still needs a harpoon.

For co-op and Sprint, update both clients to the same version before opening a room.

## Endless and Daily

Press **E** in the menu for Endless or **D** for the daily course. The daily seed changes at midnight UTC. Each is one continuous convoy. Ranked flights have no shops or rewinds. Land on the marked supply jet every seventh transfer for a repair, a refreshed burst, three scrap and a weapon or armour. Expect tighter banks and overlapping enemy waves farther in.

The distance counter tracks your best progress through the formation. A parked runner earns no metres from the aircraft’s cruising speed. Your best run becomes a local ghost. Both modes leave your campaign beacon and bank alone.

The game checks the world record at launch and submits your distance and elapsed time when the run ends. Only the highest distance is stored for each course, route and preset. Assist, Standard and Expert each have their own records. Custom runs are local. Settings changes apply on the next attempt.

### Custom Endless

Click the sliders beside **Endless** or press **U** on the title screen. Press **Tab** to switch between Course and Pilot. Use up and down to select a row. Use left and right or tap a value to change it. Type a four-digit seed, tap the seed to open the keypad or press **N** to roll another one. **R** resets the draft. **Esc** cancels. **Enter** or **Fly Endless** saves your choices and launches the flight.

- **Course** sets the seed, sky, turns, gaps, aircraft motion and supply interval. Choose a fixed sky for consistent light or Fast Cycle to change the weather every seven decks.
- **Pilot** sets the difficulty, starting gun, rig, enemy waves, rewinds and camera. Peaceful always starts with the RPG, no rig, no enemies and infinite rewinds.
- **For recording**, try **F9** on the title screen, then **U**. Choose Sunrise, Sweeping, Short and Steady on Course. Choose Peaceful and Clean / First on Pilot. The hidden HUD and camera apply only to this flight.
- **For landing practice**, try seed **0888**, Warzone, Gentle, Short, Steady, Standard, Harpoon, Deadeye, waves off and three rewinds. Leave supplies at every seven decks. The burning city stays in view with no ground fire.

Custom flights stay off the global boards. A completed combat run can leave a local best ghost for the same course and rules. Changing the camera keeps that ghost. There is one custom ghost slot, separate from regular Endless and Daily. Retry keeps the same course. Quick launch with **E** or **D** still uses your usual settings.

### Ghost Race

Press **V** at the title screen. Pick a flight, a four-digit seed, a route, a difficulty, a weapon and a rig. Type the seed, tap the number for a keypad, or press **N** for a new one. Press **Enter** to fly. You can aim before moving. Each attempt lasts up to three minutes of flight time, with no rewinds. The clock measures simulation time, so Time Slip slows both pilots and the clock. These runs are unranked and leave your campaign alone.

- **C** copies a challenge before takeoff or your run after a finish. Inside setup, **V** imports a friend's code. On the web, copy the selected text or paste into the flight code field and choose Import. Check the course, time and peak style, then race their ghost or press **W** to watch the full run.
- Press **R** to retry, **G** to race your own finish or **B** to return to setup. **L** in setup loads your last local finish.
- On Linux **S** writes a file to the configured Clips folder. Drop a `.slip` file on the title screen or launch with `--ghost path/to/flight.slip`. Use matching builds. The game checks the inputs by flying the course again. No account or leaderboard is involved.

### Flight replay

Pause a solo flight and press **F8** or choose **Replay**. You can also review a missed landing from the loss screen. The viewer keeps up to 30 seconds of flight simulation in memory, including abandoned paths across rewinds. Events that replace the world can shorten the history. **Esc** returns to the paused game. A new flight clears the recording.

- **Space** plays or pauses. Drag the timeline to scrub. The left and right arrows skip a second. Comma and period step by a single physics tick. Square brackets move between highlights. **Home** and **End** jump to the ends.
- **Tab** cycles normal, half, quarter and eighth speed. **H** hides the controls. Click or tap to show them.
- **1** selects first person, **2** chase, **3** orbit and **4** free camera. Drag to turn, scroll to zoom, use WASD and Q/E to move and hold Shift for faster travel.
- For a moving camera, pause near the start, choose orbit, frame the pilot and press **K**. Move along the timeline, reframe and press **K** again. Play from the start to see the move. Press **K** on an existing key to remove it. A rewind cuts between views.
- On Linux, press **X** or **Save MP4** to render the full buffer from the selected camera at the chosen speed. Set your window size first. **F9** on the title screen gives you a vertical frame. The export excludes the interface. Playback and MP4 export use the game's effects mix, including the master level and mute switch, with music and dialogue omitted.
- The Linux exporter requires FFmpeg with libx264 and AAC on PATH. Set `SLIPSTREAM_CLIP_DIR` to an existing absolute folder on a secondary drive before launching. Allow 1 GiB for a normal clip and 6 GiB for a full eighth-speed clip. Resizing during a save cancels it. **Esc** cancels a save and keeps the viewer open.

### Vertical recording

Click **9:16** on the title screen or press **F9** to fit a portrait window on your display. Press **F9** again to restore the previous window. Desktop builds also accept `--portrait`. If you already bound F9 to a game action, use the title button. In a browser open `?portrait=1` for a fixed portrait frame or resize the tab freely. On a phone, turn the screen upright.

For clean footage, choose **Peaceful**, launch **Endless**, then pause and choose **HUD → Hide**. Resume and press **V** for a chase shot. On touchscreens the pause button still works in its usual spot even while hidden. Record the game window or canvas with your capture software.

### Recording in Peaceful

Select **Settings → Difficulty → Peaceful** before starting Endless. The convoy keeps its turns, weather, wakes and supply aircraft. You have unlimited automatic rewinds, no enemies and a loaded RPG. A Peaceful run leaves distance records and ghosts untouched. You can also use this preset in Daily or the solo campaign, including the final crossing.

Scrap regenerates every four seconds, even on the starting deck. Three scrap automatically reload an empty RPG. Pause with **Esc** to fit **Airburst** (**1**, three scrap) or **Minigun** (**2**, five scrap) once per run. Tap **F** again to detonate a rocket, or hold **E** to fire the minigun using one scrap per second. During a pause press **H** or select **HUD** to hide or restore the overlays. **V** switches between first-person and chase views.

## First crossing

Press **G** on the title screen to try the missile ride. Jump, catch the missile with **E** and jump from it onto the next aircraft. Esc skips the lesson. In a fresh campaign the first three transfers introduce the instruments gradually. Press the Contracts control to toggle the full display.

For a specific encounter, open the console with the backtick key and enter `flight 10`, replacing 10 with the flight you want. Use Standard for the full fights.

| Flight | What to watch for |
| --- | --- |
| 5 | A crossing convoy. Use a passing deck as a moving bridge. |
| 10 | When the sling tears, the upper crate glides forward. The lower lane stays intact. |
| 15 | Burst into the marked tanker basket and jump or dive to release early. |
| 20 | Follow the steady lights in the blackout. Time a burst from a lit rail to get ahead. |
| 25 | A wing breaks off during the fighter pass. Jump from it before it stalls. |
| 30 | Break both shield relays, jump and press **E** to board Cathedral. Hold **E** at the breaker and jump to safety. You can also fight at range. |


On Windows 10 or 11, extract the ZIP and open **Slipstream.exe**. The game needs a graphics driver with OpenGL 3.3 support. It includes the game data and runtime libraries. Saves live in `%APPDATA%\Aridlin\Slipstream`. Press Space, Enter or Esc to skip the opening scene.

On Linux, extract the archive and run `./Slipstream`. The native C++20 executable embeds the game data and plays offline. It needs SDL2, libepoxy, OpenGL 3.3 core, FreeType, libpng, liblzma, libopusfile and a recent GNU C++ runtime. Optional stage reporting uses libcurl.so.4. Press Space, Enter or Esc to skip the opening scene.

Pick **Sport** for 9 transfers per stage, **Rush** for 13 or **Redline** for 17. The timer starts on your first move. Aim for the double arrows on the nose and jump to one side of the next jet’s vertical fin. Hold Space as you fall to glide. Hold Ctrl at running speed to slide. Jump during the slide to carry the speed across the gap. If you hold Ctrl through a dive landing you go straight into a slide. Use Shift late in the jump to close a wide gap. Your speedometer measures speed relative to the formation.

A missed landing puts your hands in play. Aim at the glove marker and hold the mouse button for a free hand. Release to drop, use A and D to traverse, or tap Space to climb. You can reach 2.16 metres horizontally with one free hand, or 2.85 with the Grapnel. Empty hands extend either reach by 48%. Put at least one gun away to climb. The grip meter runs out after six seconds.

Orange rails mark the high sling loads. While unarmed, alternate the mouse buttons up the rungs or keep your grip and tap Space for each reach. With one gun drawn, hold the free hand’s button to hang. Click that button again or tap Space for each reach. You can fire with the other hand while hanging. The controls draw on [White Knuckle](https://www.cgmagonline.com/articles/previews/white-knuckle-hands-on/) and [grip and release techniques](https://steamcommunity.com/sharedfiles/filedetails/?id=3476924717).

Three clean fast transfers store an extra burst. Cross the middle of a flying wing at speed for another way to charge it. Jump from a tiltrotor or a six-rotor air taxi for extra height. The taxis join the formation from stage four.

## Stolen time

- **Hold C in the air** to slow the world to 35% speed while you look around and line up your next move. A full Yb bar gives you two seconds on Standard. Reaching a new deck restores a quarter of the bar. A perfect landing or a climb restores half.
- **Echo Burst** unlocks on flight 6. Once your bursts are spent, hold C and tap Shift to squeeze out another midair burst for a quarter bar. A new deck resets the ability.
- **High route** on flights 18, 22, 24, 27 and 29. At the fork, steer into the spiralling ribbons while gliding. At the top, point at the chevrons and dive to land beyond the fork for three scrap. Drop out early to return to the lower wing. This is optional in the solo campaign with enemies.
- **Expert** pilots can bait a Harrier's first shot, then dodge away from the marked follow-up lane. Clear a mortar impact, then jump or dash through the low pressure ring. EMP can cancel it. A hard route alone leaves the original attacks in place.
- **Run rigs** stay fitted until you swap them or start a new run. At Lev's stops after flights 5, 9, 13, 17, 21 and 25, look in slot 3. Reroll to see another. You can use one rig and one supply kit together. You can also select a rig at launch in Custom Endless outside Peaceful.
  - **Slip coil** stores an extra burst after 0.2 seconds in a fighter wake or jet exhaust, once per new deck. Exhaust heats you twice as fast.
  - **Deadeye** adds two damage to each primary shot in Time Slip. Each trigger spends up to an eighth of your Yb bar, even on a miss.
  - **Flywheel** refills Yb and makes your EMP ready on a perfect landing. Other landings no longer refill Yb.
- **Sova's echo** replays the path you abandoned after a rewind to a recorded foothold. Watch for a striped double with two arcs above its shoulders. Descend onto them while holding Jump to spring up and regain a dash. You can do this once per echo. Hornets and Harriers can be drawn off course, and repeated gunshots interrupt and soften targets. Only your live runner can finish a kill or pick up salvage.
- **Split your route** once per solo campaign flight from Flight 6. With a rewind available, hold **C** and tap **Tab** after at least a second of movement. On touch, hold **YB** and tap **JOBS**. This returns you to a safe point and spends half your Yb bar. Your automatic rewind count stays intact. A recent safe launch is required. Peaceful recording, ranked distance runs and multiplayer stay clear of echoes.
- **Relay an EMP** from Flight 6. Hold **C** and tap **Q** (on touch, **YB** and **EMP**) while the double is 6–42 m away. The pulse still goes off around you. Spend the echo to interrupt a second group at its position for the same cooldown. A double you already jumped from is spent.
- **Automatic rewinds** (two by default) are separate from the bar. A fatal fall or hit plays the last few seconds backward to a safe foothold. Items, threats, contracts, ammunition and the clock return to that moment. A rescue line can catch a fall before you spend a rewind.
- **Beacons at 5, 10, 15, 20 and 25** refill available rewinds and save your next departure with the gear you chose at the stop. If you die without a rewind, press Enter to return to the last beacon. Reaching a beacon flight protects its launch. If you run out of rewinds on flight 5, 10, 15, 20 or 25, retry that flight with your launch gear. The refill comes when you land. Hold R for 0.8 seconds to start over at flight 1 with a fresh seed.

![The open cargo ramp on approach](docs/approach.png)

**Enter the open cargo hold** to finish a stage. You can run, jump or dash through the opening. The roof counts as an exterior surface. Odd-numbered crossings lead to Lev’s salvage stall or Pat’s Floormart. Buy equipment, reroll the stock or save for later. The thirtieth transport is your way out.

### Floormart

Pat’s gun counter at Floormart opens after flights 3, 7, 11, 15, 19, 23 and 27. A final pickup counter opens after 29. Your first order reserves a slot and charges your wallet. Pat puts the gun in your left hand on the next visit. That leaves the other gun stowed on the right. You can sell either gun when both slots are full and order again on that same visit. You keep one gun for the next flight. Lev sells support gear and an immediate rail lance if you have a free slot. From flight 5, Lev can also offer seven levels each of EMP range, scrap reach, Time Slip duration, jump buffering and post-hit protection. Each rank lasts for the rest of the run.

- Only Floormart sells the shotgun. Order it after flight 3 for pickup after flight 7. Both barrels fire together and reload in 1.8 seconds. Aim down and behind you to carry a jump farther.
- Hold the harpoon trigger to pull an enemy toward you. Release to cut the line. A lethal hit salvages the wreck. Tap with Board in midair to catch an incoming drone or missile.
- The arc caster stuns chains of up to three enemies. Flak bursts at the depth of the target closest to your crosshair. The cloud lasts 0.35 seconds, damages and briefly staggers aircraft, and intercepts missiles. Center hits deal double splash damage.
- The rail lance deals 8 base damage on a center hit and 6 on a graze. The shot continues through targets. The stock riveter has sustained fire and light recoil.

Use **1** for your left holster and **2** for your right. Each mouse button controls the hand on that side. With only the right gun drawn, hold left-click to hang and right-click to fire. With only the left gun drawn, hold right-click to hang and left-click to fire. With both guns out, the buttons fire independently. The RPG and scavenged minigun remain separate abilities.

### Supply holds

After flights 2, 4 and every even flight through 28, three cases open. Take **one** for free by clicking its ticket or pressing **1**, **2** or **3**. **Enter** takes the highlighted recommendation and departs. The ATM stays available until you choose.

Each run deals 14 different shipments. The crew packs a recovery option based on your health, rescue line and rewinds, alongside two specialist items. The same cases wait for you after reloading. The Red smuggler costs one heart for six scrap and is never the automatic choice.

An item marked **1 FLIGHT** lasts until the next transport. A Cryostat halves the Ytterbium drain of Time Slip, a Jump coil adds 25% lift to rocket jumps and a Heart starter heals you on clean landings. Press **Tab** to see your active effect. Rewinding or continuing a saved flight keeps the kit.

![Three cargo cases open in the supply hold](docs/supplies.png)

![Lev’s airborne salvage shop](docs/shop.png)

## Contracts and banking

The three contracts stay on the HUD. Press **Tab** for payouts and details. Contracts are the only source of new shop currency. Beat the boarding deadline, complete the stage challenge or do a side job. The side jobs rotate through repairs, climbing, spring jumps, ledge grabs, bursts and reserve charges. For a repair, follow the marker to the numbered airframe, move to the panel, hold the mouse button for a free hand and press **E** while hanging. Drag each lead to its matching letter. Press Space to get back on deck.

A new run rolls a new route seed and one of 133 currencies. Continuing from a save keeps both. Prices use a fixed [Exchange API](https://github.com/fawazahmed0/exchange-api) USD snapshot from 30 December 2026. BKO settles in grosz at 4.17 zł per dollar. Exchange rates are part of the offline game.

Press **A** at a shop or supply stop to open the **BKO Bank Olski** ATM. Deposits stay in your account through defeat and new runs.

- **D** deposits any amount you can cover, down to 0.01 zł.
- **W** starts a withdrawal. Enter the amount, press **P** to raise your phone, type its six-digit PLIK code on the ATM and confirm. Each code lasts two minutes and a successful transfer consumes it. Withdrawals across all stops share a **25 zł** limit per run.
- **U** spends savings on permanent shop improvements. Extra Shipment adds another reroll, Crew Rate halves the fee, and First Pick makes the first reroll at each shop free.
- Use the page arrows to browse upgrades, or press **1–9** to review one. Scrap Stash gives you three extra scrap at launch and Hull Plating adds a shield. Magnetic Glove extends scrap reach by 25% and Pulse Relay cuts EMP cooldown by 20%. At each beacon, Beacon Medic heals one heart and Supply Depot adds three scrap. Starting gear is issued once per fresh run.

![PLIK on the phone and aircraft ATM](docs/plik.png)

## Choosing a route

The thirty flights use different turns, climbs and descents. The seed varies the aircraft and mirrors the route. At a fork, take the lower taxi or spring deck for a launch, or catch the high sling for a direct crossing. Both lead back to the convoy.

Later flights turn sharply after raised sling loads. Follow the double chevron to the next wing or look toward the edge it points to. On a wide turn, aim for the near wingtip and cut back toward the fuselage.

### Airflow and visibility

- Hold Jump to glide through the wake behind a wingtip or passing fighter. The outer edge of a rotor can launch you upwards. Dive to pass through the lift.
- Skimming a jet exhaust accelerates you. Watch the heat bar and leave the plume before it costs you armour or a heart.
- In a storm, correct for crosswinds in midair. On night crossings, follow the wing lights through the searchlights. In the valleys, the rock below you is solid.
- Watch the countdown and impact circle over active batteries. Change pace or sidestep once they fire. Flights 21 and 29 give you a clear sunrise and a landing contract.

## A moving target

On **Expert** and on **Redline** with standard enemy density and timing or harder, expect quicker missiles, gunners that lead your movement and staggered attacks. A Scythe can return low from the opposite side. Change direction after the gunner commits and jump the return sweep. Assist keeps the gentler attack patterns on every route.

The first two flights are clear. From flight 3, listen for a quadcopter climbing from the clouds, a propeller-driven Kite on the horizon, or the twin buzz of a Brood descending to release its two drones. A fighter pass signals missile separation. The direction and distance of each sound follow the aircraft.

When you take a hit, the crescent around your crosshair points towards the attacker. A broken heart shows how much health you lost. Two thumps mean two hearts. A metallic crack and a split shield mean a plate took the hit and your health is intact.

- Armoured Kites take eight rivets. Gunships take sixteen and fire repeated bursts after a short tracking period. Changing direction during a burst or sliding under the gunner’s aim helps. EMP destroys loose missiles and light drones in every direction. Heavy aircraft take 4 damage and stall for 1.5 seconds. The pulse recharges in 5 seconds.

- On regular solo campaign flights from flight 3, look for a twin-bolt cover on a transport wing or a white ring around the engine below it. Land two rivets on the same side within 2.4 seconds, or use one rail lance shot. The smoking wing breaks free after 1.24 seconds. Ride it forward and jump for a spring boost. The fuselage and opposite wing stay in formation. Special encounters, supply craft, rewire targets and Peaceful flights keep their usual routes.
- Drones can break a light frame under you. Flying wings, tiltrotors, air taxis and helicopter cargo are vulnerable.
- A missile keeps turning back after a miss. It costs two hearts and can destroy any occupied crossing platform. The extraction aircraft stays intact. If the deck breaks, there’s a short window to jump clear.
- Jump above a close-passing Kite or missile and hold **E** to ride it to the next deck. Boarding charges a spare burst. Press **Space** to launch early. Jumping off a Kite or an FPV draws your katana automatically, cuts through the drone and collects three scrap. This also works while you hang underneath. Riding a missile, letting go or reaching the destination gives no katana payout.
- **F** calls the RPG through a portal. Aim as it snaps into your left hand. For airburst, jump onto a missile and hold **E** through the latch and module extraction before it drops you. Once fitted, the RPG detonates automatically within 8.3 metres of a target. Press **F** again to trigger it yourself. A fast double tap during a fall queues a recovery blast even while the launcher is coming through the portal. A close hit destroys even a fresh gunship. For a **rocket jump**, aim at your boots, press **F**, then tap **Space** as the launcher snaps into your hand. Jumping just before the shot gives the most height. Angle the shot to push yourself the other way. You keep your running or sliding speed and can air burst at the top. The blast can destroy your aircraft. The launcher automatically consumes **three scrap** for the next round.
- Jump toward a falling part and hold a free hand’s mouse button to grab it. A small drone yields one scrap and a larger wreck yields two. Gunships yield three. Catch a live FPV and press the opposite button to tear it apart for three scrap. You can also hang beneath passing Kites and missiles. Scrap is separate from the shop wallet.
- Falling more than ten metres below the last deck gives you another 0.46 seconds to recover, with a hard cutoff at 22 metres. Use Time Slip to aim or fire the minigun down to arrest your fall.

**From flight 7**, the Scythe cuts across the deck. Slide under its striped wing or jump above it. The Harrier holds a line before its cannon fires. Cross the line after it locks. The Winch tows you sideways. Burst to break the cable or ride the pull across a gap.

Relay drones drain your Time Slip reserve. Move out of a Mortar’s projected impact ring before the shell lands. On flight 30 destroy Cathedral’s two shield relays, then hit its core. Expect reinforcements, faster salvos and a close final pass. The hold opens once Cathedral goes down.

Press backtick and enter `missile`, `boss`, `gunship` or `floormart` for practice. Use `exit` to return to the menu. Practice keeps your campaign save untouched.

### Stealing the minigun

1. Sprint towards the side door of a gunship, rocket jump and hold a free hand’s mouse button while looking at the hatch. The gunship commits to its pass when you launch.
2. Hold **E** to rip the gun free. The pilot draws a pistol. Shoot him with your gun’s mouse button and the helicopter starts falling. You can also steal the gun and leave him alive.
3. Jump or dash out. Hold **E** to fire the minigun. Each burst pushes you back. Aim down to brake a fall and nearly hover, or backwards to cross a long gap. Each scrap powers one second of fire. A partial belt survives short bursts and beacon saves. Boarding a nearby ride takes priority.
4. Type `gunship` in the console for an isolated practice pass. Use `exit` to return.

![A Brood approaching the formation](docs/pursuit.png)

## Settings and accessibility

**Settings → Difficulty** adjusts gameplay independently of route selection. Choose Assist, Standard (original balance), Expert, Custom or Peaceful. Custom lets you tune the jump window after leaving a deck (0–300 ms), reach (75–175%), enemy waves (0–200%), gun damage (50–200%) and rewinds per sector (0–5). The second page covers air control, jump buffering, enemy attack timing, invulnerability after a hit and Time Slip duration. Changes apply during a solo campaign flight. Spent rewinds stay spent until you reach a beacon or pick up a refill. Below 50% spawn density, clean landings replace drone contracts. Only Peaceful removes the final boss and its relays. **Display** sets the vertical field of view from 50° to 100°.

Open **Settings** from the main menu or pause screen, or press **F1**. The default **Horizon** sky pairs smooth clouds with a dithered sun and distant ridges. **Smooth** removes sky patterns, reduces the hit reaction and removes the rewind streaks and field-of-view effect. **Halftone** restores the printed clouds. Press **F2** to cycle through the three skies in flight. Pick a custom accent with the colour field or enter a six-digit hex value. Controls supports key or mouse remapping for 23 actions and separate look sensitivity. White keycaps in the flight HUD follow your bindings. The new defaults replace untouched legacy layouts automatically. To switch a custom layout, choose **Reset Controls** and confirm. Audio has master, effects and music levels.

**Settings → Display** follows the display refresh rate by default. You can also cap flight at 30, 60, 90, 120 or 144 FPS. Saved limits are preserved. Still menus are capped at 30. Press **F3** or use Graph in Display to see 120 frames of history. The white trace shows presentation intervals. The readout shows average FPS, mean frame time and the slowest of the last 60 frames. Desktop OpenGL also shows GPU draw time in the accent colour when timer queries are available. The horizontal guides mark 60 and 30 FPS. The simulation always steps at 144 Hz.

**Settings → Display → Style meter** ranks each chain from D through SSS to SLIPSTREAM. Mix tricks and takedowns at speed or in midair for up to **3×** points. A movement trick scores once per aircraft. The segmented bar fills toward the next rank. After 1.35 seconds without a trick, your score starts to fall. An impact or a 3.8-second gap ends the chain. Rewinding restores the earlier chain. Style has no effect on pay or damage.

In the desktop release, **Settings → Data** starts with stage summaries and cross-run linking enabled for new profiles. Each profile gets a random identifier. You can turn off linking separately or disable all sharing. Saved choices stay in effect. The collector receives gameplay counts, timing and outcome. The game sends no names or hardware identifiers. Turning sharing off clears the local queue. See the [collector guide](tooling/telemetry/README.md).

Choose **Theme** on the main menu or pause screen, or press **T** at any time to cycle through Orange, Blue, Mint, Violet and Mono. The change applies immediately to the aircraft, suit, weapons, shop and interface. The sky stays grayscale. The game remembers your choice between launches.

![Custom accent with smooth sky](docs/settings.png)

## Controls

| Input | Action |
| --- | --- |
| WASD, mouse | Run, strafe and look |
| Space | Jump, hold to glide, tap again with kick jets |
| Shift, Ctrl | Directional burst, slide on deck or dive in air |
| C in flight | Hold for Time Slip, combine with Shift for Echo Burst after beacon 5 |
| Left mouse | Left hand. Fire its gun or grip when free |
| Right mouse | Right hand. Fire its gun or grip when free |
| 1, 2 in flight | Draw or stow the left and right guns |
| V | Switch between first person and chase camera in any suit |
| Q | EMP within 22 metres |
| F | Launch RPG, press again with the airburst module |
| Tab | Expand or fold contract details |
| E | Use the repair panel, board a ride, extract the airburst module or operate the minigun |
| A at a stop | Open the BKO ATM |
| 4, 5 at Floormart | Sell the left or right gun when carrying two |
| 1–3, R, Enter in the shop | Buy an item, reroll, depart |
| 1–3, Enter at a supply stop | Pick a case or take the recommended one and depart |
| Esc | Pause, inspect equipment or resume |
| Hold R | Start over with a fresh seed and reset the current beacon |
| E, D in the menu | Fly Endless or Daily |
| B, G in Co-op | Aim at your ally and pass scrap or a gun |
| Hold E in Co-op | Pilot a finned jet from its nose |
| N in the menu | Pick a new seed |
| Enter, C in the menu | Continue a saved run when available |
| J | Start a new run over the current save |
| F1, F2 | Settings, cycle sky modes |
| T | Cycle the colour theme |
| B in menus, M, F11 | Toggle music, all audio, fullscreen |

## The beacon

Gear and scrap last one run. Each completed stage banks parts for a rescue beacon. At 6 parts you start with two scrap. At 12 you gain a starting heart. At 24 each new run starts with a rescue line that saves one fall. Crossings, beacon parts and best full-run times persist in SDL’s user preferences folder under `Aridlin/Slipstream`.

**Continue** restores the beginning of the current flight, including gear and remaining rewinds. At a stop, it restores the exact shop or supply hold with purchases and transfers intact. Starting another run replaces the active checkpoint. Defeat on flights 1–4 or victory clears the run and keeps the bank, upgrades, records and beacon. On Linux, saves normally live in `~/.local/share/Aridlin/Slipstream/` or the corresponding XDG data directory.

To revisit a formation, use its hexadecimal seed. For example, `./Slipstream --seed 00000035 --difficulty 2` starts with Redline selected. The difficulty values are 0, 1 and 2. Aircraft already move before takeoff, so departure timing matters.

## Sound and artwork

Use `--audio-credits` on desktop to print the embedded recording sources. The combined Rookfall desktop build includes them in `--licenses`. In the browser console, call `Module.audioCredits()` after the menu loads.

**Mach Cut IVb** plays on the title screen and in flight. The 48 kHz sampler follows speed, style and combat at 188–202 BPM in flight. A pump action, an aluminium plate and a ratchet replace selected drum hits. See the [sample credits](assets/band/MACH-CUT.txt). Choose **Mach Cut IVb** or **Classic** in **Settings → Audio**, beside the Music mute button. Click, tap or press Left or Right to switch. The game saves the selection and keeps the music playing through pause, retries and slow motion.

For the same arrangement with the ordinary drum kit, run `SLIPSTREAM_PERCUSSION=kit Slipstream` on desktop. [SteamVR](tooling/steamvr.md) and [standalone Quest 2](tooling/android/quest/Quest-2.md) are separate experimental builds.

On desktop, `SLIPSTREAM_SCORE=classic Slipstream` also selects Classic at launch. The original arrangement uses 68 acoustic one-shots. The harmony draws on the historic [Folia ground from Corelli’s Op. 5, No. 12](https://imslp.org/wiki/Violin_Sonata_in_D_minor%2C_Op.5_No.12_%27La_Folia%27_%28Corelli%2C_Arcangelo%29), first published in Rome in 1700 by Gasparo Pietra Santa. The hardtekk-inspired flight arrangement runs at 176–184 BPM. Distorted acoustic kick layers and pitch-bent offbeat upright bass drive the rhythm. Strings, brass and fills react to movement and kills. The shop has its own 96 BPM swing arrangement with a quieter piano part.

- [Instrument credits and sample sources](assets/band/SOURCES.txt) cover VCSL, VSCO 2 Community Edition and Virtuosity Drums. [Field recordings and foley](assets/audio/SOURCES.txt) include real footsteps on metal, turbines, rotor noise, wind, a nailer and fireworks. The [enemy recordings](assets/audio/ENEMIES.txt) include an actual quadcopter, propeller aircraft, gas torch and firework. The samples are CC0. The game loads the embedded Opus banks before opening the audio device.
- The 0.7 recording sheets list the sources and edits for [movement](assets/audio/MOVEMENT.txt), [engines and airflow](assets/audio/AIR.txt), [weapons](assets/audio/WEAPONS.txt), [airframe damage](assets/audio/STRUCTURE.txt), [aiming and close passes](assets/audio/INCOMING.txt) and [Relay Zero thunder](assets/audio/RELAY.txt).
- The [military transport by tevy](https://tevy.dev/models/military-transport) uses [modified CC0 geometry](assets/TRANSPORT.txt) with a new cargo interior, opened ramp and moving flight surfaces.
- [Drone by NateGazzard](https://poly.pizza/m/DNbUoMtG3H), [Predator Drone by sftwr314r8](https://poly.pizza/m/3Eio09miiAF) and [Missile by Poly by Google](https://poly.pizza/m/dPVCvXP-S58) are adapted under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). [Model credits and changes](assets/THREATS.txt).
- [Sonic (different version)](https://sketchfab.com/3d-models/sonic-different-version-85f5a208bbe14224bac21e7e54ee7aa3) by [DayTimeShows](https://sketchfab.com/DayTimeShows), credited under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) in the supplied model. [Attribution and adaptations](assets/RUNNER.txt).
- The Rookfall scenes use 14 cleaned Aurelia sprites from the supplied drawings. Slipstream keeps the project’s original Relia model and face textures in 3D. Blender supplies Sova’s motion for the departure sequence.
- Sova and Aurelia speak in short clips cut and retuned from Kenney’s [Voiceover Pack](https://kenney.nl/assets/voiceover-pack) (CC0, Male/9 and Female/ready). Master and Radio control the voices. Radio Focus lowers the background during dialogue. Night Mix softens peaks and sustained engine noise. The Wind + Engines slider controls continuous airflow and motors within Effects.
- The original six-rotor air taxi takes inspiration from [Joby’s aircraft](https://www.jobyaviation.com/technology/). The shop renders its inventory icons from the same geometry as the counter merchandise. The renderer generates normal and roughness maps for the aircraft, metal hardware and suit weave.
- The Dither Press broken-stripes atlas from Signal Geometry drives the four-ink shading and monochrome sky. [Barlow Condensed](assets/Barlow-LICENSE) and [IBM Plex Mono](assets/Plex-LICENSE) use the SIL Open Font License.

## Updates

Standalone builds from 0.4.2 check [GitHub Releases](https://github.com/aridlin/Slipstream/releases/latest) on normal startup. Older installations need one manual upgrade. The copy in Rookfall updates with Rookfall.

On desktop, the check runs in the background. The game verifies the signed release list, download size and SHA-256 before replacing a writable installation. Your current session continues. On Windows the installer waits for the game to close. On Linux the new file takes effect on your next launch. Linux needs `curl` and `openssl` on PATH for updates. Set `SLIPSTREAM_DISABLE_UPDATES=1` to skip automatic desktop checks. You can play offline.

On Android, accept the download when prompted, then confirm installation through Android. Standalone web builds check the current host for a newer version while idle on the title screen.

### Publishing updates

Build the three native targets for the same numeric version. Place the raw files `Slipstream-Linux-x64`, `Slipstream-Windows-x64.exe` and `Slipstream-Android.apk` in a release folder. Keep the private signing key outside that folder and outside the repository. Run `python3 tooling/sign_update.py RELEASE_FOLDER PRIVATE_KEY_PATH`. Publish the resulting `update-v1.bin` and all three raw files alongside the regular installation archives in the stable GitHub release tagged `vX.Y.Z`. Verify that the asset digests on GitHub match the local files before marking the release current.

## Separate Rookfall edition

Slipstream runs on its own. [Rookfall](https://github.com/aridlin/rookfall) also includes the flight campaign after the solo finale. See [The Black Sun Era](STORY-BUILD.md) for Linux, Windows and Android, the Floor 30 transition, console commands and the Blender animation workflow.

## Build and test

### Windows x64 from Linux

Use the UCRT version of MinGW-w64 with POSIX threads, GNU Make, CMake, Ninja, Python 3.12+, curl, GLM and FFmpeg with libopus. The cross-build fetches pinned source archives into `work/win64` and checks their digests. The packaging target also reads GLM and MinGW licence notices from the build host. For a local toolchain set `WIN_TOOLCHAIN_ROOT` to the directory containing `share/licenses` and `x86_64-w64-mingw32/include` (default `/usr`). When using LLVM-MinGW, set `LLVM_MINGW_ROOT` to its installation directory for the LLVM and winpthreads notices. Set `GLM_DIR` and `GLM_LICENSE` to override the GLM header directory and licence file. From the repository root run

```sh
mkdir -p work/tmp work/cache
export TMPDIR="$PWD/work/tmp" XDG_CACHE_HOME="$PWD/work/cache"
make -f tooling/windows.mk -j8 windows-package
```

The Windows executable and ZIP appear under `outputs/`. To exercise all supply stops from a writable test directory, create a `work` subfolder and run `Slipstream.exe --verify supplies`. The Windows tests use a hidden WGL window and dummy audio.

### Linux

Use GNU Make, a C++20 compiler with GNU assembler support, pkg-config, GLM headers and development packages for SDL2, libepoxy, FreeType, libpng, libcurl, liblzma and libopusfile. The asset build needs Python 3 and FFmpeg with libopus. From the repository root run

```sh
mkdir -p work/tmp work/cache
export TMPDIR="$PWD/work/tmp" XDG_CACHE_HOME="$PWD/work/cache"
make -j4
./outputs/Slipstream
```

For a user-local application menu entry and icon, run `make install PREFIX="$HOME/.local"` after building.

Run `make test-endless` to plan and replay 118 transfers for all three routes on two fixed courses.

Run `make test-rooms` with PHP 8.1+ and Python 3 to test the room server and two offscreen players over loopback. See [Room hosting](tooling/rooms/README.md) for deployment details.

The tests use SDL’s offscreen video driver with an OpenGL context and dummy audio. Run `make test` to check moving-deck contact, shallow and deep catches, rocket jump timing, damage direction, armour, weapon and boarding behavior, score playback, seeded navigation, a thirty-stage replay on all three difficulties, the opening scene, stereo flybys, beacon restores, shop transitions, settings, cable matching, rewind, banking, PLIK and profile reload. Test data and captures go to `work/`.

```sh
work/pilot 1 100
work/campaign 1 2
SLIPSTREAM_RENDER_ALL=1 outputs/Slipstream --verify campaign
```

The first command plans 100 formations on each difficulty. The second runs a Redline campaign. The final command renders every tick of the thirty Sport tapes created by `make test`.

The simulation runs at 144 Hz. Collision uses moving hull sections, wing profiles, engine bodies and deck volumes. Rotor blades, cables and distant traffic are scenery. Animated control surfaces keep a neutral collision profile. Enemy impacts use arcade damage rules.

All meshes required for the native build are included. Optional asset tools live in `tooling/`. After installing the pinned Three.js dependency there, `node tooling/export.mjs` rebakes the jets and helicopters. For the transport, pass the [original v1 GLB](assets/TRANSPORT.txt) and `assets/transport.bin` as arguments to `node tooling/transport.mjs`. With Python 3 and NumPy, `python3 tooling/threats.py` rebakes the credited enemy meshes.
