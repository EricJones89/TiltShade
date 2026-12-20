# TILTSHADE · First Light

A single-plane Unreal Engine 5.5 C++ prototype. The HUD draws the board on the engine Entry map. No imported assets or plugins are required.

## Play in Unreal

Install UE 5.5 and a compatible C++ toolchain. Generate project files from TiltShade.uproject, build the TiltShadeEditor Development target and open the project. Press Play in a landscape viewport.

1. Tap or click three different rings. The inventory advances automatically. Select a tower in the bottom row to move it to an empty ring.
2. Tap a placed Sentinel to turn it 45 degrees. Tap the Watchman to reverse its sweep. The Beacon shines in every direction. Play resets the sweep to the right.
3. Press Play while holding the phone steady. Tilt or use arrow keys to reach the green exit. Recenter resets neutral tilt. Retry preserves placement. Rebuild returns to planning.
4. The marble center determines exposure. Sentinel and Beacon cost 20 HP/s each and Watchman costs 25. Damage stacks. No healing. Empty rings are passable.

## iPhone check

On a Mac with compatible Xcode and UE iOS support, configure a unique bundle ID and Apple signing team in Project Settings, provision your device and enable Developer Mode. Connect and trust the iPhone, then use Platforms > iOS > Quick Launch for the device. Check all four tilt directions and Recenter in landscape before tuning sensitivity.

## Standalone checks

Run from the repository root with a C++17 compiler.

    g++ -std=c++17 -Wall -Wextra Tests/Maze.cpp -o /tmp/tiltshade-test && /tmp/tiltshade-test

Tests exercise the portable simulation including a complete route. Unreal compilation, HUD, touch input and device motion still need validation. The striped boost and protected pipe area are placeholders for physical ramps and enclosed pipes. The board uses 2D collision and ray casting.
