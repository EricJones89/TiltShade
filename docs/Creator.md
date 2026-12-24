# Community maze creator

The editor supports the existing twelve-by-six landscape board. Start and exit
are fixed. Add or remove walls by tapping a grid edge; switch to foundations
and move the selected foundation by tapping a cell; cycle an inventory slot to
change its lighthouse. The number of required lights is adjustable (2–5), and
there is exactly one extra foundation plus a choice of inventory lights. Sentinel
and Needle bearings remain fixed during each run, but the editor can rotate
their starting directions. Use an existing campaign stage as a template or
clear its walls to start a new design.

## Play and publish

1. Edit the board. An unfinished or disconnected draft is allowed, but its
   playtest action is disabled until there is a geometric route avoiding every
   foundation. This is a conservative geometry check, not a guarantee that a
   particular lighthouse arrangement survives.
2. Playtest the resulting maze using the normal placement and marble controls.
   Ramps, pipes, blackout and rebound gear are unavailable. Finish with positive
   health.
3. Return to the editor. A successful no-gear clear certifies that exact layout.
   Copy its `TSL1-` code and send it to friends. Editing any wall, pad, inventory
   or bearing cancels certification, so test the revised maze again.
4. To play someone else's maze, copy their code to your clipboard, open the
   creator and import. Playtest it to certify it locally; imported claims of
   completion are not trusted.

Creator playtests do not consume campaign supplies, unlock campaign stages or
change campaign stars. The editor offers all ten lighthouse types, including Tracker, Scanner
and Pulse, while preserving the seven-slot inventory limit. Local drafts are
saved in a distinct checksummed format that also permits disconnected layouts;
only a locally certified layout retains certification after reopening. The
public import code never accepts local certification flags.

## Portable validation

`LevelCreator.h` admits only canonical internal 16-unit walls, unique valid
cell-center foundations and bounded tower inventories. The fixed-size base64url
code contains a wall bitmap, required and offered light counts, pad cells,
inventory types, fixed bearings and a checksum. It accepts neither arbitrary
coordinates nor file paths/assets. The checksum detects corrupt copies, **not
authentication or anti-cheat**. Received codes are validated before becoming
editable boards.

The portable test suite checks all sixty campaign templates for valid geometric
routes and exact encoding round trips. It also performs a successful no-gear run
through the actual fixed-step simulation, rejects stale/gear-assisted
certification attempts, and exercises malformed input including checksum-valid
but impossible layouts. Rendering, clipboard behavior and touch interaction
still need to be confirmed in an actual Unreal/device build.
