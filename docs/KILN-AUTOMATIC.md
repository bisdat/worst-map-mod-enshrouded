# Alpha.5 automatic overworld markers

Open the direct M map with ordinary launch settings. Pan a target into the central fifth of the map panel on each axis. Alpha.5 draws hidden obelisks, flame shrines and five selected farm or mine POIs while that region is clear. A green square marks a farm and a light blue rounded bar marks a mine. The overlay has no input targets. [Installation and removal](../native/INSTALL.txt)

## Evidence and limits

The tester accepted the alpha.4 synthetic center marker, including its movement against landmarks during pan. The local report with SHA-256 `d2fa8bcdf7e293b3021fa64b23436c221bd30d552402c7c46cceddde25c754d5` confirms 6,241 frames, 3,681 open, 3,655 ready layouts, and 1,519 center admissions, visits and synthetic draws. All four control observations were present on the evaluated layouts. The old catalogue yielded zero eligible rows. This establishes projection and observation on Bazzite/Proton at 2560×1440. Alpha.5 real markers and its new foreground guards have passed offline tests and await gameplay confirmation.

### Automatic clipping

Every production frame requires fresh OPEN and PIXELS, the direct map HUD in PLAY, matching screen/map UI frame and live client session, no Kiln menu or capture, and a matching available popup snapshot with zero flags and panels. The published vignette and control observations must belong to that frame and session. The central region intersects the world canvas, viewport and the native CLIP whenever the game supplies it. Each measured control cuts the region down to a side containing the display center. The center must have 40×40 pixels of clearance. Each glyph must fit completely inside the resulting clip, with an extra pixel for its edge. At the settled geometry in the report the region before this final inset was approximately (1024,576) to (1536,864). It moves with the measured layout. [Projection and panel evidence](KILN-COORDINATES.md)

The following checks use owner-scoped Kiln checked mids on executable build 27063612. Registration requires an exact build identity, unique signature at the reviewed RVA and original code state. The observations copy only scalars during native argument/register lifetime. A thread-local pass ends at the game UI tick. Present takes a nonblocking copy of the completed observation. The worker-to-UI marker snapshot and replication Before wrap retain their previous ownership and synchronization. [Disk evidence checks](../tests/check_clip_sites.py) · [Snapshot architecture](KILN-PHASE1.md)

| Layer | Build evidence and automatic decision |
| --- | --- |
| Stats, hints, filter and locator | Require the four alpha.4 rectangles. Filter and locator compare the submenu with 2 and 1 respectively and retain the result in R12B. Each calls A4D8F0 to update its animation and A52690 to evaluate it. At the existing rectangle sites C3E52F and C3F9E0, the progress values survive in XMM15 and XMM10 respectively. Suppress the whole frame on an active control or any progress value other than zero, including NaN. This also covers the closing animation after the menu state clears. |
| Hover card, controller context and marker actions | Map canvas calls C3BE20 at C44E69. The helper resolves its target from the current hover, alternate target or context selection. At C3C198, R14B gates the alternate context UI. With R14B and target RDI both zero the game skips that block and takes the null-target exit at C3C3AA–C3C3C8. Require that observed idle path. |
| Same-frame menu changes | The menu can set the context pointer at C3B8EB or the submenu at C3B998 after the vignette observer. Recheck the byte at map state +F8 and the target at +542E8 after canvas/context processing in the fade branch observer. Both guarded reads must succeed and return zero. |
| blackFade | C3BCC6 compares two values immediately before JNE at C3BCC9. Kiln exposes the saved RFLAGS. With ZF clear the branch skips the fill. With ZF set require the later observer at C3BD3C to see a zero high alpha byte in EAX. The preceding shift at C3BD39 packs this byte and C3BD42 submits the color. A missing color on the fill path, unsolicited color on the skip path or repeated foreground stage denies admission. |

A refused observer suppresses automatic drawing even with native CLIP. A repeated vignette pass, duplicate control, missing measurement or ambiguous foreground sequence also denies admission. Full-map coverage and rendering on other HUDs remain outside this build. Arbitrary overlays created by other mods have no occlusion contract here. The optional center probe still draws its magenta plus on Shift, inside the qualified region. With default settings the DLL never queries the pointer or modifiers.

### Marker catalogue

The stock KFC registry links the full in-memory type GUIDs below to the indicated icon. Both registry rows use Locations sorting, permit icons above fog, and have clear custom, fast-travel, range and label flags. The installed stock global chunk contains 37 farm and 21 mine placements. Alpha.5 admits only the five marker-ID/type pairs listed here. Each checked ID occurs once in that chunk, has a static transform and overworld MapMarker, and has no journal-step marker reference or spawn override of its marker visibility requirements. Each type falls through the executable's ordinary POI branch. The runtime reads live replicated positions and requires an explicit Hidden state. [Catalogue check](../tests/check_poi_catalogue.py) · [Native presentation rules](KILN-CLIENT-RE.md)

| Type and raw GUID | Selected placement | Raw marker ID | World X, Z (m, rounded) |
| --- | --- | --- | --- |
| Farm · dab592fa5965d545a7c066e3b5d5a90a | Verdant Pasture | 1083ae4a18c0754db51317eede604efc | 4240, 3298 |
| Farm · same GUID | Cold Heights goat farm | 63239d75ea40b84d900dd09548a93829 | 8453, 6891 |
| Farm · same GUID | Sunsimmer | 741238e4bd3bb2499cb18b0a7db67a82 | 7042, 2360 |
| Mine · 9899dc9ba4a8de4e979d9a815e106df0 | Cold Heights quarry | 5ae8b91e6f20824faa22f352a805c56f | 8399, 5014 |
| Mine · same GUID | Wetlands ore deposit | c6af99676511e14ca2820fe538a3ceec | 5345, 5909 |

For target selection only, the read-only comparison used the character0/world0 pair saved at the report's 10:12 exit. Each selected template has an explicit player discovery Boolean equal-to-one query. Four have a second such hint query. The goat farm has no hint query and none of the five has a completion query. None of the nine query IDs had a set value in those saves. This predicts hidden coverage in that session. Actual eligibility comes from the live Before wrap and is logged as `farms` and `mines` after deterministic deduplication. Save data and fixed coordinates are absent from the package. A visible twin or a visible rumor/quest surrogate on the same full marker ID and exact XYZ suppresses the extra glyph. Legitimate colocated identities remain separate.

### Cursor finding for Kiln and Embervale Teleport

Alpha.4 counted 1,519 confirmed cursor disagreements. At UI frame 23020 the finite world pair (0, 10240) projected to (−32311.59, −36165.00) overlay pixels against an actual pointer at (1127, 719). The pointer and projection differed by (−33438.59, −36884.00). The world pair corresponds to a zero/zero downward-axis mouse sample after depth inversion. A simple conversion between UI units and pixels cannot explain this discrepancy. An unused or stale mouse field or an input-mode difference remains a hypothesis. The report does not identify the producer of that zero pair. The production path has no cursor dependency. Embervale Teleport was outside this change.

## Focused gameplay checklist

1. Import the verified ZIP in a client test profile, remove the alpha.4 diagnostic launch variables and open the direct M map. Expect “automatic map clipping ready”, the active Before wrap and increasing `automatic` and `visits`. On this build `missing_clip` normally increases too.
2. In the tested world, pan Sunsimmer toward the center. Look for the green square without holding any key. Repeat with the Wetlands ore deposit for the blue bar. Compare `farms`, `mines`, `shown`, `attempts`, `clipped` and cumulative `draws`. A positive published count with all attempts clipped calls for panning to the listed coordinates. If both category counts stay zero, retain the snapshot line and test a second listed placement before interpreting visibility.
3. Pan and zoom around a visible landmark. The symbol should track its location until its whole glyph no longer fits. Move the mouse away and release all keys. Its location should stay fixed. The optional synthetic symbol remains off with default settings.
4. Hover a vanilla map icon, open its actions, expand and close filter/locator, and switch screens during a transition. Look for no marker over those controls. Record `marker_context`, `control_transition`, `late_menu`, `fade` or popup rejections as applicable. After returning to idle, expect `automatic` and draws to resume. Persistent `foreground_missing` or zero `automatic` on clear ground merits the report and a screenshot.
5. Check a discovered POI, a quest or rumor and a locked spire. Stock interactions and travel permissions should behave normally. Discovering a supported POI should remove its supplemental glyph when the new visibility arrives. Exit/re-enter the world, then restart or remove the mod. Expect fresh session counts, no stale markers and a clean exit. Record hosted and remote-client results separately.

## Build and review

The isolated kiln-build extraction verified SDK fingerprint `005542569e927c682db3d30882c48845521b938bd77a247503b05a6f802bdb9d` against release commit `81c413cf289ea46551a58568d5f09682e2bbcc49`. Runtime is `0.2.0-dev.32.10+20261202.81c413c`, Mod API 0.2.38 and native ABI 1. The scanner verified all 16 anchors and contract bb026310. The clip-site test verified the foreground instructions on the installed PE. [Build recipe](KILN-PHASE1.md#build-and-review-artifacts) · [Packaged identity](../native/baseline.json)

Run the catalogue check in kiln-build with the release source's tools/kfc on PYTHONPATH and KILN_OUT pointing into isolated build staging. The audit reader is an offline development tool. Build and run the host modes from alpha.4 plus foreground_refused. The 16 scanner and three package tests, 17 Win64 host modes under Proton 10, Win64 player-marker test, ASan/UBSan and TSan snapshot stress, legacy filter/HD pool and patch fixtures passed. The historical standalone render-signature script still finds zero hits for its legacy single-hint signature on this PE. The native DLL does not consume that site.

Official kilnctl imported the client-only ZIP into an isolated library. Package readback and all six SHA-256 entries passed. The DLL imports KERNEL32.dll and exports kiln_native_init.

| Artifact | SHA-256 |
| --- | --- |
| worst-map-native-1.4.0-alpha.5.zip | `49890f5d25401a5c846100604775407d9a2c1ebfc0361a9d2bba4cda1145c8b5` |
| WorstMap.dll | `0cda3b1dc3eb7476721b02e547947a8f7625db434c24933d957a6923c60ef380` |
