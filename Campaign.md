# TiltShade campaign design

Each level requires a subset of its offered lighthouses and has exactly one more foundation than required lights. All upgrades remain optional. Each draft is evaluated with the game physics and wall-clipped light damage. The simulator enumerates distinct tower/foundation combinations on a reference tilt route, estimates damage at 30 Hz, and verifies the best setup, the poorest estimated setup with optimized headings and the best setup for every viable spare foundation and offered tower through the real 120 Hz simulation. Other routes and player movement can produce different results.

Up to ten candidate layouts were evaluated for every stage in the final design pass, following an earlier full-campaign prototype. Crosswise precincts alternate with staggered vertical gates. Winning candidates are selected for tradeoffs, viable alternatives, route shape and progressive difficulty. The reported outcomes below are simulator results, not guarantees for human play.

**Final verification:** 175,392 distinct tower/foundation assignments scored across selected maps. 58,615 estimated viable on the reference route; each map has a verified no-upgrade solution for each possible empty foundation and every offered tower. The poorest tested optimized setup fails on 53 maps. All 60 reference solutions reach the exit with at least 48.4 HP.

## Breakwater

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 01 · First Light | Offset gates | 2 / 4 | W | Sentinel, Watchman, Beacon, Twins | 100.0 / 18.3 | 36/36 | 3/3 |
| 02 · Backwash | Switchback | 2 / 4 | — | Floodlight, Beacon, Watchman, Twins | 100.0 / 29.8 | 36/36 | 3/3 |
| 03 · Twin Reefs | Twin courts | 2 / 4 | E | Twins, Sentinel, Strobe, Floodlight | 100.0 / 0.1 | 35/36 | 3/3 |
| 04 · Flash Point | Three-way cut | 2 / 4 | — | Strobe, Floodlight, Twins, Beacon | 100.0 / 0.0 | 34/36 | 3/3 |
| 05 · Night Watch | Long avenue | 2 / 4 | — | Watchman, Twins, Strobe, Floodlight | 100.0 / 19.8 | 36/36 | 3/3 |
| 06 · Mooring | Pocket alleys | 2 / 5 | E | Sentinel, Floodlight, Beacon, Watchman, Needle | 100.0 / 0.0 | 55/60 | 3/3 |
| 07 · Salt Steps | Hook passage | 2 / 4 | N | Floodlight, Sentinel, Watchman, Strobe | 100.0 / 0.9 | 36/36 | 3/3 |
| 08 · Slipway | Island blocks | 2 / 5 | — | Beacon, Watchman, Twins, Floodlight, Needle | 100.0 / 0.0 | 52/60 | 3/3 |
| 09 · Harbor Bell | Dogleg | 2 / 4 | — | Floodlight, Watchman, Strobe, Beacon | 100.0 / 0.0 | 34/36 | 3/3 |
| 10 · Outer Gate | Outer circuit | 2 / 5 | NW | Sentinel, Strobe, Twins, Floodlight, Needle | 100.0 / 0.0 | 51/60 | 3/3 |

## Glass Sound

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 11 · Blue Channel | Offset gates | 3 / 5 | SW | Sentinel, Watchman, Floodlight, Beacon, Twins | 100.0 / 40.4 | 240/240 | 4/4 |
| 12 · Glass Hook | Switchback | 3 / 6 | — | Floodlight, Watchman, Beacon, Twins, Strobe, Needle | 99.8 / 0.0 | 321/480 | 4/4 |
| 13 · Narrow Wake | Twin courts | 3 / 5 | E | Sentinel, Twins, Strobe, Floodlight, Beacon | 95.4 / 0.0 | 181/240 | 4/4 |
| 14 · Sailcloth | Three-way cut | 3 / 5 | SW | Watchman, Beacon, Floodlight, Twins, Sentinel | 100.0 / 0.0 | 239/240 | 4/4 |
| 15 · East Cut | Long avenue | 3 / 6 | W | Strobe, Watchman, Sentinel, Floodlight, Twins, Needle | 100.0 / 0.0 | 371/480 | 4/4 |
| 16 · Foam Line | Pocket alleys | 3 / 5 | S | Twins, Watchman, Floodlight, Beacon, Sentinel | 100.0 / 1.4 | 240/240 | 4/4 |
| 17 · Sandbar | Hook passage | 3 / 6 | — | Strobe, Beacon, Twins, Floodlight, Watchman, Needle | 100.0 / 0.0 | 384/480 | 4/4 |
| 18 · Split Tide | Island blocks | 3 / 5 | E | Watchman, Twins, Floodlight, Sentinel, Beacon | 100.0 / 0.0 | 239/240 | 4/4 |
| 19 · Whitecaps | Dogleg | 3 / 6 | W | Strobe, Sentinel, Watchman, Floodlight, Twins, Needle | 100.0 / 0.0 | 396/480 | 4/4 |
| 20 · Sound Barrier | Outer circuit | 3 / 5 | E | Twins, Watchman, Strobe, Sentinel, Floodlight | 100.0 / 0.0 | 226/240 | 4/4 |

## Lantern Keys

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 21 · Lantern Row | Offset gates | 3 / 6 | E | Sentinel, Watchman, Beacon, Floodlight, Twins, Needle | 100.0 / 0.0 | 412/480 | 4/4 |
| 22 · Crosscurrent | Switchback | 3 / 5 | SE | Sentinel, Watchman, Floodlight, Twins, Strobe | 100.0 / 0.0 | 213/240 | 4/4 |
| 23 · Signal Hill | Twin courts | 3 / 5 | — | Watchman, Beacon, Floodlight, Strobe, Twins | 100.0 / 0.0 | 193/240 | 4/4 |
| 24 · Drift Net | Three-way cut | 3 / 6 | NE | Sentinel, Beacon, Twins, Strobe, Watchman, Needle | 100.0 / 0.0 | 357/480 | 4/4 |
| 25 · Four Corners | Long avenue | 3 / 5 | SW | Sentinel, Floodlight, Twins, Strobe, Beacon | 88.6 / 0.0 | 195/240 | 4/4 |
| 26 · Black Buoy | Pocket alleys | 3 / 6 | E | Watchman, Beacon, Twins, Strobe, Sentinel, Needle | 95.6 / 0.0 | 288/480 | 4/4 |
| 27 · Blind Bend | Hook passage | 3 / 5 | E | Watchman, Beacon, Floodlight, Twins, Sentinel | 100.0 / 0.0 | 239/240 | 4/4 |
| 28 · Chain Ferry | Island blocks | 3 / 6 | W | Sentinel, Watchman, Twins, Strobe, Floodlight, Needle | 100.0 / 0.0 | 279/480 | 4/4 |
| 29 · Low Water | Dogleg | 3 / 5 | — | Beacon, Floodlight, Twins, Strobe, Watchman | 97.0 / 0.0 | 185/240 | 4/4 |
| 30 · Keyhole | Outer circuit | 3 / 6 | — | Watchman, Floodlight, Twins, Strobe, Beacon, Needle | 100.0 / 0.0 | 349/480 | 4/4 |

## Storm Coast

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 31 · Squall | Offset gates | 4 / 6 | NE | Watchman, Beacon, Floodlight, Twins, Strobe, Sentinel | 99.5 / 0.0 | 822/1800 | 5/5 |
| 32 · Rain Shadow | Switchback | 4 / 7 | NE | Sentinel, Watchman, Twins, Strobe, Floodlight, Beacon, Needle | 100.0 / 0.0 | 2033/4200 | 5/5 |
| 33 · Spindrift | Twin courts | 4 / 7 | NW | Sentinel, Watchman, Beacon, Strobe, Twins, Floodlight, Needle | 90.3 / 0.0 | 1841/4200 | 5/5 |
| 34 · Riptide | Three-way cut | 4 / 6 | SW | Watchman, Floodlight, Twins, Strobe, Beacon, Sentinel | 85.1 / 0.0 | 1242/1800 | 5/5 |
| 35 · Storm Eye | Long avenue | 4 / 7 | SE | Sentinel, Beacon, Floodlight, Twins, Watchman, Strobe, Needle | 100.0 / 0.0 | 2066/4200 | 5/5 |
| 36 · Swell | Pocket alleys | 4 / 6 | S | Beacon, Floodlight, Twins, Strobe, Sentinel, Watchman | 93.5 / 0.0 | 867/1800 | 5/5 |
| 37 · Broken Mast | Hook passage | 4 / 7 | NW | Sentinel, Watchman, Floodlight, Strobe, Beacon, Twins, Needle | 100.0 / 0.0 | 2762/4200 | 5/5 |
| 38 · Lightning Bay | Island blocks | 4 / 6 | NW | Watchman, Beacon, Twins, Strobe, Sentinel, Floodlight | 87.5 / 0.0 | 866/1800 | 5/5 |
| 39 · Wind Shear | Dogleg | 4 / 7 | NW | Sentinel, Floodlight, Twins, Strobe, Beacon, Watchman, Needle | 100.0 / 0.0 | 2434/4200 | 5/5 |
| 40 · Landfall | Outer circuit | 4 / 6 | E | Watchman, Floodlight, Twins, Strobe, Beacon, Sentinel | 94.2 / 0.0 | 809/1800 | 5/5 |

## Midnight Strait

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 41 · Moon Pool | Offset gates | 4 / 7 | NW | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 86.9 / 0.0 | 1553/4200 | 5/5 |
| 42 · Silent Running | Switchback | 4 / 6 | E | Sentinel, Watchman, Beacon, Floodlight, Strobe, Twins | 85.3 / 0.0 | 747/1800 | 5/5 |
| 43 · Dead Calm | Twin courts | 4 / 7 | W | Sentinel, Watchman, Beacon, Twins, Strobe, Floodlight, Needle | 96.3 / 0.0 | 1557/4200 | 5/5 |
| 44 · Cold Front | Three-way cut | 4 / 6 | NW | Sentinel, Watchman, Floodlight, Twins, Strobe, Beacon | 90.3 / 0.0 | 1269/1800 | 5/5 |
| 45 · Dark Mirror | Long avenue | 4 / 7 | W | Sentinel, Beacon, Floodlight, Twins, Strobe, Watchman, Needle | 100.0 / 0.0 | 1431/4200 | 5/5 |
| 46 · Nocturne | Pocket alleys | 4 / 6 | W | Watchman, Beacon, Floodlight, Twins, Strobe, Sentinel | 95.8 / 0.0 | 1181/1800 | 5/5 |
| 47 · Ink Trail | Hook passage | 4 / 7 | NW | Sentinel, Watchman, Beacon, Twins, Strobe, Floodlight, Needle | 100.0 / 0.0 | 2033/4200 | 5/5 |
| 48 · Starless | Island blocks | 4 / 6 | E | Watchman, Beacon, Floodlight, Twins, Strobe, Sentinel | 67.7 / 0.0 | 906/1800 | 5/5 |
| 49 · Last Ferry | Dogleg | 4 / 7 | NW | Sentinel, Watchman, Floodlight, Twins, Strobe, Beacon, Needle | 96.5 / 0.0 | 2095/4200 | 5/5 |
| 50 · Midnight Run | Outer circuit | 4 / 6 | SE | Watchman, Beacon, Floodlight, Twins, Strobe, Sentinel | 82.8 / 0.0 | 851/1800 | 5/5 |

## Eclipse

| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |
|---|---|---:|---|---|---:|---:|---:|
| 51 · First Contact | Offset gates | 5 / 6 | N | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe | 48.4 / 0.0 | 664/4320 | 6/6 |
| 52 · Corona | Switchback | 5 / 7 | SW | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 91.8 / 0.0 | 3442/15120 | 6/6 |
| 53 · Diamond Ring | Twin courts | 5 / 7 | S | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 96.5 / 0.0 | 3030/15120 | 6/6 |
| 54 · Solar Wind | Three-way cut | 5 / 6 | W | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe | 52.5 / 0.0 | 730/4320 | 6/6 |
| 55 · False Dawn | Long avenue | 5 / 7 | SW | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 81.5 / 0.0 | 3176/15120 | 6/6 |
| 56 · Penumbra | Pocket alleys | 5 / 6 | S | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe | 59.2 / 0.0 | 1063/4320 | 6/6 |
| 57 · Red Horizon | Hook passage | 5 / 7 | NW | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 89.8 / 0.0 | 3169/15120 | 6/6 |
| 58 · Totality | Island blocks | 5 / 7 | NW | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 83.3 / 0.0 | 4061/15120 | 6/6 |
| 59 · Final Beacon | Dogleg | 5 / 6 | S | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe | 60.1 / 0.0 | 950/4320 | 6/6 |
| 60 · Lights Out | Outer circuit | 5 / 7 | S | Sentinel, Watchman, Beacon, Floodlight, Twins, Strobe, Needle | 90.4 / 0.0 | 3013/15120 | 6/6 |

*Estimated along the reference route with available light adjustments; different tilt and routes change survivability.

Foundations are not all equivalent. The player must decide which lights to leave behind and which foundation to leave empty. Drag placed lights back to the inventory to revise the setup.

## Needle directional study

The Needle is an additional option on 28 stages. All original towers and the placement quota are retained. The beam is a locked 14° cone with 470 base reach and 55 base HP/s; bearing is selected from 24 possibilities for each map. The table compares best full-rate health **with the Needle installed on each distinct foundation**, optimizing the other required lights, on the normal reference route. The Needle may also be omitted.

| Stage | Locked bearing (clockwise from east) | Best HP across Needle foundations |
|---|---:|---:|
| 06 · Mooring | 105° | 1.5–100.0 |
| 08 · Slipway | 345° | 0.1–100.0 |
| 10 · Outer Gate | 270° | 0.0–100.0 |
| 12 · Glass Hook | 165° | 0.0–99.8 |
| 15 · East Cut | 15° | 0.0–100.0 |
| 17 · Sandbar | 15° | 0.0–100.0 |
| 19 · Whitecaps | 180° | 0.0–97.2 |
| 21 · Lantern Row | 0° | 0.0–100.0 |
| 24 · Drift Net | 330° | 0.0–100.0 |
| 26 · Black Buoy | 195° | 0.0–95.6 |
| 28 · Chain Ferry | 15° | 0.0–100.0 |
| 30 · Keyhole | 210° | 0.0–100.0 |
| 32 · Rain Shadow | 165° | 0.0–100.0 |
| 33 · Spindrift | 180° | 0.0–90.3 |
| 35 · Storm Eye | 0° | 0.0–100.0 |
| 37 · Broken Mast | 165° | 0.0–100.0 |
| 39 · Wind Shear | 105° | 0.0–100.0 |
| 41 · Moon Pool | 180° | 0.0–86.9 |
| 43 · Dead Calm | 255° | 0.0–96.3 |
| 45 · Dark Mirror | 195° | 0.0–100.0 |
| 47 · Ink Trail | 255° | 0.0–100.0 |
| 49 · Last Ferry | 345° | 0.0–96.5 |
| 52 · Corona | 195° | 0.0–91.8 |
| 53 · Diamond Ring | 240° | 0.0–96.6 |
| 55 · False Dawn | 165° | 0.0–81.5 |
| 57 · Red Horizon | 255° | 0.0–89.8 |
| 58 · Totality | 165° | 0.0–83.3 |
| 60 · Lights Out | 255° | 0.0–90.4 |

## Connected metal maze refinement

Compared 780 candidate wall arrangements. 60 of 60 maps gained additional connected corners and more continuous right-angle structures. Original reference routes, foundation positions, lighthouse types and locked bearings were preserved; candidate walls were kept out of foundations and all cells remain connected. Every final map has been replayed in the same 120 Hz simulation.
