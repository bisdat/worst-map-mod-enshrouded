# Worst Map Roads · 1.4.0-beta.3 candidate

In Kiln’s client settings for **Worst Map Roads**, **Show Roads** starts on and **Show Shroud Roots** starts off. Each switch applies live to both map screens. Purple diamonds identify achievement-tracked roots with known positions, including those inside Elixir Wells. They also mark roots your character has already cleared. Gold obelisk symbols mark the 13 achievement-tracked Ancient Obelisks, including ones already read. **Show Ancient Obelisks** starts off and applies live on both map screens. All three layers follow **Above Fog**. On first use, the diamonds appear after Kiln finishes indexing the local game data.

For a client check, open the map near a known root, enable the root layer, and switch roads off. Pan and zoom on both map screens, then switch roots off and confirm the purple diamonds disappear.

## Previous beta

Import the [Roads beta.1 release ZIP](https://github.com/bisdat/worst-map-mod-enshrouded/releases/tag/roads-v1.4.0-beta.1) into a Kiln client profile. The tile upload fix shipped in dev.32.28. The owner tested the alpha.7 candidate of the same roads implementation and confirmed visible, stable roads on the menu map tab on Bazzite/Proton with dev.32.29. [Gameplay results](https://github.com/frostdev-ops/kiln/issues/184#issuecomment-7501553662) Launch normally and enter a world. Open M or the menu map tab. The default draws roads under exploration fog. In Kiln's client settings for Worst Map Roads, toggle **Above Fog** to compare the same road across an exploration boundary. The setting applies on the client tick. The layer registers no input or markers.

Alpha.6 loaded during the Proton playtest and Embervale targeted (3172.7, 2800.0), but no roads were visible. Alpha.7 tests the public service at load and retries once per second on client ticks until it can register. When the map opens, closes, or stays open five seconds, kiln.log records callback and tile totals, clip availability, last supplied tile coverage and Kiln's upload count. Totals span both screens. For diagnosis keep each map open at the junction for ten seconds and compare Below Fog and Above Fog.

## Reference junction

At **X 3177 m, Z 2801 m** the western approach bends into a three-way junction. Follow the northeast arm as it turns north, or the nearly straight south arm. The icon below is a 128 m wide, north-up crop centred on that coordinate, drawn from roads.bin. At the finest detail level the junction lies in column 4, north row 11, near pixel (246,159). The same tile's east edge is X 3200.

![North-up road junction crop](mod-icon.png)

Compare against the Roads row in the Greeneye maintenance fork at the same zoom and coordinates in a separate run. Open both map screens without holding Shift. Pan the junction across each edge of the visible map and zoom from overview to close-up. Check its alignment with terrain, continuity across tile seams, and clipping against the map UI. Compare both fog placements at the same exploration frontier and restore Below Fog. Try a stock pin, its context menu, mouse drag and controller pan. With Embervale Teleport enabled, hold RS over road ground and check the usual targeting, teleport and map close. Return to menu and enter another world. Reload the mod and, if possible, rebuild the renderer via graphics settings. Roads should refill once with no old-world tiles or duplicate layer. Repeat on Proton and Windows 11.

## Implementation and provenance

Base 72d18af62becab18f6760651b7b9f18a8ca38557 (feature/kiln-native-port). Branch feature/kiln-roads-184. The managed project adapts the client manifest settings, Mod.OnLoad and client config pattern from the dev.32.12 NativeMarkerTrial. The marker publisher, catalogue and input code were omitted. The trial patch and packaged DLL are external review inputs. The trial's December 3 gameplay traces record API 0.2.41 standalone map open/close and ground clicks with Embervale 0.1.7 loaded. They establish managed client entry and screen events. The direct M map and Windows 11 remain open gameplay checks.

The native base and Greeneye maintenance commit 33020d64c7d3c5550b3a8b5de6f0b265d350bd69 use identical road data (SHA-256 b0980dac2409f46c9ea1cf2b75b94f8c089a566a2659dcafa08696ef747a48f3). RDS1 contains 5120 × 5120 two-metre cells, 381908 occupied. World X grows east and Z north over [0,10240] m. Each tile uses 256² pixels at 10, 5 or 2.5 m per pixel. The raster preserves Greeneye's inclusive footprint, Halls mask, warm sand RGB and coverage-based alpha. Kiln receives straight RGBA with north in row zero and performs projection and clipping.

A draw can start one CPU paint job. All repeated requests coalesce while that slot is occupied. The next client tick with a finished job supplies its frame generation. A new observed generation drops old results, and Kiln rejects stale supplies if it reset between callbacks. Unload detaches tick and disposes the layer. A finishing CPU job has only its private result and read-only road grid. Deferred pauses requests for 250 ms, then the next visible Missing request can try again. Kiln's tile state is authoritative after acceptance.

## Rebuild and checks

Use .NET 10 inside kiln-build with an offline NuGet source containing the official Kiln.Api and Kiln.Sdk 0.2.0-dev.32.25 packages. Run from the checkout root.

```sh
dotnet build managed/Roads -c Release -t:KilnPack
dotnet run --project tests/roads -c Release
```

Release source 4b3217720fc62a3e5907b076a4e098fb0d6c60f9. The SDK packages were verified against the published SHA256SUMS before use. Signatures were checked against the package XML and the tagged map service contract. [Official assets and checksums](https://github.com/frostdev-ops/kiln/releases/tag/v0.2.0-dev.32.25) · [Map layer lifecycle](https://github.com/frostdev-ops/kiln/blob/4b3217720fc62a3e5907b076a4e098fb0d6c60f9/docs/kiln/services/map.md#map-layers-mapaddlayer-kiln184)

| File | SHA-256 |
| --- | --- |
| SHA256SUMS | 6bd7fef68ae80380fb34b4adc46351b1b1ec2dd647e773cbb708e93ca9ef7ae1 |
| Kiln.Sdk.0.2.0-dev.32.25.nupkg | 329b4e2cbdd3f344f9bbb9567636e403b0d37730912c28a4c7cf105b1bbc841d |
| Kiln.Api.0.2.0-dev.32.25.nupkg | e28a13116e6f429e21c1019bc0a22d15348fbe4ff114f035bad905e34e80eb61 |
