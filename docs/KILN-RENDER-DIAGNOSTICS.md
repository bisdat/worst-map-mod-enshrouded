# Phase 1 live rendering • 1.4.0-alpha.2

Current build: [alpha.3 clip investigation and controlled test](KILN-CLIP.md).

The tester reported 2,400 consecutive alpha.1 publications without drops. In session 1 seven of 1,007 rows qualified, and session 2 had zero eligible rows. Initialization, performance, re-entry and shutdown passed in that test. The named diagnostic ZIP was absent from this workspace. Those observations establish capture and publication. They leave presentation unresolved. A sampled last_drawn of zero can follow any closed-map callback, including one just after a successful draw.

## Findings from official dev.32.10

* In native/services/ui/ui.cpp, subscribe_frame registers a callback. The overlay calls it inside the ImGui frame on Vulkan present while drawing is demanded. A working swapchain alone cannot establish dispatch. set_demand keys its count by caller module only for DLLs exporting kiln_plugin_main. Alpha.1 exports kiln_native_init and therefore shares a count with managed callers. Another caller can clear it. This is a verified ownership defect. Whether it occurred during the reported session is unknown.
* Alpha.2 holds a dedicated kiln.render acquire_frames handle from first active Before wrap through disable or world stop. render.cpp maintains demand from the holder list. Acquisition failure disables the feature. The mod subscribes once, leaves input alone, and resumes with a fresh handle for each world.
* menu_open names Kiln's overlay menu. ui_map.cpp publishes after the game's UI draw. OPEN records MapCanvasDraw and a valid world rectangle. A successful view call with flags zero also covers an absent or unreadable map. CLIP and PIXELS require separate successful reads. game.cpp publishes screen state under its own lock every game UI frame. HUD 4 can be any tab and HUD 5 is the direct map. OPEN is required in both. PLAY, nonzero frame, 250 ms freshness, matching HUD, exact game frame and publication session checks are retained. Independent screen and view reads can straddle publication. Their frame equality is a conservative consistency check. The overlay frame counter is independent. Screen has no session field.
* Projection follows the inverse transform in kiln_map.h, including inverted Z, independent viewport scaling and pan/zoom through the map rectangle. The whole 14-pixel glyph must fit both clip and display. An offscreen candidate is expected when zoomed in. The UI foreground draw API returns void. Calls alone cannot establish pixel visibility. Actual placement, clip and visual contrast remain live checks.

## Reading the diagnostics

Compare consecutive render lines. Counters are cumulative for the process. Post logs on first publication and every 600 publications, and world exit logs the latest completed telemetry. Rendering publishes a fixed-size copy with a try-lock. A report can trail a callback. It retains the last open observation and last successful visit across closed frames and session changes. Match their session and frame before interpreting them together.

* Flat frames during active publication means no observed additional dispatch. Increasing closed counts mean the callback runs but Kiln reported no OPEN flag. view_error counts unsuccessful view queries. open counts attempted map frames. Each failed attempt increments its first failing guard. menu means Kiln's overlay menu was open.
* missing_clip, missing_pixels, no_frame, stale, hud, screen_error, unavailable, nonplay, frame_skew and hud_skew identify the respective view or screen check. Compare last open flags, age, HUDs, play state and frame identities. session counts rejected snapshot generations and busy counts publication-lock misses.
* visits includes empty snapshots. attempts counts marker positions visited. projection counts unusable positions or transforms, clipped counts projected positions outside the full-glyph bounds, and draws counts submitted marker calls. Up to three samples from the last visit give world X/Z and overlay pixels. Result 0 means projection failed, 1 means clipped, and 2 means a draw call. The optional cyan indicator is excluded from draws.

## Focused gameplay checks • pending

1. Enable the candidate in a controlled client and set WORST_MAP_INDICATOR=1 in its launch environment. Enter the previously populated world. Record the first and subsequent snapshot and render summaries with the map closed. Expect frames and closed to rise.
2. Open the direct map, then the map tab. Hold each open across a reporting interval, or exit the world afterward to collect counters. Expect open and visits to rise and a cyan bar near the top left even for an empty snapshot. Journal, ordinary HUD and Kiln menu should show no bar or gold glyphs.
3. Zoom out and pan to a sampled eligible location. Compare projected pixels, clip and screenshot at two zoom levels. Expect an outlined gold square for an obelisk and a filled rounded gold disc for a shrine. Pan offscreen and check clipped increases. Confirm untouched mouse/controller navigation and vanilla POI interaction.
4. Exit and enter the zero-candidate world. Expect a new session, the bar on its map and no inherited glyphs. Repeat with other overlay mods toggling their UI, then restart without the indicator variable. Record counters and screenshots if the bar or glyphs disappear unexpectedly.

## Offline verification

The Win64 DLL built in kiln-build with the qualified dev.32.10 SDK. Thirteen mock-host modes ran under Proton 10 Wine, including refused frame acquisition, release/re-entry, inactive registration, and a mismatched screen frame. ASan/UBSan and TSan snapshot/projection stress passed, along with 16 scanner tests, three package tests and the Win64 player-marker regression. The standalone legacy render-signature test still misses its historical single-hint pattern on the installed client. The alpha.2 package passed PE dependency checks, archive readback, SHA verification and an isolated official kilnctl import.

ZIP SHA-256: 92575ce967659164eaf2c9cf49f88e97f0b31dda17830571c41d91e62a7f8526
