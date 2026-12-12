# Worst Map 1.3.68-kiln.1

Import the ZIP as a Greeneye client mod and enable it in an isolated Kiln profile. Use one copy of Worst Map. The client must match Enshrouded 27234833 and a compatible Kiln runtime (target runtime 0.2.0-dev.32.31) with its built-in Greeneye API 2 host. The archive contains the client mod and its data. Profile activation is sufficient for a normal launch.

Startup now checks the loaded client’s PE metadata, marker sites and native bindings without hashing the executable on disk. Build 27234833 moved the reviewed marker and map locations. Gameplay on this build is pending.

This candidate incorporates upstream through 1.3.68. It adds the optional HD Map, respects Deshrouded’s map slider, adds camera-facing player arrows and a level-number toggle, fixes road and water flicker, and clears stale hovered markers used by Embervale Teleport.

Earlier upstream changes include 1.3.63 and 1.3.64. It fixes stability issues in Map Desk, dungeon rendering, shared pins and logging. When Kiln loads a versioned Library copy, the mod keeps player settings and map progress in the game’s greeneye folder and imports saves from earlier Library copies.

In-game testing on Proton confirmed that both the full-screen dungeon map and the 3D dungeon view work in v1.3.62-kiln.1.

## Short retest

1. Start the test profile normally, without a launch option. In `kiln/logs/kiln.log`, confirm both “Worst Map staged” and “Worst Map active”. Use a disposable offline world.
2. Open the Map Key with keyboard and mouse, collapse and reopen it, confirm native chest and lore markers appear, toggle a filter, then use Find to highlight a pin. Pan and zoom across a road junction as tiles load. Close and reopen the map, then move and rotate with the terrain minimap visible.
3. Enter a Hollow Hall and check that the HUD draws the nearby floor as you walk and rotate. Enter and leave a newly mapped cave to check the transition from overworld terrain to its floor plan and back. Change floors in an Ancient Vault and check the floor counter. At an Ancient Spire arrival floor, confirm the HUD shows overworld terrain. Open the full-screen map inside, switch floors and verify the detailed texture and player marker. Select 3D, rotate the view, return to the floor plan and switch to the overworld map. Leave the dungeon and check that the HUD returns to terrain.
4. Leave and re-enter the world, then exit normally with the minimap visible. Record any missing tiles, hang or crash and keep the Kiln and game logs with the ZIP hash.

## Known limitations

Controller access to the Map Key is limited. Keyboard and mouse are the fallback when the controller hook is unavailable. Safe retirement with GPU work pending or the GPU clock unavailable remains unverified in gameplay. Tile work waits for a valid clock. The historical menuHeader crash remains unexplained.

Trace collection is optional. For a diagnostic run, place an empty `teardown-trace.enable` file next to the active mod’s `mod.json` before launch. The mod writes its bounded `worst-map-teardown-<PID>-<tick>.bin` there. Remove the marker to disable collection on the next launch. A trace-file failure is logged and activation continues. Decode a collected trace with `python tests/read_teardown_trace.py <trace.bin>` in the source checkout.
