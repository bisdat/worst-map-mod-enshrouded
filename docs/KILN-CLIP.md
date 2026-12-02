# Build 27063612 map clipping and alpha.3 qualification

The alpha.2 gameplay counters supplied with the investigation recorded 6,849 OPEN frames and 6,849 missing CLIP flags. The map remained fresh and the game screen and session matched. No projected point reached drawing. In the same test, all 1,011 replicated rows fell outside the two supported hidden marker categories. Fixing only the CLIP guard would still leave this world without gold markers. The report archive was unavailable in the local Downloads directory.

## Executable evidence

The independently checked PE has SHA-256 20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d. All addresses below are RVAs. Reproduce the byte, call-target, string and uniqueness checks with `python3 -B tests/check_clip_sites.py /path/to/enshrouded.exe`. The pinned SDK and runtime identity is in native/baseline.json.

* The dev.32.10 build record and map-view signature correctly place the MapCenteringOpen mid at C3BC1F, the instruction after the call at C3BC1A. RCX points to the scope at RSP+60 hex. UiScopeOpen stores its node at +8 (A4310D). UiNodeRect at 11E5C50 returns node+114 hex.
* C3B359 clears XMM8. At C3BC41–C3BC53 the menu loads that node, packs zero into both float lanes and calls 11FE4E0. The setter clamps width and height to nonnegative values and writes the same pair to the node's size constraints. MapCanvas runs at C3BC5B and the scope closes at C3BC65. Inside it C43670 calls MapCanvasDraw. A positioning scope can thus have a zero extent while its child mapScaled has a valid world extent.
* In ui_map.cpp the collector starts before the game UI builds and publishes after it returns. Its centering mid reads the previously laid-out node rectangle **before** the game sets the current layout constraints. It demands positive width and height. Repeated zero-size layouts explain the persistent missing flag. Installing the mid and resolving its RVA establish neither its invocation count nor the values actually read. The alpha.2 log contains neither. Postponing the same read past the setter would still select a zero-size positioning node.
* The official native fake in ui_map_test.cpp pre-populates a nonzero 1720×960 centering rectangle and also exercises OPEN without CLIP. map_view_sigdb_test.py skips its executable assertions for builds other than 26430625. Neither test proves a positive centering rectangle on 27063612.

## Independent observer and limits

A viewport describes the UI pixel mapping. The pan/zoom rectangle describes the entire world texture. Their intersection does not locate foreground controls. The map menu does supply a second map-specific measurement. It opens doMapVignette, reads its laid-out rectangle through 11E5C50 at C3B740 and loads four floats from RAX at C3B764 on the draw path. Four draws use 400-unit side strips and 200-unit top and bottom strips. These strips describe decoration. Their interior alone cannot establish absence of controls.

In probe mode alpha.3 scans for the unique load sequence, requires its expected RVA and original code state, and requests an owner-scoped Kiln mid2_checked. It reads only the rectangle and submenu/context state using guarded reads on the game UI thread. No game pointer survives the callback. The end-of-UI-frame callback stamps the copied observation with the completed game frame and clears the thread-local slot. Present requires the same direct-map HUD, frame and client session. Observer refusal leaves ordinary native-CLIP rendering available.

The probe intersects the measured panel inset, map rectangle and viewport in UI units. Each inset is at least its stock strip width and 40% of the corresponding panel dimension. This extra restriction is a qualification choice. With the mouse over **visibly clear ground** the tester holds Shift. The mod compares the projected game cursor with Kiln's overlay pointer (three-pixel tolerance), rejects drags, button holds, capture, popups, stale views and missing measurements, then intersects with a 40×40 overlay-pixel box around the projected cursor. The tester should check a 46×46 area to allow for that tolerance. Only whole glyphs fit. Releasing Shift ends admission immediately. The fallback runs in probe mode only. Automated, unattended whole-map control occlusion is still unresolved.

The magenta plus seeds a mod-owned world coordinate from the middle of the accepted rectangle. It stays anchored through pan and zoom within that opening and is projected and clipped on every callback. It creates no marker entity, changes no saved state and does not enter replication statistics. Native CLIP uses the normal marker path. The opt-in cyan edge bar is independent of CLIP and snapshot visits. The renderer first verifies the live session, screen, frame, map age and popup state.

## Controlled gameplay checklist • pending

1. Enable the candidate in a test profile. Launch with `WORST_MAP_INDICATOR=1 WORST_MAP_SYNTHETIC=1 %command%`. Expect normal capture and “checked map vignette observer installed”. Keep the log if installation is refused.
2. Open the direct M map. Expect a cyan mark at the upper-left edge while the session is active, including on 0xD frames. Check open, missing_clip and native counts. The last-open map and viewport values should update even when visits is zero.
3. In the middle fifth of the map panel, place the pointer on clear ground and hold Shift with no buttons down. Look for a magenta plus. Expect fallback, visits and synthetic_draws to increase, even with attempts=0 and draws=0. no_panel indicates a missing/mismatched observation or empty intersection. unconfirmed covers modifier/pointer/cursor guards. cursor_miss covers failed projection or disagreement. Save the logged world and pixel coordinates and a screenshot.
4. Release Shift to pan, then reacquire over the same landmark. Zoom and observe whether the plus remains at the original world position. Moving the probe away should clip it. Close/reopen to reseed it. Check context menu, filter, Journal, Kiln menu, world exit and re-entry. The plus must disappear outside the permitted view. Record any discrepancy before broadening bounds.
5. In a world with eligible markers, `WORST_MAP_CLIP_PROBE=1` enables the same Shift test without generating the plus. Compare shown, attempts, clipped and draws. The current zero-candidate world should produce zero gold glyphs. Remove the environment options and restart to return to ordinary rendering.

## Offline qualification

A fresh isolated extraction in kiln-build verified SDK fingerprint 005542569e927c682db3d30882c48845521b938bd77a247503b05a6f802bdb9d. All 16 compatibility anchors and contract bb026310 verified. The 16 scanner and three packaging regressions passed. The snapshot/projection suite ran under TSan and ASan/UBSan. Fourteen assertion-enabled Win64 mock-host modes ran under Proton 10 Wine. The new 0xD case checks the early indicator, empty eligible set, observer-to-UI handoff, synthetic projection, missing confirmation, popup suppression, cursor mismatch, expiry and world stop. The Windows player-marker regression passed. The packager checked DLL exports/imports and ZIP contents. Official kilnctl imported the archive into an isolated library.

ZIP SHA-256: 29614d4c633d15d87c84188f2afe07acde817d9912cdc851615bb500845b4de2

DLL SHA-256: c34bfcf8d107b86f779d31c4becbe9344b73298525fbdb033baf774b766d5eae
