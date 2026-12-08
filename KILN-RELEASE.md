# Worst Map 1.3.58-kiln.4

Import the ZIP as a Greeneye client mod and enable it in an isolated Kiln profile. Use one copy of Worst Map. The client must match Enshrouded 27093864 and a compatible Kiln runtime (qualification targets 0.2.0-dev.32.20 and dev.32.22) with its built-in Greeneye API 2 host. The archive contains the client mod and its data. Profile activation is sufficient for a normal launch.

## Short retest

1. Start the test profile normally, without a launch option. In `kiln/logs/kiln.log`, confirm both “Worst Map staged” and “Worst Map active”. Use a disposable offline world.
2. Open the Map Key with keyboard and mouse, collapse and reopen it, confirm native chest and lore markers appear, toggle a filter, then use Find to highlight a pin. Pan and zoom across a road junction as tiles load. Close and reopen the map, then move and rotate with the terrain minimap visible.
3. Enter a Hollow Hall and check that the HUD draws the nearby floor as you walk and rotate. Change floors in an Ancient Vault and check the floor counter. At an Ancient Spire arrival floor, confirm the HUD shows overworld terrain. Open the full-screen map inside, then leave the dungeon and check the HUD returns to terrain.
4. Leave and re-enter the world, then exit normally with the minimap visible. Record any missing tiles, hang or crash and keep the Kiln and game logs with the ZIP hash.

## Known limitations

Controller access to the Map Key is limited. Keyboard and mouse are the fallback when the controller hook is unavailable. Safe retirement with GPU work pending or the GPU clock unavailable remains unverified in gameplay. Tile work waits for a valid clock. The historical menuHeader crash remains unexplained. The HUD uses plain 2D floor plans for the 20 sites in the packaged data. Full-screen dungeon maps, detailed dungeon textures and live dungeon hazards remain disabled.

Trace collection is optional. For a diagnostic run, place an empty `teardown-trace.enable` file next to the active mod’s `mod.json` before launch. The mod writes its bounded `worst-map-teardown-<PID>-<tick>.bin` there. Remove the marker to disable collection on the next launch. A trace-file failure is logged and activation continues. Decode a collected trace with `python tests/read_teardown_trace.py <trace.bin>` in the source checkout.
