# TiltShade gameplay expansion

This update preserves the landscape-first 1200 × 600 playfield (12 × 6 cells), the existing campaign and the rule that equipment purchases must never be required. It adds the following systems on top of the previous planning/rolling loop. The existing campaigns and save slots remain compatible.

## Play

- From **Play Campaign**, choose the usual lighthouse loadout with one spare foundation. Tap the stage header to freeze/resume the continuous beam preview; then press Play.
- Cyan energy cells are optional; violet secret caches reveal when the marble approaches their alcoves. The score rail shows cells, score, time/par, shadow streak, near misses and tricks. Crossing a ramp or pipe at speed and escaping a beam can earn combos. Rolling back and forth cannot endlessly farm points. The result panel records separate health, speed and collection medals.
- Unlit path travel builds the shadow multiplier, while idle time or damage breaks the streak. Watch the event pop-up. Retry retains the planning layout; the failure panel identifies the last damaging tower.
- Terrain colors indicate ice (low friction), grip/rubber, gravel and conveyor tiles. The light sensor opens its connected gate when illuminated; the pressure plate holds its gate open temporarily. Timed gates cycle, one-way gates constrain direction, moving screens block beams, mirrors reflect them, and magnets attract or repel the ball. In Build mode a dotted connector links switches to their gates. These mechanisms are designed around validated no-gear paths.
- Tracker follows the marble within its visible field; Scanner sweeps a beam; Pulse sends an expanding ring. They have individual model sprites and animated previews in hard/rescue and creator modes. The existing Sentinel and Needle bearings remain level-authored and fixed.
- The default campaign preserves the original curated tower inventories. More dangerous mechanics and new tower choices are available in Hard remixes. Chapter finales combine chapter mechanics and have distinct gold trim; they remain in the existing 12 × 6 playfield so the whole map fits a landscape phone. Each chapter uses a different terrain mix and chapter art.
- A translucent-style outlined personal-best ghost follows the fastest saved campaign run. It does not collide, damage, or affect the score. The marble and trail respond visually to speed, launches, rebounds, pickups and damage. Compatible controllers get short force-feedback pulses; mobile vibration behavior still needs device testing.

## Workshop and add-ons

The gear tray header switches between ordinary and special gear. Ramp/pipe drag-and-drop and time replenishment still work as before. The new special tools are optional: arm a Blackout before Play, then tap its run-time button to disable the nearest installed lighthouse for three seconds; tap Rebound and then a clear floor position to install a momentum-redirecting spring. Specials consume stock only on a win in which they were activated.

Buy additional equipment using credits, which are earned for first clears and new medals, or for daily and weekly progress. No real-money currency or in-app purchase is implemented. Once a gear variant is unlocked, selecting it later costs nothing. Styles affect physics, not just appearance:

| Tool | Standard | Variant 1 | Variant 2 |
| --- | --- | --- | --- |
| Ramp | Balanced reach/airtime | High Arc: longer airtime, shorter reach | Skimmer: low, quick flight, longer low-speed reach |
| Pipe | Balanced capture and release | Steady: longer shelter, more controlled exit | Turbo: fast transit and powerful exit |

Chapter progress, mastery and gear are saved locally. Marble finishes and trails unlock with medal counts. The old health stars and best times are still available.

## Replay and challenges

Open **Challenges** from the main screen.

- **Daily:** one deterministic UTC-day existing maze with standard, gear-free rules, shared by every player.
- **Weekly Gauntlet:** five predetermined difficulty-banded mazes; remaining health carries into the next maze. Retry restarts a defeated/completed gauntlet; progressing to the next stage does not heal the marble. Weeks reset Monday UTC. Replays do not repeatedly grant the first-clear credit reward.
- **Hard:** revisit a cleared stage with increased beam range/damage, optional new lighthouse choices and additional terrain/machine mechanics.
- **Rescue:** press the marked plate if needed, then find the second marble and carry it to the exit. This has a separately validated zero-gear solution for every stage. Rescue and hard mode do not alter campaign unlocks.
- **Import Challenge:** paste a route code or custom map code from the clipboard. A time target in a route code is enforced. A successful challenge can be copied from Community for a friend to try.
- **Community:** copy your completed gear-free daily/weekly score receipt, paste a friend's code, and view local rankings. Score receipts contain a pseudonym and result, not personal account data. Scores are self-reported; checksums detect damage to codes, not fraud. The optional [self-hosted scoreboard](../Community/README.md) is included, but no public server is deployed.

## Creator

Open **Level Creator** on the main screen. Tap a grid edge to toggle a wall, select a foundation and then tap a cell to move it, or cycle a selected tower through any of the ten lighthouse types. There is always one extra foundation and extra inventory choice. Local drafts (even safe disconnected drafts) are saved. The green editor path is a geometry check, not a guarantee of a light-damage clear. A custom board must be completed without any optional gear in Playtest before it can be exported. An imported board must be playtested again before re-sharing. See [Creator controls and format details](Creator.md).

## Verification / remaining device work

- 13 portable C++ test suites: original campaign clearance, randomized game-state tests (120,000), layout checks, save recovery, Needle fixtures, and the new mechanics, rewards, progression, challenges, creator and community modules.
- All 60 advanced campaign maps and 60 hard remixes have a tested reference clear without optional equipment. All 60 normal maps have speed-medal and full-collection routes under the advanced mechanics. All 60 rescue variants and 24 complete five-stage gauntlets were simulated with shared health.
- 45 normal campaign light switches and 40 mirrors were tested for actual useful light interaction. The rewards include 133 cells and 51 hidden/detour caches.
- Tests cover all six ramp/pipe variant profiles, finite credit rewards, corruption rejection, 12,000 randomized expansion state operations, creator round-trip, no-gear custom playtesting, and 12,000 malformed creator codes. Competition HTTP/SQLite tests run separately in CI.
- Unreal-native compilation and landscape device playtest remain necessary. The portable tests are not a substitute for a real UE 5.9 Windows build/iPhone TestFlight test.
- Original sound effects and chapter soundtracks are not included; there are no audio assets in this update. Haptic and visual feedback hooks are present. Native live global rankings would require a secured, deployed backend and authoritative validation; the included share-code/local leaderboard and optional web server work without pretending such a service is operational.

Run tests from the repo root:

```sh
python Tools/test_portable.py
python -m unittest discover -s Community -p test_server.py
python Tests/test_testflight.py
```
