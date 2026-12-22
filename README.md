# TILTSHADE · 60 mazes

A single-plane Unreal Engine 5.6 C++ prototype. The HUD draws the board on the engine Entry map. The street art ships with the project. No manual asset import is required.

## Play in Unreal

Install UE 5.6 and a compatible C++ toolchain. Generate project files from TiltShade.uproject, build the TiltShadeEditor Development target and open the project. Press Play in a landscape viewport. On the title screen click or tap **Play** (or press Enter) to start First Light in placement mode.

1. Select a maze with the arrows above the board. Tap the maze name to jump to the next ten-stage chapter. Switching mazes clears placements.
2. Drag a lighthouse from the tray or a placed tower to an empty ring. The mint outline and beam preview show where it will land. Release away from a free ring to cancel. You can also tap a tray icon and then a ring. The inventory advances automatically. Select a tower in the bottom row to move it to an empty ring. Tap an installed tower to adjust it. Four empty rings stay passable.
3. The tray shows one of each required tower and drops to zero once placed. Place every tower to enable Play. Select Ramp or Pipe above the board and tap a wall **+**. Tap **R** or **P** to unequip. Bare crossings take 0.85 seconds and leave the ball exposed.
4. Press Play while holding the phone steady. Tilt or use arrow keys to reach the green exit. Approach the center of a crossing from either side. Steering resumes after landing or leaving the pipe.
5. Tap Pause at the top to freeze the maze. Recenter sets neutral tilt. Retry preserves placement. Rebuild returns to planning.
6. Damage stacks without healing. Finish for one star, retain at least 50 HP for two or escape untouched for three. Next maze advances after a win. Scores are session-only.

### Supply inventory

Start with three ramps and three pipes. Equip up to one of each per maze. Winning spends one of each upgrade actually traversed, even if crossed several times. Planning, failed runs and unused upgrades cost nothing. Each win (including replays) awards one item, alternating ramp then pipe. Balances (up to 999 each) and the next reward persist locally in the TiltShadeSupplies save slot. The tray displays total stock until the win settles.

| Tower | Behavior | Tap adjustment | HP per second |
| --- | --- | --- | --- |
| Sentinel | 45° cone | Turn 45° | 20 |
| Watchman | Rotating 35° cone | Reverse sweep | 25 |
| Beacon | Short circular light | Fixed | 20 |
| Floodlight | Wide 120° cone | Turn 90° | 15 |
| Twins | Two opposite rotating cones | Shift start 45° | 20 |
| Strobe | Two seconds on, three off | Fixed | 35 |

## iPhone check

On a Mac with compatible Xcode and UE iOS support, configure a unique bundle ID and Apple signing team in Project Settings, provision your device and enable Developer Mode. Connect and trust the iPhone, then use Platforms > iOS > Quick Launch for the device. Check all four tilt directions and Recenter in landscape before tuning sensitivity.

For a development archive on the configured Mac, run `bash Scripts/package-ios.sh` from the project root. If Unreal is installed elsewhere, set `UE_ROOT` to the UE_5.6 folder first. The script calls Unreal Automation Tool and archives under `Saved/IOSBuild`. Signing certificates and provisioning profiles must be available locally. Keep them out of Git.

## Standalone checks

Run from the repository root with a C++17 compiler.

    g++ -std=c++17 -Wall -Wextra Tests/Maze.cpp -o /tmp/tiltshade-test && /tmp/tiltshade-test

Tests exercise the portable simulation including a complete route for all 60 stages. Unreal compilation, HUD, touch input and device motion still need validation. A ramp jumps one wall in 0.28 seconds with exposure damage. A pipe carries the marble through a wall in 0.55 seconds with full protection. Crossings use timed motion on the 2D board. The board uses 2D collision and ray casting.

See the [campaign guide](Campaign.md) for all six chapters. Run `python3 Tools/campaign.py` to regenerate stages 1–60 and their test paths.

## East 14th Street · 1976

![Street art review from Blender](Art/StreetView.png)

The 23 mesh groups in [East14.blend](Art/East14.blend) include eight walk-ups, street fixtures, roof tanks, checker cabs and the avenue. [East14.glb](Art/East14.glb) is the interchange model. These are art sources. The camera above is for reviewing the assets.

The HUD loads [the overhead render](Content/Street/East14.png) once per HUD from the staged Street directory. Leave this raw PNG in place and skip the editor's automatic import prompt if shown. The barriers, hazards, marble and controls are drawn over the road. All 60 boards use this backdrop. The side and overhead views are renders of the same geometry. Gameplay remains single-plane.

To refresh after editing the model in Blender 4.3, save the blend file and run the second command below from the project root. The first command rebuilds the mesh scene from scratch and overwrites the blend and GLB files.

```sh
blender -b -t 2 -P Tools/street.py
blender -b Art/East14.blend -t 2 -P Tools/render_street.py
```

## Lighthouse placement previews

| Sentinel | Watchman | Beacon | Floodlight | Twins | Strobe |
| --- | --- | --- | --- | --- | --- |
| ![](Art/Lighthouses/Sentinel.gif) | ![](Art/Lighthouses/Watchman.gif) | ![](Art/Lighthouses/Beacon.gif) | ![](Art/Lighthouses/Floodlight.gif) | ![](Art/Lighthouses/Twins.gif) | ![](Art/Lighthouses/Strobe.gif) |

The moving highlight on fixed lights illustrates their coverage. They deal continuous damage. Only Strobe switches off. The tray uses the same frames as the GIFs in a single staged PNG, with rotation and direction applied in the HUD. Run `python3 Tools/lighthouse_icons.py` with Pillow installed to rebuild the GIFs, atlas and frame table together.
