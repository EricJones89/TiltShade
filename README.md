# TILTSHADE · 60 mazes + gameplay expansion

A single-plane Unreal Engine 5.9 C++ prototype with a 1200 × 600 world (12 × 6 grid) per maze, versus the previous 800 × 400 world. The full 2:1 board remains visible in landscape; the HUD converts between world and board coordinates for accurate touch placement. The HUD draws an adaptive landscape board on the engine Entry map, with side-mounted inventory, chapter palettes, metal crossings and animated lighthouse sprites. The street art ships with the project. No manual asset import is required.

## Gameplay expansion

The campaign is still a landscape-first, gear-optional puzzle game. This expansion adds energy cells and secret caches, mastery medals, interactive terrain, dynamic lights and obstacles, two new optional tools, six equipment variants, personal-best ghosts, daily/weekly/hard/rescue challenges, a playable level creator, and gear-free score sharing.

- **Campaign:** 60 advanced mazes, one spare foundation per board, 133 optional energy cells including 51 hidden caches. All maps have tested routes without ramps or pipes.
- **Challenges:** open from the landing screen. Daily is one deterministic no-gear maze; Weekly is five mazes with shared health; Hard remixes cleared stages; Rescue requires a second marble before the exit opens.
- **Workshop:** spend earned credits, not real money. Unlock a marble finish or trail with mastery medals, buy optional gear, and choose equipment variants.
- **Creator & community:** build, test, and share custom mazes and gear-free challenge/score codes. No account or server is needed for local code exchange. An optional self-hosted leaderboard lives in [Community](Community/README.md).

See [Expansion features and controls](docs/Expansion.md) and [Creator](docs/Creator.md) for details.

## Play in Unreal

Install UE 5.9 and Visual Studio 2022 17.14+ (or Visual Studio 2026) on Windows, with a compatible C++ toolchain. The project and both build targets now use the 5.9 launcher association and current build/include defaults. Generate project files from TiltShade.uproject, build the TiltShadeEditor Development target and open the project. Press Play in a landscape viewport. On the title screen click or tap **Play** (or press Enter) to start or continue the saved stage in placement mode. The new nighttime East 14th Street artwork (`Content/Street/TitleNight.jpg`, with the original image as fallback) frames the full-width landing menu. It shows cleared stages and earned stars, offers a direct six-chapter browser, and remembers the selected stage. The tilt setting cycles Gentle, Normal and Responsive; choose the one that feels right on your phone.

1. Select a maze with the arrows at each end of the board header. Tap the chapter name to jump to the next ten-stage chapter. Switching mazes clears placements.
2. Drag a lighthouse from the tray or a placed tower to an empty ring. The light magnetically snaps to the nearest eligible ring within 62 world units. A double mint ring and live beam preview confirm the result; the snap stays engaged through slight finger jitter and switches only when another foundation is clearly closer. Release outside its snap zone to cancel. You can also tap a tray icon and then a ring. The inventory advances automatically. Select a tower in the left inventory to move it to an empty ring. Tap an adjustable installed tower to change it. Sentinel and Needle headings are level-designed and locked: tapping or moving either light never changes its heading. The inventory preview and placed arrow show that fixed direction. Every map has one more foundation than the required light count. Drag an unused lighthouse onto an installed light to swap instantly, or drag an installed lighthouse back to the left inventory to free its spot.
3. The tray offers more lights than must be installed. The PLACE counter shows the exact quota. Choose which lights to use and which single foundation to leave empty. Play unlocks at the quota; further lights can only replace a placed light. Drag a Ramp or Pipe from the right inventory to any valid clear floor or wall location. The preview turns mint when valid and red when blocked; near a wall it snaps to the wall's actual position and points across it. On floor it automatically selects a clear horizontal or vertical orientation. Drag a placed item to move it, or back to either gear card to remove it. Invalid drops leave the original placement unchanged. Ordinary walls are solid. All levels have a normal open path without upgrades.
4. Press Play while holding the phone steady. Tilt or use arrow keys / WASD to reach the green exit. Steering uses a filtered neutral position and the same fixed 120 Hz simulation on every display. The marble must reach the exit on the ground. Approach a placed ramp or pipe head-on from either side. A ramp can launch the marble much farther past a wall if the landing lane is clear; the temporary placement guide shows its maximum reach. Steering resumes after landing or leaving the pipe.
5. Tap Pause at the upper right to freeze the maze; Escape also pauses/resumes. Recenter (or C) sets neutral tilt. Retry preserves placement. Rebuild returns to planning. Menu returns to the title without discarding the current build. A long interruption or viewport change pauses active play to prevent unintended motion or health loss.
6. Damage stacks without healing. Finish for one star, retain at least 50 HP for two or escape untouched for three. Next maze advances after a win. Each attempt has a score, three separate mastery medals (health, speed, collection), persistent best records and a personal-best ghost.

### Supply inventory

Start with three ramps and three pipes. Each item regenerates every 30 minutes until its balance reaches five, including time spent away from the game. First-time wins grant a ramp on odd-numbered stages and a pipe on even-numbered stages; chapter finales grant one additional ramp and pipe. Replays grant no repeat reward. Equip up to one of each per maze. Winning consumes one of each upgrade actually traversed, even if crossed several times. Planning, failed runs and unused upgrades cost nothing. The version-2 TiltShadeSupplies save slot tracks balances, refill deadline and first clears; version-1 balances are preserved. Balances above five aren't reduced by free refills. The Workshop offers additional units and permanent ramp/pipe variants using credits earned by clearing levels and mastering medals. No real-money purchases are enabled.

| Tower | Behavior | Tap adjustment | HP per second |
| --- | --- | --- | --- |
| Sentinel | 45° cone | Fixed per level | 20 |
| Watchman | Rotating 35° cone | Reverse sweep | 25 |
| Beacon | Short circular light | Fixed | 20 |
| Floodlight | Wide 120° cone | Turn 90° | 15 |
| Twins | Two opposite rotating cones | Shift start 45° | 20 |
| Strobe | Two seconds on, three off | Fixed | 35 |
| Needle | Tight 14° long-range cone, base reach 470 | Level-authored 15° bearing, locked | 55 |
| Tracker | Steers its searchlight toward a visible marble | Automatic | Varies with difficulty |
| Scanner | Sweeping beam | Automatic | Varies with difficulty |
| Pulse | Expanding illuminated ring | Timed | Varies with difficulty |

## iPhone check

On a Mac with compatible Xcode and UE iOS support, configure a unique bundle ID and Apple signing team in Project Settings, provision your device and enable Developer Mode. Connect and trust the iPhone, then use Platforms > iOS > Quick Launch for the device. Check all four tilt directions and Recenter in landscape before tuning sensitivity.

For a development archive on the configured Mac, run `bash Scripts/package-ios.sh` from the project root. If Unreal is installed elsewhere, set `UE_ROOT` to the UE_5.9 folder first. The script calls Unreal Automation Tool and archives under `Saved/IOSBuild`. Signing certificates and provisioning profiles must be available locally. Keep them out of Git.

## TestFlight (automated iOS release)

[Follow the GitHub → TestFlight setup guide](docs/TestFlight.md). UE 5.9 and Xcode 26+/iOS SDK 26+ are required on the dedicated macOS runner. Pushes to main build Shipping and upload once the runner, app registration, and secure API secrets are configured and the release workflow is explicitly enabled.

## Persistent campaign progress

The last selected stage, its planning layout, tilt sensitivity, supplies, cleared stages, best remaining health and fastest clear time are saved locally. Completing a maze records the best result and prepares the next stage for the next session. Previous supply-save and six-slot planning versions are migrated without losing inventory, clears, or existing tower placements. Two alternating, checksummed save slots retain the prior valid profile in case of an interrupted write, and failed writes retry automatically. Draft placements are revalidated against the current map on restore. Active runs resume only in planning mode, not mid-flight. The expansion uses separate validated save slots for credits, equipment variants, medals, cosmetics, challenge results, ghost tracks, creator drafts and peer score receipts; old campaign progress is not overwritten.

## Standalone checks

Run all seven suites from the repository root with Python and a C++17 compiler: 

    python3 Tools/test_portable.py

On Windows, run `py Tools/test_portable.py` from a Visual Studio Developer Command Prompt. Use `--compiler` to select a compiler; GCC/Clang also support `--sanitize`. The GitHub portable regression workflow runs these same tests when game code changes. Individual test commands:

    g++ -std=c++17 -Wall -Wextra Tests/Maze.cpp -o /tmp/tiltshade-test && /tmp/tiltshade-test
    g++ -std=c++17 -Wall -Wextra Tests/SupplyProgress.cpp -o /tmp/tiltshade-supply && /tmp/tiltshade-supply
    g++ -std=c++17 -Wall -Wextra Tests/LandscapeLayout.cpp -o /tmp/tiltshade-layout && /tmp/tiltshade-layout
    g++ -std=c++17 -Wall -Wextra Tests/AddonDrag.cpp -o /tmp/tiltshade-gear && /tmp/tiltshade-gear
    g++ -std=c++17 -Wall -Wextra Tests/CampaignProgress.cpp -o /tmp/tiltshade-profile && /tmp/tiltshade-profile
    g++ -std=c++17 -Wall -Wextra Tests/Robustness.cpp -o /tmp/tiltshade-robust && /tmp/tiltshade-robust
    g++ -std=c++17 -Wall -Wextra Tests/Needle.cpp -o /tmp/tiltshade-needle && /tmp/tiltshade-needle

Tests complete all 60 freshly regenerated levels with no ramps or pipes, along normal open routes. On every level they also exercise off-center free wall placement for both upgrade types, verify solid-wall collision without an installed upgrade, pipe protection, open-floor placement and longer ramp travel. Separate drag tests cover relocation, invalid-drop cancellation and returning upgrades to the tray. They also check route length, wall counts, fixed Sentinel headings, stronger rolling response, and momentum-dependent airtime. Unreal compilation, HUD, touch input and device motion still need validation. A ramp has a momentum-dependent 0.55–0.88 second launch with up to 89 world units of simulated height, and aims to land 74–126 units beyond the placed ramp center, shortened when the approach/landing lane is blocked. Light exposure still applies. The rolling response uses stronger acceleration and preserves momentum between tilt changes. A pipe captures an approaching marble just before its mouth, accelerates through the sheltered section, then ejects it at speed. All crossings remain on the same collision plane. Layout tests check several landscape screen sizes and side inventory hit areas. Supply tests verify offline refill, caps and first-clear rewards. Save tests cover migration, full byte corruption and truncation detection, backup recovery, score records and validated draft restoration. Robustness checks compare physics at five display rates, test interrupted gameplay and sensor failure, and exercise 120,000 deterministic randomized placement and movement operations across all 60 boards. Needle tests replay both favorable and unfavorable foundation choices on all 28 selected campaign boards, test precise cone/range and wall clipping, and validate sticky snapping and safe swaps. The board uses 2D collision and ray casting.

See the [campaign guide](Campaign.md) for all six chapters. Run `python3 Tools/campaign.py` (Python and g++ required) to sample ten drafts for every stage, simulate the actual motion and lighthouse exposure, enumerate loadouts, select the strongest candidate, and regenerate stages 1–60 and their reference solutions. The follow-on `Tools/needle_design.py` evaluates all 24 locked bearings on 28 selected levels and adds the Needle as an extra option without changing any original foundation or inventory index. Every Needle map has a verified no-upgrade solution. The final `Tools/maze_refine.py` pass tests 780 connected wall arrangements, preserving foundations, original reference routes, fixed bearings, and movement constraints while selecting more connected right-angle layouts on all 60 levels.

## East 14th Street · 1976

![Street art review from Blender](Art/StreetView.png)

The 23 mesh groups in [East14.blend](Art/East14.blend) include eight walk-ups, street fixtures, roof tanks, checker cabs and the avenue. [East14.glb](Art/East14.glb) is the interchange model. These are art sources. The camera above is for reviewing the assets.

The HUD loads [the overhead render](Content/Street/East14.png) once per HUD from the staged Street directory. Leave this raw PNG in place and skip the editor's automatic import prompt if shown. The barriers, hazards, marble and controls are drawn over the road. The original street plate remains a fallback. All 60 rebuilt boards share the full-bleed nighttime street composition, with subtle chapter-specific slate tints; the six chapter plates remain a fallback. The 12 × 6 grid retains the larger paths and obstacles. The final layouts use connected, winding right-angle metal walls, staggered passages, courts and side alleys, with no upgrade sockets; all 60 were refined and resimulated. The former `Wall.png` and `Floors.jpg` assets remain fallback materials. The new wall rendering follows the exact collision rectangles with layered shadows, metal grain and highlights. Later chapters increase tower reach by up to 10% and damage by up to 15%. The reference-style runtime uses a full-bleed nighttime East 14th Street backdrop, beveled metal frames, a baked 12×6 dark slate floor, bright worn-steel wall faces and recessed exit cup. The newer `SlateTile.jpg` and `WeatheredSteel.jpg` materials are independent of collision; run `python3 Tools/bake_slate.py` to generate the single-draw `SlateBoard.jpg` texture. It overlays accurate maze geometry and warm translucent, wall-clipped searchlight meshes. `Equipment.png` contains nine transparent industrial equipment sprites: six tower types, ramp, pipe, and steel marble. `Needle.png` adds the seventh, distinct long-range lamp sprite. The seven upright miniature lighthouse models are packed into `LighthouseModels.png`; `GearModels.png` provides the matching steel ramp and pipe. Physical bodies remain upright while their beams rotate or remain locked according to the rules. The inventory retains the animated lighthouse previews behind the miniature models, and original equipment art remains a fallback. The procedural icons remain a fallback. The side and overhead views are renders of the same geometry. Gameplay remains single-plane.

To refresh after editing the model in Blender 4.3, save the blend file and run the second command below from the project root. The first command rebuilds the mesh scene from scratch and overwrites the blend and GLB files.

```sh
blender -b -t 2 -P Tools/street.py
blender -b Art/East14.blend -t 2 -P Tools/render_street.py
```

## Lighthouse placement previews

| Sentinel | Watchman | Beacon | Floodlight | Twins | Strobe | Needle |
| --- | --- | --- | --- | --- | --- | --- |
| ![](Art/Lighthouses/Sentinel.gif) | ![](Art/Lighthouses/Watchman.gif) | ![](Art/Lighthouses/Beacon.gif) | ![](Art/Lighthouses/Floodlight.gif) | ![](Art/Lighthouses/Twins.gif) | ![](Art/Lighthouses/Strobe.gif) | ![](Art/Lighthouses/Needle.gif) |

The moving highlight on fixed lights illustrates their coverage. They deal continuous damage. Only Strobe switches off. The animated frames remain available as a fallback in a single staged PNG. The inventory uses the animated radar/GIF frames to demonstrate each light's behavior. Placed and dragged towers use the detailed equipment sprites, rotating directional lights to match the actual beam directions. Run `python3 Tools/lighthouse_icons.py` with Pillow installed to rebuild the GIFs, atlas and frame table together.

