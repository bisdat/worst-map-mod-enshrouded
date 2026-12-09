# Worst Map feasibility review · Kiln dev.32.12

**Decision for independent review, 3 December 2026.** Trial dynamic, client-local Kiln markers for the static point catalogue. They remove Worst Map’s private rendering and viewport hooks for that job. Two conditions determine whether the trial can proceed to a candidate. A Kiln marker changes what counts as ground for Embervale Teleport 0.1.7. Also, replacing marker types in a full viewport can leave the wrong icon at a new resource. Either can matter more to a player than the 128-marker limit. The API can support a resource browser with selective detail. Full legacy map parity is a different, substantially larger undertaking.

## Revisions and evidence

| Verified item | Result |
|---|---|
| Worst Map worktree | `feature/kiln-native-port`, clean at review start, alpha.5 commit `72d18af62becab18f6760651b7b9f18a8ca38557`; legacy baseline `0726c5a98d9cb3036b09de7a60bc62775161f6bf`. No AGENTS.md found in the worktree or its ancestor directories. |
| Official source and installation | Clean local Kiln source at `602437bfcb3433317e3bafeab347aeb8ac5bb027`. Installed kiln.log reports `0.2.0-dev.32.12+20261203.602437b`, Mod API `0.2.40`. Steam app 1203620 manifest build `27063612`. SHA-256 of installed enshrouded.exe and boot.json agree on `20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d`. |
| Recomputed SDK fingerprint | `0275a7598797d616727120eddb11ab3f1ffffcb1373f20a65ee08d2c6692a80e`. In kiln-build, downloaded official release API and SDK NuGets, hashed both, matched SHA256SUMS, then hashed canonical sorted compact JSON of schema, version, release_target and official_assets_sha256 per native/prepare_sdk.py. API `af3dbf40c8cf8a29b4218a378a2ee6cb48c7c962b4f8db9f25c834c08954f939`; SDK `ce2033285542d07648d112f1145fb4695c779c7903f7a785a827179bf8bbb46d`. Alpha.5’s separate dev.32.10 identity stays in native/baseline.json. |
| Installed runtime evidence | Local kiln/state/capabilities.json independently reports available for `markers.map`, `markers.map_text`, `markers.map_color`, `map.view.clip` and `map.hover`. The log reports the verified 43-type catalogue (37 usable), SHA-256 `a9d9390934bd614784fa9f82b2bed4eba6a9bad08cb78f262deb5810fda7cac9`. This answers the tooltip capability question on this client. A screenshot of a Worst Map name remains a gameplay check. |
| Automated checks this review | Existing Fedora kiln-build Distrobox. Ran pinned native/services/markers/tests/run.sh with isolated output. Store 13, catalogue 5, surfaces 23 and map hits 15 cases passed, alongside ABI, link and other host fixtures. Personal-pin signature subtest skipped without a server PE. Rechecked alpha.5 clip sites against the installed PE, reran the stock-KFC five-placement checker, read the stock icon registry and counted catalogue initializers. Host fakes test contracts, not game UI layout. |
| Gameplay evidence | User reports alpha.1 loaded with unwanted gold markers; alpha.2 brought frame handling and diagnostics; alpha.3 exposed missing/zero clip geometry; alpha.4’s cyan indicator and Shift magenta probe followed pan/zoom; alpha.5 displayed real markers with unsatisfactory visibility/presentation. Alpha.4’s recorded session supports projection on Proton at 2560×1440. The user’s alpha.5 observation supersedes the older document’s pending status. Embervale 0.1.7 has separate user gameplay acceptance. No combined or new candidate gameplay was performed. |

[Official release](https://github.com/frostdev-ops/kiln/releases/tag/v0.2.0-dev.32.12) · [Pinned marker service](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/docs/kiln/services/markers.md) · [Pinned map service](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/docs/kiln/services/map.md) · [Prior audit](KILN-PORT-AUDIT.md) · [Alpha.5 evidence](KILN-AUTOMATIC.md)

The five historical rollback ZIPs were found in local Trash. Byte-identical copies were preserved outside the worktree in the existing kiln-builds/worst-map/dev.32.10/rollback directory. The alpha.5 ZIP SHA-256 is `49890f5d25401a5c846100604775407d9a2c1ebfc0361a9d2bba4cda1145c8b5`.

## What the catalogue counts mean

The legacy generated resource table has **64,385 point records, 49,654 distinct integer X/Z pairs, 261 selectable row types and 229 types with point records**. Count identities even if two resources share a position. Separate systems supply chest spawns, terrain layers and the game’s own markers. Adding all their records would double-count objects and mix geometry with locations. Alpha.5 packages a live eligibility rule for four POI types. It does not publish the 64,385 legacy points.

| Legacy Map Key category | Subcategories in resource table | Point records |
|---|---:|---:|
| Quests (lore) | 1 | 574 |
| Shroud (return beacons) | 1 | 282 |
| World (water, bosses, gear, collectibles, summons, cosmetics) | 8 | 760 |
| Mining | 21 | 7,452 |
| Materials, including pearl clams | 13 | 2,154 |
| Plants, including night and later additions | 42 | 15,645 |
| Bait | 7 | 9,208 |
| Trees | 18 | 0 (area layer) |
| Creatures | 136 | 28,310 |
| Ground, roads and surface water | 14 | 0 (area/line layers) |

The appendix gives the count for every subtype. The separate chest table contains **3,207 spawns**. Gold ordinary/sarcophagus/locked counts are 338/83/27 (448). Silver counts are 875/53/104 (1,032). Wood counts are 1,101/354/107 (1,562). There are 66 end-room rewards and 99 clams, the latter already represented by Pearl in Materials. The 908 knowledge records, 138 static-item records and 93 sanctum knowledge spots are auxiliary identity/loot/visit data. Forests also have 2,120 shape rectangles and 16 labels. Region and level maps carry 8 regions and 26 level areas. These layers, separate Hollow Hall maps and saved/discovered markers have different lifetimes and units of count. [Resource definitions](../src/ore_deposits.h) · [Chests](../src/chest_spawns.h) · [Sanctums](../src/sanctum_spots.h) · [Coverage format](../src/ground_areas.inl)

An independent stock-scene traversal counted 999 placements of templates with MapMarker in the largest world scene across its global and regular chunks. That count measures authored placements, not simultaneously occupied native rows. Of these, 14 obelisks, 63 flame shrines, 37 farms and 21 mines appear in the global chunk. Alpha.5 admits the first two types and exactly three farms (Verdant Pasture, goat farm, Sunsimmer) and two mines (quarry, Wetlands ore deposit): **82 candidate placements**, with the actual count world/character dependent. It requires explicit Hidden, overworld context, a valid transform and no equivalent visible marker or rumor/quest surrogate. A static catalogue cannot infer discovery from a coordinate; dev.32.12’s mouse hover reads one selected game marker, not the replicated hidden list. [Eligibility](../native/snapshot.h) · [Placement evidence and coordinates](KILN-AUTOMATIC.md)

The legacy Map Key has per-type and whole-category enables, show/hide all, regions, completed and custom-pin filters, a Find interaction and saved choices. Resource icons use per-row game texture GUIDs, usually drawn white to retain texture colours, a dark backing at larger sizes, grey in hybrid fog or when done, with checks/rings for selected states. At zoom the renderer clamps size to 12–22 UI units, thins dense rows by screen cell, prioritises near the player under load and gives sparse or knowledge rows separate passes. Forests and ground are coloured coverage; roads and water have separate geometry. The legacy adds two zoom-out steps. The legacy defaults document Shift+F for Find and Shift+Alt for minimap manipulation. A blanket Shift-only resource hold is absent from the legacy drawing gate. Alpha.4 did prove a Shift-held diagnostic, and alpha.5 normally draws eligible POIs on an idle map without Shift. Treat Shift-held resources as the explicit interaction requirement for the next trial. [Legacy controls](../README.md) · [Drawing and filtering](../src/map_key_panel.cpp#L8351)

The resource coordinates are metres, fields ordered ore, X, Z, topY, amount. Construct WorldPosition(X, topY, Z). Alpha’s replicated transform uses signed 32.32 XYZ; scene placement fields use 16.16. Screen X increases east and screen Y increases south while world Z increases north. Use Kiln’s projection in client pixels, without a second depth inversion. Kiln’s projected ground has Y=0; retain catalogue height separately. The alpha.4 game cursor returned (0,10240) in a recorded disagreement. A map-centred query has no need for that cursor.

## Native marker contracts and costs

Use an ordinary standalone client Kiln mod with one real owner. Official managed services provide the shortest route to Keys, Map and Markers; a native DLL is not an architectural requirement for a Kiln-only mod. `Markers.Set(MarkerSpec)`, `Remove(id)`, `Clear()` are thread-safe and scoped to the caller. Set `Surfaces = MarkerSurface.Map` explicitly (default includes Compass), `MaxDistance = 0`, `Follow = null`, and use category/placement keys of 1–64 supported ASCII characters. Equal sets have Affected=0. Keys and events are owner-isolated; markers expire at client world stop and mod unload. Cache definitions independently of any registration. Read `Markers.Icons.IsReady`, subscribe to `Markers.CatalogChanged`, use `All`/ `Resolve` and verify icon suitability. Resolve canonical type keys for ambiguous aliases. Six fast-travel types cannot be published. Missing capability throws KilnUnavailableException; readiness, capacity and absence have explicit result reasons. [Spec and types](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Markers/Types.cs) · [Native ABI](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/core/abi/services/kiln_markers.h)

**Capacity.** Each step the game takes its rows first. Mod room is bounded by 1,024 minus that occupancy. The official 833-stock example leaves 191 slots for all mods. With 970 stock rows, at most 54 mod rows fit. There is no 128-row aggregate rendering ceiling on this release. A single mod still has 128 local definitions; the client holds at most 512 local plus 512 received. Admission sorts by descending Priority, camera distance, local before received, publisher namespace/generation and key. Stock priority always wins. Start at neutral priority, avoid continuous priority escalation against other mods. Internal fairness governs our chosen 128; Kiln may still exclude our rarer categories under cross-mod pressure. `Markers.Changed` reports accepted value mutations; `Markers.VisibilityChanged` reports initial/changed/final admission per surface, including MapCapacity. Ready can hold with the map closed, behind fog or filtered; it cannot count visible pixels. Leave capacity-denied records registered while still wanted; Kiln retries admission as room changes. [Admission and slot ordering](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/select.cpp) · [Map list writer](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/map_list.cpp)

**Publication.** Limit 64 mutations per publisher and 256 globally between client steps. Empty-to-128 needs at least two budgets; turning over all 128 using Remove+Set needs at least four. Clear of a nonempty owner consumes **one** pending change and removes all its rows atomically in the store; it can still return Full. The next Post updates the native presentation (nominally 60 Hz). Kiln itself rewrites retained rows after game list rebuilds and avoids copying an unchanged hit list. The mod should never republish static rows per render frame. Use a single client-step writer, keep confirmed published state separate from desired state, perform bounded diffs with removals first, reserve one local change for release, retry Full next step, and discard obsolete queued work before every operation. A shared global budget can still delay cleanup. Use owner Clear on release/closure only if populated, reconcile until accepted or the world ends, and cancel an incomplete fill immediately. Do not clear on pan. Keep text stable (128 UTF-8 bytes, one line); intern/reuse category or catalogue names. The process has 4 MiB marker text and 256 KiB new text per publisher for the process lifetime. Generating coordinate strings per pan risks exhaustion. [Store and clear accounting](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/store.cpp#L319) · [Surface refresh](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/surfaces.cpp)

## Viewport selection and stability

Read Map.IsOpen, Map.State (Screen, Handle, Closing, ZoomStep/ZoomStepCount, CanZoom), Map.View (Screen, Frame, AgeMilliseconds, WorldRect, Visible, HasVisibleFrame, ClientSize, Center, Zoom, PixelsPerMetre, WorldToScreen, ScreenToWorld/TryScreenToWorld) and Client.ClientWorldSession. Require a fresh, finite projection for the same screen generation and world. ScreenToWorld maps the clipped rectangle corners into world bounds. Intersect **WorldRect ∩ client window ∩ Visible** in pixels first and use that intersection’s midpoint for selection. Without a real clip, Visible falls back to the whole world rectangle and MapView.Center can be nowhere near the viewed ground. The intersection with the window gives a useful approximate viewport for native pins, even on the direct map with a zero-sized centering frame. It does not establish safe foreground occlusion for a hand-drawn overlay. Skip empty/stale frames. Restart on screen generation change; qualify standalone and menu-tab views separately. [MapView implementation](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Map/MapView.cs) · [State capture](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Map/MapRuntime.cs)

1. Index the immutable original records once in world-space cells. Keep type, source-table identity/ordinal, label and height, including colocated records. Maintain an enabled-type bitset. In the prototype query the viewport first; optionally prefetch one screen-cell margin into a local buffer, admitting offscreen records only after visible ones. An indexed scan with reusable buckets avoids a 64k allocation/sort on every pan.
2. Across enabled nonempty categories allocate a first representative each, then round-robin subtypes within category and refill unused allocations. Prefer separated screen cells, then distance to the viewed centre, then stable catalogue key. Use world-anchored grid cells sized by zoom and keep eligible incumbents within a modest hysteresis band. If more subtypes than slots qualify, expose selected/eligible counts per category; selection of a single subtype gives it the whole budget. A dense category must never exhaust the quota before all eligible categories have had a turn. Capacity imposed by other publishers remains observable separately.
3. Update immediately on open/hold, release, category, close or session edges. For motion try a 100 ms coalescing interval or a fraction-of-cell displacement; force a final refresh on settling and on zoom-step change. These are trial parameters. Use the last confirmed keys and icon types for diffing. Bound work per tick, reuse heap/storage for candidates, and compare CPU time, allocations, peak queued changes and churn in an idle and panning trace. Selection and publication latency have not been measured in gameplay.
4. Zoom-dependent spacing is useful even at close views. A synthetic 512 m square centred at Sunsimmer in the unfiltered resource table already contains 375 points (169 creatures, 129 plants, 77 others). A 1,024 m square contains 1,332. Those are catalogue counts before legacy exclusions or native filters. At wider views, selection or explicit category narrowing is unavoidable. Clusters could communicate hidden density but represent an aggregate instead of an actual resource and add ambiguous hit targets. Defer clustering pending measured usability.

## Icon and tooltip proposal

The following registry facts come from decoding stock MapMarkerRegistryResource and its UI textures on this PE. **Every proposed type has showAboveFogOfWar=true and scaleWithZoom=true.** “Zoom” gives the raw game minimizeAboveZoomStep / hideAboveZoomStep values. The public Map.State zoom steps are ordered by scale; verify visible transitions in game before equating the two indices. “Filter” is the game sorting category, shared with other markers of that type. A player’s native filter may hide admitted points. Worst Map’s enabled types would be a separate selection stage.

| Worst Map group | Original display | Proposed native alias | Colour | Tooltip | Zoom | Filter | Loss |
|---|---|---|---|---|---|---|---|
| Mining | Per-ore item art, original hues | icon_ore | Gold | Catalogue name | 3/10 | CustomMarker | 21 ore silhouettes collapse |
| Materials | Material/item textures | icon_loot | Grey | Catalogue name | 3/10 | CustomMarker | Subtypes need hover |
| Plants | Plant-specific art | icon_plants | Green | Catalogue name | 3/10 | CustomMarker | Species and night variants share art |
| Bait | Insect/bait textures | icon_fish | Pink | Catalogue name | 3/10 | CustomMarker | Fish denotes use, not the bait species |
| Creatures | Creature-specific art | icon_wildlife | Lavender | Catalogue name | 3/10 | CustomMarker | Species/activity distinctions lost |
| Lore, return beacons | Note art/amber emphasis, beacon symbol | icon_goal | White / purple | Catalogue name | 3/10 | CustomMarker | No knowledge ring or native beacon action |
| Bosses and summons | Named enemy art/amber emphasis | icon_combat | Pink / purple | Catalogue name | 3/10 | CustomMarker | No defeated/respawn indicator |
| Water well/barrel | Original water symbols | icon_water | Teal | Catalogue name | 3/10 | CustomMarker | Shared silhouette |
| Gear, collectibles, cosmetics | Individual loot art | icon_loot | Gold / lavender / pink | Catalogue name | 3/10 | CustomMarker | Shares icon with materials |
| Chests, end spoils, clams | Chest variants, locked/looted marks, pearl art | icon_chest / icon_loot (clam) | Gold / white / grey / teal | Catalogue name | 3/10 | CustomMarker | No lock, loot check or wood colour parity |
| Obelisk / flame shrine | Alpha gold outlined square / filled round glyph #FFD348 | obelisk / flame_essence | Stock art | Catalogue name | 2/10 or 3/10 | FlameRelated | No hidden-only eligibility from marker API |
| Selected farms / mines | Alpha green square #79DB69 / rounded blue bar #85CFFF | farm / mine | Stock art | Catalogue name | 10/2 or 2/10 | Locations | Farm can vanish earlier; duplicate-stock risk |
| Forests, ground, roads, surface water | Coloured areas, strips, water texture | No faithful point icon | Original area colours | — | — | — | A pin cannot express an extent; defer |
| Stock quests, travel, rumors, discovered POIs | Stock icons and state-dependent substitutions | Leave game-owned | Stock | Stock | By type | By type | Six travel icon types refused for mod rows; no stock unlock |

The pin base colours are white #E7E7E7, green #8EAF7F, pink #F2C4C4, lavender #C6CAF5, gold #9A732B, purple #6E4B86, teal #4B8683 and grey #57575B. Use these exact RGB values at full alpha. Kiln chooses nearest in CIELAB, ignores alpha for pin choice and leaves other icon types in stock colours. Eight colours plus shape can distinguish broad categories, not hundreds of individual resource types at a glance. Use actual catalogue names with MarkerMapLabel.NativeTooltip; without markers.map_text select None and disclose stock-only labels. tower_locked keeps its own title and playerwatersource ignores custom text, which motivated icon_water above. Mouse hover is supported on the installed build; controller delivery of a name at centre is unverified. [Marker service](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/docs/kiln/services/markers.md) · [Catalogue fields](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/catalog.h)

## Native icon caching

The game caches icon type by **native list slot** on an open map. A new icon at an existing key, a different key occupying the slot, or a changed set of categories/admitted publishers with unchanged total native count can show the previous type. Position and native tooltip text advance on the next client Post. Colour updates on the same custom-pin type also advance; switching from a stock type to a pin may leave the old appearance/colour. A count change or use of the game's filter can rebuild the layout. Neither timing nor the number of stale slots has been measured in this world.

Kiln sorts admitted rows by source, owner, generation and key for writing, independently of admission priority or camera movement. Stable catalogue IDs protect unchanged identity; insertions earlier in lexical order can still shift later slots. Fixed keys per icon family reduce churn if family counts and the admitted prefix stay stable. A fixed slot key then identifies a display slot, so retain its catalogue identity separately. Both strategies can be defeated by native occupancy or other mods. For a control, publish one pin type and vary its colour/text; this avoids cross-type reuse within our rows and tests whether shape diversity is worth the risk. There is no public layout-invalidation method in the pinned map/marker interfaces. Do not induce a count change or operate the user’s filters to repair it. The smallest upstream fix would make Kiln invalidate only slots whose admitted icon type changed, coalesced once per step, with coverage for same-count swaps across owners. [Selection order](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/native/services/markers/select.cpp#L83) · [Cache and colour contract](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/docs/kiln/services/markers.md#the-map-tooltip-nativetooltip)

## Held input and Embervale Teleport

**Keyboard.** Read the actual modifier passively via UiDraw.HeldMods during a UI frame (native counterpart key_mods); focus loss clears it. Record only a view/session-tagged held intent, and write markers on client steps. Register distinct action IDs in Kiln > Keys for keyboard and controller, with Consume=false (the API default is true), no activating callback, Shift as the keyboard default and controller unbound. Read each binding’s current Key on use. For Shift use the passive modifier bit only while the saved binding requests it; for ordinary keys use the registered held state, and for pad use fresh PadInput.Read/PadState.IsDown with the configured chord. Require a current map and ignore captured menus/text fields. On rebind, unbind, focus/device loss or closure drop old intent and require a fresh activation where an old press might leak through. Bare Shift is parseable as a default. **Keys Listening explicitly waits for a non-modifier on the keyboard**; the player can reselect Shift via Reset to default. Listening for another key or controller chord, immediate live changes and Unbound are supported. If recapturing bare Shift itself via Listening is mandatory, that specific interaction needs a Keys change. Wheel notches cannot represent a hold. No binding field or settings-to-Keys write-back belongs in Worst Map. [HeldMods](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Ui/UiLayout.cs#L433) · [Listening and dispatch](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Ui/UiEngine.cs#L965) · [Registration and profile](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Ui/KeyBindings.cs#L411)

**Controller.** The local Steam settings name map locator, filter, recenter and zoom actions; the keyboard entries include 1, 2 and C. The corresponding empty/Invalid entries for the other layout do not establish that a button is free. Native navigation uses pan axes, zoom and menu actions; Embervale’s accepted default is RS, rebindable, with B cancellation. A passive observer preserves navigation but a player assigning an overlapping control will still trigger its native action. Keep the controller unbound until the player chooses in Keys. Verify Listening, release, LS/RS terminology, trigger chords, Steam Input, unbinding, disconnect and reopen on the user’s controller. No native controller cursor is needed for viewport selection. Device-tagged native controller aim/hover would help only if a controller tooltip becomes a requirement. [Physical pad API](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Ui/PadInput.cs) · [Accepted controller path](https://github.com/bisdat/kiln-mods/blob/26096815382a77353f70fe9ef201ed0d374e57ea/EmbervaleTeleport/ControllerAim.cs)

**Practical coexistence, established by source.** The Embervale feature checkout’s mod directory matches tag embervale-teleport-v0.1.7 (commit 26096815382a77353f70fe9ef201ed0d374e57ea). Worst Map needs no mouse handler, map-menu registration, ownership listener, teleport request or dependency on Embervale.

| Interaction | Consequence |
|---|---|
| Shift+LMB on clear terrain | Embervale still receives its modifier and initiating press. Its own hold, projection, permission and landing checks apply. Worst Map can show resources concurrently. |
| Shift+LMB on/near an admitted Worst Map row | Kiln HitTest takes the nearest admitted Kiln point within 14 game UI units, projects it into the initiating view and returns owner, id, icon, position and source. MapClick.Position remains the projected ground point but Marker is set, Height is filled and OnGround is false. Embervale rejects that target. A non-consuming binding alone cannot solve this. HitTest uses the admitted row list without rechecking the game’s filter/fog pixels, so test visually suppressed icons too. Releasing Shift first cannot preserve a Shift+LMB mouse gesture. |
| Native game marker | click.View.GameMarker is the game’s own hover-card record. A native marker alone leaves click.OnGround true; Embervale can use its qualified native height hint. Kiln deduplicates anonymous hover rows by zero ID/name, icon and proximity within 0.5 m of a Kiln row. An anonymous stock marker at the same point can be indistinguishable. A superposed Worst Map hit can preempt ground classification. |
| Default right-click, marker creation and right-drag | Worst Map does not request or cancel these events. The game handles the native menu and placement, subject to its own selection of the icon underneath. A Kiln row is selectable/hoverable game UI, so native menu contents or ease of placing a pin on top require a live check. |
| Optional teleport menu | Embervale registers a Ground-scoped “Teleport here” provider and moves the native trigger to Shift+right-click. Plain right-click over a Kiln hit does not qualify for that ground entry; other installed providers can also influence routing. Preserve this configuration. |
| Controller teleport and close | Embervale projects the midpoint of the client/visible intersection and constructs a target with null Marker, independently of the mouse hit list. It deliberately omits native height hints on controller. A Worst Map pin at the reticle should therefore allow its normal ground selection, subject to binding conflicts and normal landing checks. On successful close or a tab/world change clear local markers, cancel stale work and invalidate the screen handle even if Shift remains held. |

[Kiln click construction and hit test](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Map/MapRuntime.cs#L194) · [Native hover identity](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/managed/services/Kiln.Map/MapGameMarker.cs) · [Embervale target rejection](https://github.com/bisdat/kiln-mods/blob/26096815382a77353f70fe9ef201ed0d374e57ea/EmbervaleTeleport/MapTarget.cs) · [Menu and mouse handling](https://github.com/bisdat/kiln-mods/blob/26096815382a77353f70fe9ef201ed0d374e57ea/EmbervaleTeleport/ClientGesture.cs)

## Architecture choices and requirement disposition

| Choice | Benefit | Remaining cost or gap | Recommendation |
|---|---|---|---|
| A · Dynamic native | Native map layering, icons, tooltip, projection, sessions and ownership; no Worst Map binary signatures for static resource points. | Admission budget, ground-hit obstruction, stale layouts, eight pin colours, limited icon shapes and per-type native rules. | First gameplay trial. Requires a product decision if mouse users must teleport directly onto visible resource pins. |
| B · Alpha.5 | Proven landmark alignment, draw-only glyphs have no hit targets; private replication observations distinguish genuinely hidden rows. | dev.32.10 boot/runtime/PE checks; seven replication anchors, checked program replicate_map_markers_for_ui at RVA 0x319680, descriptor/contract bb026310; 4,096-row bounded worker snapshot, Pre/Post and try-lock; demand for a Kiln overlay frame. Private vignette 0xC3B764, stats 0xC3BB09, locator 0xC3F9E0, filter 0xC3E52F, hints 0xC3E1C8, marker context 0xC3C198, fade branch 0xC3BCC9 and fade colour 0xC3BD3C. Exact original bytes, RVA, live register/layout and frame/session qualifications would need maintenance. Zero native frame, central fifth on both axes (about 4% of area before further cuts), full-glyph inset, fade/hover/popup and missing-observer suppression severely restrict coverage. | Preserve as evidence and rollback. Public projections replace the math for native pins; they do not supply a full foreground-safe clip or a stock hidden-marker feed. |
| C · Supported hybrid | Native points plus an optional input-transparent pixel layer for true area geometry, or a limited visual-only resource experiment where mouse ground access is essential. | Render frame e.Draw with MapView.WorldToScreen supports screen-space primitives. e.World suppresses draws over the map and WorldOverMenus uses the 3D camera. Pixel drawing alone supplies neither terrain-map layer ordering nor a reliable occlusion mask around native panels. Removing private observers would require accepting limited/suppressed coverage or qualifying an official layer. | Defer. Mixing two representations of a resource risks duplicate visuals and hit targets. Evaluate a narrow transparent overlay only if A fails a required interaction. |
| D · Upstream extension | A per-marker opt-out from Kiln MapRuntime.HitTest, retaining stock tooltip rendering, would allow existing Ground-scoped consumers to work without a dependency or Embervale edit. Separately, automatic per-slot icon invalidation would fix wrong-resource art for all publishers. | Hit-list opt-out is an SDK/store/hit-list addition; should preserve old defaults, distinguish native hover from managed ground, and document optional wire negotiation if extended to received rows. Slot invalidation needs per-build native layout evidence. Neither can promise changes to the game’s own menu selection unless separately qualified. | Smallest specific requests if the trial confirms gameplay impact; no upstream contact. |

Larger per-mod quotas increase shared pressure and do not fix these two defects. A batch replace could reduce intermediate frames and API calls, but would still need fairness and atomic admission semantics; ordinary diffing suffices for a trial. A visibility group could make repeated 128-row holds cheaper; one-cost Clear and staged fill already bound the expense. Accurate per-frame clip/overlay layer or a device-tagged controller cursor would benefit drawing or controller hover specifically. Additional native art/visibility options matter if tests show shared category symbols and labels are insufficient. [Render contract](https://github.com/frostdev-ops/kiln/blob/602437bfcb3433317e3bafeab347aeb8ac5bb027/docs/kiln/render.md) · [Private observer qualifications](../native/mod.cpp#L213) · [Replication and layout history](KILN-PHASE1.md)

| Requirement | Assessment on dev.32.12 |
|---|---|
| Standalone client, retain all static source data and type selections, project a viewport away from the player | **Supported.** No external mod, ASI or server registration required. |
| Represent all eligible static resources on demand, zoom-sensitive spacing, category fairness and stable locations | **Supported with limitations.** 128 published, fewer admitted under pressure, bounded mutation rate. All records can participate over time. Exact legacy size/cell/spread behaviour is outside native styling. |
| Faithful item-specific art, coloured areas, per-point size/opacity/checks, bespoke fog/pin modes on native rows | **Requires an upstream API extension** for faithful native presentation. Pixel overlays can approximate some features with the clipping limits above. A terrain reveal is a world/character change and is unsuitable as a display-mode substitute. |
| Legacy stock unlock, force all stock types visible, undo rumor substitution, hidden-only twins and discovery transitions | **Requires an upstream API extension** for equivalent supported map semantics. Static supplements are possible and may duplicate discovered POIs. Stock enumeration/visibility control is distinct from native mouse hover. |
| Find by name and move to a stock zoom step, filter one's own list, localise labels | **Supported.** Map.CenterOn(position, zoomStep, screen), local catalogue search and Kiln UI. Native click-to-travel semantics cannot be attached to a fake travel icon. |
| Two additional game zoom-out steps; custom stock filter panel and stock fog/marker policy | **Requires an upstream API extension** for the original native behaviours. Map.CenterOn exposes only the game’s available steps. |
| Shift hold, controller equivalent, unbind/live remap, map-only effect, clear on exit | **Supported with limitations.** Listening/Reset distinction for modifier-only keyboard shortcuts, shared native pad actions, and an occasional delayed Clear on Full. |
| Catalogue names on native mouse hover, hand-picked category colours, zoom and filter parity | **Supported with limitations.** Installed capability confirmed; mapping and visibility depend on type. Exact in-game legibility and controller-selected names are **Unverified**. |
| Preserve Embervale pad and clear-ground mouse activation | **Supported with limitations.** Independent runtime paths; combined gameplay still **Unverified**. Transparent mouse ground selection directly on admitted native mod pins **Requires an upstream API extension** for A with unchanged Embervale. |
| Minimap with terrain/compass/players/weather, Hollow Hall interiors, roads/water/forest/region shading, ore and chest world glow, player arrows, HD pool, texture/mesh or shader parity | **Unverified** as standalone supported reconstructions. Native marker publication cannot deliver these features. General HUD/render primitives exist; faithful data access, occlusion, assets and costs warrant separate investigations. |
| Looted/respawned chests, creature/boss knowledge, per-world persistence, synced marks and other players’ state | **Unverified** for legacy-equivalent behaviour. Static chest locations are supported; local session markers alone carry no knowledge, reset timer or peer protocol. Exact network parity and the original 15-language UI are outside the proven native-port baseline. |

## Smallest gameplay proof for separate approval

1. Use one disposable client-only Kiln test mod in an isolated profile, with two real catalogue categories, native tooltip names, distinct icon types, a stable single-icon control and no gameplay actions. Start with eight known points, including a remote-from-player view. Log session/screen, real-clip flag, enabled/eligible/selected/admitted counts, mutations/Full, worst selection time and old/new icon identities. Keep raw coordinates as shipped.
2. Confirm map/landmark alignment, named hover, categories visible across fog and both extremes of zoom, native filters, Shift release and clear after closure on both screen types. Force **natural** same-count turnover by panning between populated areas or switching enabled categories. Compare glyph against displayed name before moving again. A reproducible wrong-category icon blocks multi-icon selection.
3. Enable the unchanged accepted Embervale in the same profile. Compare Shift+LMB hold on clear ground, a stock pin and a Worst Map pin; plain/Shift right-click with the optional menu off/on; create a normal pin, pan and zoom. Repeat with the controller reticle directly over a pin. Change/unbind the hold in Keys during play and during a hold. Test map closure after teleport, loss of focus, rapid reopen and a different world. Record which interactions the user considers essential.
4. Only if the small trial passes, increase the **same owner** to 128 in dense areas, with other legitimate publishers present if available; repeat moderate panning/rapid release and inspect MapCapacity, per-category representation, visible flicker, stale text/art, cost and starvation. Require zero registered leftovers on deactivation after the next available budget, zero continued mutations on an idle held view and no coordinate or stock-marker changes. No clustering, new release or production implementation is implied.

**Next decision:** approve only the eight-point interaction trial. If on-resource mouse teleport is mandatory, A already has a demonstrated API-level conflict. In that case review the hit-test opt-out or a strictly visual supported prototype before spending effort on a full catalogue renderer.

## Appendix · Exact legacy resource point counts

Counts use kOreDeposits.ore → kOreCategory and enum names from this checkout, including later additions outside the original contiguous ranges. Zero records identify geometry layers whose source data are stored elsewhere. Different species sharing coordinates each retain their own record.

| Map Key category | Subcategory and number of records |
|---|---|
| Quests | LoreNote 574 |
| Shroud | ReturnBeacon 282 |
| World | WaterWell 55 · WaterBarrel 326 · Boss 30 · UniqueWeapon 40 · UniqueGear 16 · Collectible 133 · FellSummon 45 · Cosmetic 115 |
| Mining | Flint 424 · Salt 450 · Copper 747 · Clay 195 · Amber 329 · Tin 158 · Limestone 207 · FossilBone 34 · Sulfur 606 · Iron 1,398 · Lapis 409 · Coal 681 |
| Mining | Silver 289 · Amethyst 816 · Obsidian 45 · Gold 100 · Aquamarine 339 · MotherOfPearl 73 · RedMarble 19 · Diamond 74 · Celesthium 59 |
| Materials | FarmSoil 78 · FertilisedFarmSoil 2 · FlowerSoil 37 · Twigs 620 · Bones 237 · Tar 25 · ToxicSlime 29 · LuminousGrowth 377 · UnderwaterGrowth 135 · Ice 105 · GoldCoins 37 · ArchaicEssence 373 |
| Materials | Pearl 99 |
| Plants | Corn 73 · StJohnsWort 296 · Strawberry 282 · Beets 303 · Flax 268 · Chamomile 214 · Nettle 144 · Indigo 236 · Hazelnut 456 · Rooibos 586 · Pepper 258 · Sage 371 |
| Plants | Sugarcane 296 · Aloe 2,011 · Saffron 549 · DevilsClaw 513 · DesertFlower 991 · Wolfsbane 359 · Gentian 356 · Taro 428 · Ginger 102 · Shiitake 153 · Papyrus 134 · Algae 145 |
| Plants | Daylily 194 · Thyme 599 · Beans 45 · Pomegranate 40 · Cabbage 43 · Artichoke 39 · Gloomberry 441 · NightLily 601 · AurumLily 571 · PinkGentian 599 · BlackFlower 614 · PassionFlower 350 |
| Plants | GleamRoot 71 · Chanterelle 566 · RawRice 1 · BananaPlantain 458 · Date 292 · YuccaFruit 597 |
| Bait | Fireflies 3,460 · Grasshoppers 878 · DesertBugs 252 · Woodlice 2,038 · Frogs 714 · Maggots 1,036 · Moths 830 |
| Trees | SpringlandsTrees 0 · ResinTrees 0 · Hornbeam 0 · RevelwoodTrees 0 · GiantTrees 0 · HighlandsTrees 0 · DatePalms 0 · AlbaneveTrees 0 · Juniper 0 · MountainPine 0 · Birch 0 · Deadwood 0 |
| Trees | VeilwaterTrees 0 · Mangrove 0 · CoconutPalms 0 · LicualaPalms 0 · Bamboo 0 · CoffeeTrees 0 |
| Creatures | CreatureCapybara 186 · CreatureCommonGoat 110 · CreatureDuneArmadillo 97 · CreatureFaeDeer 107 · CreatureFlightlessRedtail 69 · CreatureFrizzyGoat 67 · CreatureHophare 124 · CreatureRoundBilledSailer 129 · CreatureYak 68 · CreatureBat 105 · CreatureBoar 173 · CreatureCrab 239 |
| Creatures | CreatureCrocodile 213 · CreatureCyclops 7 · CreatureDraconianVulture 79 · CreatureElectricBat 74 · CreatureExplosiveWillOTheWisp 74 · CreatureFlamingScorpion 72 · CreatureFrozenWillOTheWisp 60 · CreatureFungalFriend 71 · CreatureRat 139 · CreatureRaven 45 · CreatureSabertooth 143 · CreatureSnowSabertooth 48 |
| Creatures | CreatureSpider 73 · CreatureSpiderMama 36 · CreatureSpittingSpider 66 · CreatureStinger 34 · CreatureSummitBat 34 · CreatureSummitSpider 44 · CreatureSummitSpiderMama 27 · CreatureSummitSpittingSpider 35 · CreatureVenomousScorpion 77 · CreatureVenomousStinger 103 · CreatureViciousVine 95 · CreatureWaspSwarm 157 |
| Creatures | CreatureWhitewingVulture 80 · CreatureWolf 199 · CreatureArmoredFellThunderbrute 7 · CreatureFellBanshee 323 · CreatureFellBlackKnight 5 · CreatureFellBoar 55 · CreatureFellCommander 236 · CreatureFellCrab 23 · CreatureFellCrimsonCritterQueen 1 · CreatureFellCritter 484 · CreatureFellCritterHatchling 198 · CreatureFellCrusader 103 |
| Creatures | CreatureFellCyclops 3 · CreatureFellDefenderI 2,667 · CreatureFellDefenderIi 2,667 · CreatureFellExplodingCritter 191 · CreatureFellFlyingCritter 312 · CreatureFellFungalFriend 62 · CreatureFellLancer 2,629 · CreatureFellMarksman 49 · CreatureFellMonstrosity 6 · CreatureFellScout 2,508 · CreatureFellScoutIi 336 · CreatureFellSentinel 6 |
| Creatures | CreatureFellShackledBanshee 16 · CreatureFellSicklescythe 8 · CreatureFellSoldierI 2,373 · CreatureFellSoldierIi 170 · CreatureFellSoldierIii 193 · CreatureFellSpittingCritter 87 · CreatureFellSporehead 247 · CreatureFellSquire 2,668 · CreatureFellStriker 7 · CreatureFellThunderbrute 1 · CreatureFellVine 155 · CreatureFellVinebloom 36 |
| Creatures | CreatureFellVulture 141 · CreatureLargeShroudDepthdweller 30 · CreatureShroudDepthdweller 232 · CreatureShroudFlayer 211 · CreatureShroudGazer 157 · CreatureShroudMuck 98 · CreatureShroudStalker 174 · CreatureScavengerArsonist 152 · CreatureScavengerBallisteer 14 · CreatureScavengerBlaster 7 · CreatureScavengerBully 47 · CreatureScavengerButcher 22 |
| Creatures | CreatureScavengerCannoneer 224 · CreatureScavengerGorgerMatron 2 · CreatureScavengerGrizzlerMatron 4 · CreatureScavengerHound 489 · CreatureScavengerMiner 203 · CreatureScavengerPyreblade 23 · CreatureScavengerRaven 50 · CreatureScavengerScab 73 · CreatureScavengerScalper 333 · CreatureScavengerScrapshield 45 · CreatureScavengerSnowSabertooth 100 · CreatureScavengerStrayshooter 322 |
| Creatures | CreatureScavengerSummitCannoneer 158 · CreatureScavengerSummitStrayshooter 155 · CreatureScavengerTyrant 5 · CreatureVukah 172 · CreatureVukahBeastmasterShaman 46 · CreatureVukahBonebreaker 50 · CreatureVukahBonehunter 49 · CreatureVukahBrawler 3 · CreatureVukahLightningShaman 76 · CreatureVukahRanger 152 · CreatureVukahSage 93 · CreatureVukahTotemShaman 43 |
| Creatures | CreatureDrakDalBroodwarden 279 · CreatureDrakDalChieftain 23 · CreatureDrakDalHunter 268 · CreatureDrakDalPriest 43 · CreatureDrakDalSpearfisher 68 · CreatureHydrakDal 3 · CreatureHollowCyclops 7 · CreatureHollowDamned 177 · CreatureHollowHound 155 · CreatureHollowNecromancer 7 · CreatureHollowReaper 40 · CreatureHollowSkull 15 |
| Creatures | CreatureHollowSummoner 144 · CreatureHollowTitan 1 · CreatureHollowWretch 190 · CreatureAncientBLDRConstruct 23 · CreatureAncientCRTRConstruct 127 · CreatureAncientGARDConstructBurner 30 · CreatureAncientGARDConstructDozer 7 · CreatureAncientGARDConstructSlicer 8 · CreatureAncientGTHRConstructI 51 · CreatureAncientGTHRConstructIi 14 · CreatureAncientGUNRConstructI 11 · CreatureAncientGUNRConstructIi 22 |
| Creatures | CreatureAncientMINRConstruct 28 · CreatureAncientSIRNConstructMobile 14 · CreatureAncientSIRNConstructStatic 5 · CreatureAncientSPDRConstruct 4 |
| Ground | GroundGranite 0 · GroundBasalt 0 · GroundCinderRock 0 · GroundShellLimestone 0 · GroundSandstone 0 · GroundRevelwoodStone 0 · GroundBlackmireStone 0 · GroundFineSand 0 · GroundSand 0 · GroundVeilwaterSand 0 · GroundCindersCradleSand 0 · GroundMoss 0 |
| Ground | Roads 0 · SurfaceWater 0 |

### Stock marker placements by registry type

These counts describe the installed main scene and its chunks. A template may represent a marker the game has yet to reveal. The hexadecimal type distinguishes aliases sharing artwork.

| Stock sorting category | Placements | Texture, type and count |
|---|---:|---|
| Dungeons | 164 | mapmarker_bigDungeon (4ece72cc) 6 · mapmarker_challenge_chamber (549e3dba) 26 · mapmarker_dungeon (b824ea45) 37 · mapmarker_fognest (2756cf65) 15 · mapmarker_tomb (41a86870) 4 · mapmarker_well_plant (ffe5e444) 76 |
| FlameRelated | 138 | mapmarker_fastTravel (1095684e) 2 · mapmarker_flame_essence (7b4c9e16) 63 · mapmarker_nighttemple (6df85109) 30 · mapmarker_obelisk (ad6a9d9f) 14 · mapmarker_shroudforge (f455a765) 21 · mapmarker_tower (a17072be) 8 |
| Locations | 325 | mapmarker_balefire (9f3c320e) 9 · mapmarker_cave (db17bf33) 55 · mapmarker_farm (5104e8d1) 37 · mapmarker_mine (689e3a29) 21 · mapmarker_special_enemy_camp (a13a918c) 92 · mapmarker_survivorcamp (6aaf002c) 44 · mapmarker_village (b5d01766) 67 |
| None | 314 | mapmarker_investigation (afce0c5f) 111 · mapmarker_tower_locked (98b2d65d) 8 · no icon (111adada) 1 · no icon (454e24f2) 1 · no icon (7b87ef66) 12 · no icon (9786a9f3) 5 · no icon (d11531d2) 8 · no icon (d1b00909) 168 |
| Unknown | 58 | unknown type (69691905) 58 |

### Forest and ground coverage

The shipped ground.bin contains 30 layers on a 640 × 640 grid at 16 metres per cell. These are nonzero coverage-cell counts and original RGB tints. Cells may occur in multiple layers. Roads and surface water have separate 2 m raster data.

| Layer | Occupied cells | Original RGB |
|---|---:|---|
| GroundGranite | 49,703 | #A0A4B8 |
| GroundBasalt | 2,703 | #505064 |
| GroundCinderRock | 47,336 | #C05038 |
| GroundShellLimestone | 32,791 | #F0E4C4 |
| GroundSandstone | 44,348 | #E0A860 |
| GroundRevelwoodStone | 31,689 | #78A080 |
| GroundBlackmireStone | 12,624 | #806890 |
| GroundFineSand | 17,083 | #F8F0A8 |
| GroundSand | 45,144 | #E8C888 |
| GroundVeilwaterSand | 11,185 | #B8E0A0 |
| GroundCindersCradleSand | 9,547 | #B07858 |
| GroundMoss | 34,955 | #78B040 |
| SpringlandsTrees | 39,677 | #7FBF5A |
| ResinTrees | 29,021 | #F0A030 |
| Hornbeam | 26,241 | #3F9F6F |
| RevelwoodTrees | 23,910 | #2F7F4F |
| GiantTrees | 14,853 | #C06030 |
| HighlandsTrees | 27,647 | #BFA760 |
| DatePalms | 36,466 | #E0C070 |
| AlbaneveTrees | 54,535 | #6F9FBF |
| Juniper | 35,753 | #4F8F9F |
| MountainPine | 28,050 | #2F6F7F |
| Birch | 52,282 | #E8E8D8 |
| Deadwood | 55,194 | #8F7F6F |
| VeilwaterTrees | 32,075 | #5FAF8F |
| Mangrove | 32,756 | #6F8F3F |
| CoconutPalms | 35,307 | #A0D060 |
| LicualaPalms | 34,582 | #40C0A0 |
| Bamboo | 30,268 | #B0D040 |
| CoffeeTrees | 22,578 | #8F5F3F |

## Eight-point development trial addendum

**Decision: hold alpha.6.** The eight-point trial is packaged for independent testing. A real Enshrouded session must establish legibility, stale-art frequency and controller usability. The accepted Embervale binary already establishes a mouse-target conflict at its validation boundary.

### Evidence from kiln-build

| Check | Result |
|---|---|
| SDK and game | Recomputed dev.32.12 SDK fingerprint from the official API and SDK packages and SHA256SUMS. Pinned Kiln commit 602437bfcb3433317e3bafeab347aeb8ac5bb027, API 0.2.40, installed PE build 27063612. Hashes in sdk-provenance.json. |
| Trial package | Release KilnPack build, zero warnings/errors. ZIP CRC, manifest and entry DLL byte-for-byte readback passed. Payload is the client manifest and a single managed trial assembly. ZIP SHA-256 d125bb37f267268485d23680df182d32248cda47eb67eb1d0ce2a6e59c93111d. |
| Authored data | All eight original indices, names, XYZ and categories checked against the 64,385-row table. The user approved choosing eight near Sunsimmer because the feasibility report did not enumerate a set. |
| Trial callbacks | 21 assertions passed in the standalone C# host executing the trial source against constructed service inputs. Covered same-count transitions in both modes, idle diffing, zoom, input, rebinding/unbinding, delayed cleanup/retry, close, session change, unload, capability loss and evidence events. Pan tests replaced two with two, with intermediate counts 2, 2 in both directions/modes tested. Synthetic admission and player observation events establish recording behaviour only. |
| Compatibility binary test | Used the installed Kiln.Map MapClick type and the unmodified EmbervaleTeleport.dll from the 0.1.7 package (package SHA-256 0db6a16c8f7cc836fa7f6b41b9b78a024d95aa13c780ce34f14155b8cf9e58fb). The accepted DLL’s actual MapTarget.Rejection accepted a projected terrain click, rejected the Kiln-marker form with “Invalid surface map target.” and accepted the controller’s projected-ground form. Inputs were constructed; the test called no game movement or menu actions. |
| Installation resolution | Official dev.32.12 kilnctl binary verified against SHA256SUMS. Imported the final ZIP into an isolated library, resolved the trial alone, and resolved Embervale 0.1.7 plus the trial in a second profile. These profiles were not activated against the player's game. |
| Live gameplay | Pending independent review in both profiles. No physical controller or running interactive Enshrouded client was available to this test host. Stale art, reopening, actual tooltip/fog/filter rendering, native marker creation, controller movement and teleport/close results have no trial gameplay evidence yet. |

### Eight points packaged

Original indices are zero-based. Table coordinates follow the public WorldPosition(X,Y,Z) convention. Eight source records are retained internally; two native slots are available to the experiment.

| Group | Resource | Original row | X | Y | Z |
|---|---|---:|---:|---:|---:|
| West · mining | Lapis Lazuli | 4594 | 6976 | 705 | 2361 |
| West · mining | Copper | 1554 | 6917 | 717 | 2321 |
| West · mining | Sulfur | 2679 | 6974 | 806 | 2308 |
| West · mining | Tin | 2277 | 6820 | 749 | 2351 |
| East · plants | Aloe | 13897 | 7155 | 791 | 2349 |
| East · plants | Shadowbloom | 16534 | 7172 | 792 | 2363 |
| East · plants | Grapple Plant | 15923 | 7139 | 794 | 2321 |
| East · plants | Saffron | 15378 | 7139 | 794 | 2309 |

The distinct mode uses icon_ore in lavender and icon_plants in green. The common mode uses icon_goal with the same colours. Both set native tooltips to the resource name. Slots retain surviving points and change in place with Set. The trial uses no gold pin colour, stock POI mirrors, private hooks, mouse claims or simulated filter input. A stock pin another player happens to place at an authored resource remains game-owned.

### Separate Embervale correction for consideration

If direct teleport onto visible resource pins is required, handle a local Kiln marker on the deliberate mouse chord as an ordinary ground aim in **Embervale**, independent of publisher identity. Use the initiating view’s projection of click.Pixel (or validated click.Position X/Z), discard the Kiln marker height, skip native hover height preference for that hit, and keep reached-game, session/screen, hold, bounds, popup, permission and host landing checks. Continue to use existing semantics for a real native-game hover. Decide separately whether the optional Ground-scoped context menu should also offer teleport on Kiln rows; changing the chord path alone would leave that menu ground-only. This proposal has not been implemented.

Proceed to a broader candidate review only after both profiles have player evidence for constant-count pan/reopen, tooltip legibility, normal native navigation and cleanup. If only the common icon is reliable, review whether colour and tooltip provide adequate differentiation. Resolve or explicitly accept the mouse interaction before increasing catalogue coverage.
