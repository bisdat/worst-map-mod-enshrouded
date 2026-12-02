# Worst Map native marker prototype • 1.4.0-alpha.1

Current candidate: [alpha.3 map clipping and controlled gameplay checklist](KILN-CLIP.md).

Previous diagnostic candidate: [1.4.0-alpha.2 findings, log guide and gameplay checks](KILN-RENDER-DIAGNOSTICS.md). The audit below records alpha.1.

The review ZIP draws hidden overworld obelisks as gold outlines and flame shrines/sanctums as smaller filled squares. It runs in the Windows x64 client. The ZIP passed offline qualification and an isolated Kiln Library import. Gameplay testing remains open.

## Qualified inputs

| Input | Identity |
| --- | --- |
| Client | Steam 27063612, SHA-256 `20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d` |
| Official release target and tag | `81c413cf289ea46551a58568d5f09682e2bbcc49` at `v0.2.0-dev.32.10` |
| Runtime | `0.2.0-dev.32.10+20261202.81c413c`, native ABI 1, Mod API 0.2.38 |
| SDK fingerprint | `005542569e927c682db3d30882c48845521b938bd77a247503b05a6f802bdb9d` |
| Native interfaces | Root 1, world 4, hooks 2, map 1, UI 7, caps 1 |
| Build | Fedora 44 Distrobox `kiln-build`, clang-cl/lld-link 22.1.8, Ninja, xwin, static MSVC CRT |

The release API target agreed with the remote tag. The release digests agreed with a second download of SHA256SUMS. The SDK fingerprint covers the immutable target, version and both NuGet package digests under the established `kiln-sdk-identity-v1` canonical JSON rule. The full SDK, API and official runtime were extracted into a fresh version-specific directory. CMake used the explicit SDK path. This native build performs no NuGet restore and uses no global package, HTTP or plugin caches. The seven consumed native headers matched release source byte-for-byte. The installed client's independently produced dev.32.10 log and capability report corroborate the runtime identity. [Package provenance](../native/baseline.json) · [Official release](https://github.com/frostdev-ops/kiln/releases/tag/v0.2.0-dev.32.10)

## Hook, ownership and publication

1. At boot the DLL checks native context, side, phase, root ABI, runtime version, verified executable SHA, hooks policy, service sizes, required members and capabilities. It scans seven replication anchors from the same catalog used offline. Each must occur once at its reviewed module-relative address. Kiln compares live code to the executable across the entire replication body. The other nine anchors remain offline evidence for stock icon and hint behavior.
2. Boot registers the map frame and client lifecycle/Pre/Post callbacks behind an inactive atomic flag. A failed init returns to Kiln for owner revocation. Admitted callbacks acquire the flag. The map view uses Kiln's own lazy capture installation. All persistent callback state belongs to the resident native DLL.
3. On world start the mod invalidates the last snapshot. In client Pre it finds the live program by name, requires its game-owned update at RVA `319680`, flags `201` (hex) and contract `bb026310`, and resolves the named read slots. It registers one Before stage and polls its handle. Only an ACTIVE handle can open a capture step. Prediction and server worlds receive no stage.
4. In the reviewed Win64 function RCX carries the program context. The mod implements Kiln's public `KilnWrapStageFn` and `KilnSliceEntityFn`. Kiln alone calls the game's update with its original context and restores its iterator position. The driver exercises the observer and original-update sequence. Kiln's separate wrap tests exercise the actual scheduler wrapper with a fake world. No mid-hook fallback is installed.
5. Kiln permits parallel slices of the same step. Pre resets the batch and release-publishes the step. Each worker acquires that step, reserves a disjoint contiguous span with one atomic addition, and copies its slice within `game_slice_iterate`. Reflected sizes must match. The mod retains scalar values and GUID bytes. The game context, iterator and slot pointers expire within their respective callbacks. Workers use fixed storage, avoid the publication lock and perform no drawing, logging, disk I/O or dynamic allocation.
6. The client joins its jobs inside its simulation step. Post runs after this barrier and closes capture before reading staged rows. It checks the wrap state, faults and the delta of Kiln's entity counter. It filters and sorts at most 4,096 rows, then publishes the completed result under one mutex. A valid empty step replaces the previous snapshot with an empty one. Overflow or a count mismatch clears that step. A bad layout, iterator failure, wrap fault or budget disablement closes the feature for that world.
7. Render takes the mutex with a single try-lock and skips a contended frame. It checks the map view's session and visits immutable values while holding the lock. Post or teardown can wait for a bounded draw already in progress. Replication workers cannot wait on the renderer. Work is linear on the worker, O(n log n) in Post and linear in published markers on the renderer. The two fixed arrays occupy under 400 KiB together on x64. A simulation pause retains the last complete snapshot of the same world.
8. Client STOPPING follows Kiln's worker drain. The mod closes capture, clears the publication under the same lock, releases overlay demand and requests unwrap. A subsequent world starts with an empty publication and revalidates its program. Process exit discards the resident buffers. The loader supports enable/disable of this boot DLL across process restarts.

A Before observer has no route to write slots, issue commands, run an original continuation, create game pins, send network messages or set discovery, quest or travel state. Registration changes the scheduler pointer through Kiln's owned wrap lifecycle. Preflight is an observation at boot. Another mod modifying the process afterward remains a compatibility case for gameplay testing. The four-site transaction and restoration limitations recorded in the earlier audit still apply to dev.32.10.

## Marker evidence and identity

The current executable reflects `MapMarker` as 40 bytes, with marker and type GUIDs at 0 and 16, dungeon ID at 32 and big-dungeon flag at 36. Visibility is a 24-byte optional component with its byte at 0. The 176-byte `RenderTransform` starts with a 56-byte `WorldTransform`, whose first 24 bytes are signed XYZ at 0/8/16. The conversion uses 32.32 metres. The allowable coordinates fit exactly in a double at that scale. A missing visibility component follows the stock default of 2. Only an explicit zero is eligible.

A read-only scan of the installed client's KFC templates, marker registry and icon textures confirmed both full type GUIDs and clear custom/fast-travel flags. Raw bytes are in game memory order.

| Type | Raw GUID | Native hash | Registry icon |
| --- | --- | --- | --- |
| Ancient obelisk | `e1903164cfb5a24480017508ea877847` | `ad6a9d9f` | `mapmarker_obelisk` |
| Flame shrine/sanctum | `cef286d4a366f44e86a4bf2ea9a24373` | `7b4c9e16` | `mapmarker_flame_essence` |

Beyond the hidden branch, the client's comparisons at RVAs `319783–3197f6` handle type hashes `d1b00909`, `4293eae5`, `1ad8f96e` and `4ece72cc`. Both admitted GUIDs fall through to the ordinary POI path. Dungeon fields, zero marker IDs and positions outside the accepted client envelope are excluded. NaN and infinities fail the range tests.

Within one world and step, a place is identified by its full marker GUID and exact XYZ. Within that place, full type GUID distinguishes legitimate colocated types. Identical hidden rows yield one glyph. A matching non-hidden row takes priority over its hidden twin. A visible stock rumor, lore or main/side quest surrogate on that same identity suppresses extra glyphs there. Rumor comparison uses the stock resolver's hashes. Coordinates alone never establish a relationship. Separate identities that happen to overlap on screen can still overlap visually. The mod leaves vanilla label selection, quest tracking, custom pins, discovered icons and both locked and unlocked travel points to the client.

## World-map projection

Dev.32.10's composed definitions resolved `map.view` and `map.view.clip` on this executable. `ui/GameUiFrame` resolved to RVA `bdbe70`, `ui/MapCanvasDraw` to `d959f0` and `ui/MapCenteringOpen` to `c3bc1f`. Node rect is at `+114`, map size at `+38`, zoom at `+10` and the clip scope at `rsp+60` (hex). The native mod consumes the public view. Its formula maps east to the right and north up, then applies viewport origin, pixels per UI unit and separate horizontal/vertical scaling to the overlay extent. It requires OPEN, CLIP and PIXELS, an available PLAY screen, matching game UI frame, HUD screen and client session, and a view at most 250 ms old. It clips the entire glyph. Only foreground rectangle draws are issued. Pan, zoom and letterboxing follow the game's map rectangle each frame.

## Offline verification

| Test | Result |
| --- | --- |
| Mod scanner and dev.32.10 sigdb verifier | All 16 anchors unique at the expected RVAs, three feature groups verified, contract `0xbb026310`. All 16 synthetic compatibility regressions passed. |
| Release world and core tests | 287 world-program/wrap checks, 39 ABI-header checks and 240 raw Gate checks passed. Disk scan simulation resolved all 286 symbols in its hooked-client case. |
| Map view | Release map test passed 33 cases under ASan/UBSan. Its stock shell script failed to link two unrelated owner-retirement functions. Using function/data sections and linker garbage collection ran the unchanged test. Its old-build byte assertions skip 27063612. Separately, the full composed release resolver verified both map features against 27063612. |
| Snapshot, filter and projection | Four producers, 2,000 steps, 512,000 rows with a concurrent reader. Separate Clang ThreadSanitizer and ASan/UBSan runs passed. Tests include identity, rumor suppression, generation, replacement, bounds, clipping, pan, zoom and letterboxing. |
| Native DLL lifecycle | Twelve assertion-enabled Win64 mock-host scenarios under Proton 10. Normal capture/draw, late registration failure with inactive callbacks, descriptor and hook refusal, wrap disablement, wrong slot size, truncated service ABI, wrong runtime/hash, absent capability, signature drift and foreign code passed. The normal case includes stop, re-entry and discovery. |
| Original mod | Filter notice, HD pool and Win64 player-marker tests passed. Pristine legacy patch fixture passed and duplicate/already-modified fixtures were rejected. Existing failures on the installed executable persist at legacy patch sites 1/3/4 and the old single-hint pattern. |
| Packaging | Native manifest lint clean. Three dependency-check tests passed. PE x86-64 exports `kiln_native_init` and imports only KERNEL32.dll. ZIP readback and SHA-256 verification passed. Official dev.32.10 kilnctl imported it as a native mod into an isolated library. |

The offline scanner's `runtime_activation` field describes the scanner, which reads files only. Mod activation is reported independently in the running client's Kiln log.

## Build and review artifacts

In `kiln-build`, put the official SDK and API nupkgs, runtime ZIP and SHA256SUMS from the pinned tag in an assets directory. Verify the tag's commit against the baseline. Use an unused staging directory. From the feature worktree run:

```sh
python3 native/prepare_sdk.py "$assets" "$stage"
sdk="$stage/packages/kiln.sdk/0.2.0-dev.32.10/native"
cmake -S native -B "$stage/build" -G Ninja -DKILN_SDK_DIR="$sdk" \
  -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/clang-cl-xwin.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DWORST_MAP_HOST_TEST=ON
cmake --build "$stage/build"
python3 -B compat/scan_client.py "$client"
python3 -B -m unittest discover -s tests -p test_client_compatibility.py
python3 -B -m unittest discover -s tests -p test_native_package.py
clang++ -std=c++20 -O1 -g -pthread -fsanitize=thread -I"$sdk/include" \
  tests/test_native_snapshot.cpp -o "$stage/snapshot"
"$stage/snapshot"
python3 -B native/package.py "$stage/build/mod/worst-map-native" "$review"
(cd "$review" && sha256sum -c SHA256SUMS)
```

Here `$client` names a read-only executable, and `$review` is an output directory. The optional host target builds a test executable beside the DLL. In Windows or a disposable Proton prefix, run `marker_host.exe MODE` for each of `normal register contract refusal budget layout abi runtime hash cap signature foreign`. The packager explicitly selects five files and excludes the host, debug symbols and SDK. For an import smoke test, use an absolute, normalized, disposable `KILN_DATA_DIR` with dev.32.10 `kilnctl library import <ZIP>`.

| Review artifact | SHA-256 |
| --- | --- |
| worst-map-native-1.4.0-alpha.1.zip | `2bb0069e9aa4b2ae8d4e5561b7ce9b277b86e3a8951e62432885d80f8ad2c0c7` |
| WorstMap.dll | `c39422c2369763ef0db1b49a2321731573d1e0d336153d207144ca9a74f532b1` |
| native.json | `2d2d14761d4e2ad6adfe8cee5a0f6d8e9dcc459dc6d80825acf037a10665e45b` |

Hashes identify this review build. Debug information can vary across rebuilds. The ZIP includes the MIT license, installation/removal notes and baseline metadata. [Installation and removal](../native/INSTALL.txt) · [Compatibility update workflow](KILN-CLIENT-RE.md#offline-validation-and-update-workflow)

## Changed files

| Files | Responsibility |
| --- | --- |
| `native/mod.cpp`, `native/snapshot.h`, `native/projection.h` | Loader entry, Before observer, world lifecycle, publication, filtering, diagnostics and overlay |
| `native/CMakeLists.txt`, `native/profile.h.in` | Windows DLL and optional host build, runtime signatures generated from the existing catalog |
| `native/baseline.json`, `native/prepare_sdk.py` | Pinned SDK/runtime identity, fingerprint and isolated extraction |
| `native/native.json`, `native/package.py`, `native/INSTALL.txt` | Client-only boot manifest, archive, checksums and user instructions |
| `tests/test_native_snapshot.cpp`, `tests/test_native_host.cpp`, `tests/test_native_package.py` | Concurrency, policy, projection, actual DLL ABI/lifecycle and package isolation |
| `README.md`, `docs/KILN-PORT-AUDIT.md`, `docs/KILN-CLIENT-RE.md`, `docs/KILN-PHASE1.md` | Branch entry point, historical evidence and current technical audit |

## Manual gameplay checklist • unperformed

Use a separate client profile and record the game SHA, runtime, mode, world/session and a baseline screenshot of the same area. Record the full outcome for each row. Snapshot summaries appear on the first publication, every 600 published steps and the first rejected step. `last_drawn` samples the latest render callback. A single zero does not establish a failure.

| Check | Expected observation | Kiln evidence to retain |
| --- | --- | --- |
| 1. Install and launch | Import the verified ZIP, enable it for the test client and launch. One boot initializer succeeds. | `state/native.json`, client SHA, runtime/ABIs, seven signature RVAs and `initialized`. |
| 2. Baseline | With the mod disabled and the client restarted, record vanilla map, stock pins and available travel destinations. Re-enable and open the map before the first successful capture if practical. | Disabled-run owner absent/inactive. On enabled run the registered, active and snapshot messages occur in order. |
| 3. Additional markers | In an area with a locally replicated hidden obelisk or flame shrine, see an outline or a small filled square. Close map or switch to Journal and both disappear. | Contract `bb026310`, `candidates`, `shown`, `last_drawn`. Record world and position if zero throughout. |
| 4. Placement | Check a known POI at three zoom levels, after a long pan, at the clip edge and after resizing. Mouse and controller keep their normal map controls. | Capture before/after screenshots, screen size and zoom. Match session and successful snapshot summaries. |
| 5. Stock duplicates | Reveal a real POI and add a player pin at it. Stock discovery and custom pin remain; the extra glyph at the discovered identity disappears. | Compare `vanilla`, `shown` and `duplicates` while reproducing. Separate identities may share screen pixels. |
| 6. Locked spires | Compare a locked spire, an unlocked one and their context menus. Travel succeeds only at the same destinations as baseline. | Same session/contract and active wrap. Record destination list and before/after travel result. |
| 7. Lore, quests and rumors | Track a quest, read a lore note and resolve a rumor. Vanilla icon, tooltip, tracking and journal transitions agree with baseline. | Screenshot marker and journal; compare snapshot summaries across the change and any duplicate count. |
| 8. World exit and re-entry | Exit while the map is open, join a different world, then return. Old markers disappear immediately; each new world publishes independently. | STOPPING and STARTED `snapshot invalidated`, new session, fresh contract/registration, first snapshot. |
| 9. Offline and hosted | Repeat discovery and map panning in solo and as host with a vanilla peer. The peer keeps its own stock map. | Per-client session and publication logs, peer mod list and join/leave result. |
| 10. Remote server | Join an unmodified server without a server install. Map shows locally available eligible entities only. Disconnect and return to menu. | Client-only wrap and snapshot counts, remote join outcome, STOPPING invalidation. |
| 11. Other Kiln mods | In a separate profile add the usual mods, including a map overlay. Test mouse hover, clicks, focus, open/close and travel. | Both native statuses, wrap state/reason, faults or budget messages, screenshot of overlap. |
| 12. Clean exit and removal | Quit, restart enabled, then close the client, remove the mod from the test profile and restart. Baseline map and saved progress return as expected. | Exit log, one init on enabled restart, absent owner on removed restart and baseline screenshots. |

**Open qualification.** Live worker budgets, actual eligible counts, controller interaction, pan/zoom alignment, multiplayer replication scope and coexistence with other mods require these gameplay runs. The prototype deliberately covers two static overworld POI types. Unknown types, locked spires, custom pins and quest-only locations receive no additional glyph. Missing capability or altered replication code is grounds for disablement on that client. The review package has no server, managed mod or Greeneye dependency.
