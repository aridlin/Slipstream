# Slipstream · 0.95 private Linux preview

Extract the archive on a secondary drive and run **Run-Slipstream.sh**. It starts offline, uses the separate 0.95 test profile and leaves the regular installation alone. There are no automatic updates. To go back, close the preview and open your regular game.

## Campaign slots

At the title, choose **Slot** or press **L**. Use the arrows, D-pad or 1–3 to pick a campaign, then **Enter** or **A** to return to its title. **Continue** resumes its current flight, shop or supply hold. Each slot has its own bank, permanent upgrades, beacon parts, best campaign times and flight suits. Flight School results, controls, Endless records and ghosts are shared across the three slots in one profile.

**New Run** offers an unused slot first if one is available. If you choose a slot with an active run, the next screen shows what you’ll lose. Press **Y** or tap **Replace** to confirm. Press **Enter**, **A**, **B** or **Esc** to cancel. A replacement keeps permanent progress and clears the current route, equipment and wallet.

An existing campaign in this profile appears in Slot 1. Its checkpoint stays in the original file and upgrades only when saved. An older installation will see Slot 1. Use the 0.95 preview to access Slots 2 and 3. If a save changed elsewhere, reselect the slot to review it. If storage is unavailable, choose another slot or **Play Unsaved** for a temporary practice run.

## Flight School

Choose **Flight School** on the title screen or press **K**. The offline preview also accepts **P**. In a LAN session P opens multiplayer. You can try the missile ride first. No medal gates another lesson.

- Choose a row with the arrows or D-pad. Press **Enter**, **A** or **Fly**. You can read the prompt and aim before the clock starts.
- Use **H** or **Y** in the picker or pause screen to toggle hints. Prompts follow your bindings. On touchscreens only the buttons for the current drill appear.
- Tap your restart binding during a flight for an instant retry. It defaults to **R** or D-pad down. After landing, **Enter** or **A** advances, and **R** or **X** flies the same drill again. If a move fails, press **Enter** or **A** to retry.
- **Esc** or **Start** pauses a flight. From pause or the result screen, use **Esc**, **B** or **Lessons** to return to the list. Back again returns to the title.

| Drill | What to try |
| --- | --- |
| Deck Jump | Get a running start. Aim for the centre of the next aircraft. |
| Wings Out | Jump near the nose and hold jump as you glide. |
| Wing Recovery | Reach up to the left wing. Keep your grip and jump again to vault. |
| Rocket Lift | Aim at your boots, fire the RPG and run forward. Look up to steer. |
| Reel In | Hold fire on the drone. Release the harpoon to bank the pull. |
| Cut the Winch | Jump in place and dash as the cable starts pulling you sideways. |
| Missile Ride | Hold use as you jump. Stay on through the first bank, then jump off. |

Any clean finish earns bronze. The chevrons show your best medal. The timer keeps your fastest successful run separately. The school saves only medals, times and hint preference in `school-v1.txt`. It never spends campaign scrap or rewinds. Open the console with backtick to practise a campaign encounter with `flight 10`, then use `exit` to leave.

## Flight suits

Press **I** on the title screen, tap **Suits** or click the right stick. Courier unlocks after Flight 5, Static after Flight 15 and Afterimage after Flight 30. Earlier campaign progress counts. Use left and right to choose, up and down to rotate, and **Tab** or **X** on a controller to spread the wings. **Enter** or **A** equips the design. **Esc** or **B** returns to the title.

Your selection changes the gloves, suit, pack and wings. It also shows up on your partner's screen in a LAN game using this preview. It has no effect on movement, damage or records.

## Controller

Use an SDL-compatible controller. Button names follow the Xbox layout. Press **View** at the title or in solo pause to adjust the stick dead zone, look speed and vertical inversion or to exchange two button assignments.

| Input | In flight |
| --- | --- |
| Left and right sticks | Move and look |
| A / B | Jump and hold to glide / dive |
| X / Y | Interact or board / EMP |
| LB / RB | Dash / RPG |
| LT / RT | Right hand, initially grip / left hand, initially fire |
| Left stick click / right stick click | Hold Time Slip / change camera or revive a teammate |
| D-pad up / down | Contracts / hold to restart |
| D-pad left / right | Stow or draw the left or right weapon |
| View + left / right in co-op | Throw a gun / pass scrap |
| Start | Pause or resume |

Hold the left stick click and press D-pad up to take an intentional rewind. Use the D-pad or left stick to navigate, **A** to select or hold a control and **B** to go back. At the title, **X** opens Ghost Race, **Y** opens Custom Endless and the left stick click opens Settings. In solo pause, **X** opens replay. In replay, use **A** to play or pause, **Y** to change camera, **X** to add a camera key, **LB** for speed, **View** for the HUD and **RB** to save a clip.

## Try a gunship

- **Pilot.sh** starts inside the cabin. Hold the left mouse button on the pilot. When the pilot drops, hold **E** to take the controls. Keep the gun mounted. Your partner covers the first drone. The second drone predicts your course. Wait for **BANK TO EVADE** and turn hard with **A** or **D**. Look up to climb. Press **Space** to jump back onto the convoy.
- **Gunner.sh** starts on a wing. Press **E** to ride the cable. Track each drone and hold the left mouse button to fire. Stop both before they hit the aircraft.
- The other seat is scripted in each drill. The clock waits for your first action. Hold **R** to restart. Open the console with backtick and enter `exit` to return to the menu. For vertical practice run `./Pilot.sh --portrait` or `./Gunner.sh --portrait`.

## Play together on a trusted LAN

Both players need this Linux preview, Python 3 and libcurl. The host also needs PHP CLI 8.1 or later. Each player opens a terminal in their extracted folder. Use the host computer’s private IPv4 address in both commands. For example, if it is 192.168.1.40, use the following commands.

- Host runs `python3 Lan.py host 192.168.1.40`.
- Second pilot runs `python3 Lan.py join 192.168.1.40`.

Press **P** at the title. Choose Co-op, Race or **S** for Sprint. Give the second player the six-digit room code. Either player can add `--portrait` to their launch command. The first regular gunship pass can appear on Flight 4. In co-op, grab a gunship door, shoot the pilot and hold **E**. The second pilot presses **E** within cable reach to join.

Keep the host window open until the match ends. The relay uses plain HTTP on TCP port 38609. It keeps live room data in a private RAM-backed folder when available, otherwise in a temporary folder beside the launcher. Closing the host normally clears that data. Use a trusted network and leave router port forwarding off. This preview has no public matchmaking. It was tested with two processes on one computer.

## Race a ghost

Run Race-Stunt.sh for Flight 5 at Sport speed with the shotgun and Slip Coil. The included test pilot finishes in 17.243 seconds with 1,704 peak style. Press W to study a run or Enter to race. R retries. G races your own finish. B returns to setup. S saves your finish to Clips. C copies the code. Your latest finish is saved separately.

Each of the 30 numbered files in Races contains a complete flight made with automated game controls. Choose another by dropping its .slip file on the title screen or starting the game with ./Run-Slipstream.sh --ghost Races/Flight-7.slip. For a new challenge press V at the title, select a course and gear, then Enter. In setup press V to import a friend's code or L for your last local finish.

## Tune the mix

Press F1 and select Audio. Try Night Mix and lower Wind + Engines to 60% for a quieter session. Radio Focus makes room for the character sounds. The radio uses short voice sounds with the full line printed on screen. After rewinding, try jumping off your echo or hitting it with an EMP to hear different replies. Incoming threats take priority. Peaceful and clean recording keep the channel quiet.

## Record a vertical flight

1. At the title screen press F9, then U. On Course, try Sunrise, Sweeping, Short and Steady. Press Tab for Pilot, select Peaceful and Clean / First, then press Enter.
2. After a jump or two, pause with Esc. Press F8. Press Space to pause playback. Use the timeline or square brackets to find an event.
3. For an orbit, press 3, drag to choose the starting angle and press K. Scrub ahead, change the angle and press K again. Press Home and Space to watch. Press 1 to switch to the original view.
4. X saves the entire replay at the selected speed to Clips beside the launcher. Wait for MP4 SAVED before resizing or closing. The viewer and export include game effects at the pilot's position. Music and dialogue are omitted. FFmpeg with libx264 and AAC must be on PATH.
5. Esc returns to the paused game. See README.md for controls and setup. The public builds and their update instructions apply to the regular game.
