# Client marker and hint compatibility

The current client contains equivalents for all four original marker sites and the missing hint renderer. The old four-write transaction is unnecessary for a presentation-only design. The preferred candidate is a Kiln-owned Before wrap around the named replication program, with read-only capture followed by a mod-owned drawing layer. The checked replication-loop mid hook remains a fallback. The static evidence establishes the capture point and candidate fields. World ownership, the handoff from chunk workers to the client UI, the drawing layer and gameplay behavior still need validation. These observations describe the pre-implementation investigation. The dev.32.10 review package implements the Before observer and draw layer. [Prototype and current qualification](KILN-PHASE1.md)

## Build and method

Steam app `1203620`, installed build `27063612`. SHA-256 `20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d`. The independently read app manifest reported `StateFlags = 4`. The executable is Windows x64 PE32+, timestamp `0x6b0edfc6`, image size `0x2a7c000`, preferred base `0x140000000`. Executable `.text` is RVA `0x1000`, file offset `0x400`, backed length `0x13fd8e0`. All code addresses below are RVAs. Ranges are half-open.

The starting points were the original MIT-licensed [patch definitions](../src/patches.h) and [hint declarations](../src/map_hints.inl). The disassembly was derived from the installed file without executing it. The surviving site 2 established the replication loop. A data reference linked the loop's function entry to its embedded name. Hash immediates and their data flow to the marker-type resolver established the rumor sites. The surviving hint bar supplied a direct call to the new row renderer. The exception directory establishes contiguous unwind ranges, including secondary prologues. Several unwind ranges belong to one logical function. [Build catalog with exact bytes and branch destinations](../compat/client-builds.json)

## Marker replication

**Function** `[0x319680, 0x319e48)`. The descriptor at `0x1e6e950` starts with a pointer to the string `replicate_map_markers_for_ui` at `0x1e74e40`, followed by `0x1c` and the pointer to `0x319680`. The Win64 entry uses RCX for the iterator/chunk context and keeps it in R12. It initializes a `0x70`-byte iterator output at `rsp+0x30`, consumes the low-byte Boolean from `0x9c8e30`, and has no observed meaningful return value. The unwind regions are `[319680,3196de)`, `[3196de,319e3d)` and `[319e3d,319e48)`. The function builds local UI rows. It appends to per-type vectors, writes presentation fields and advances the iterator. The offline scanner follows the descriptor's name and update pointers and recomputes its full Kiln contract `0xbb026310`. Its flags are `0x201` (CLIENT and CHUNKED), interval 1, required reads `MapMarker` and `RenderTransform`, and optional reads include `MapMarkerVisibilityState`. Its declared singleton write is `G38UiPlayData`. This agrees with Kiln's pinned catalog for the same hash. Kiln's earlier map trace describes downstream job completion for the previous build. The proposed handoff remains a live qualification point. [Kiln map research](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/docs/re/map.md#client-ecs-to-ui-copy-and-storage-static-capacities-also-seen)

### Site 1 · Admission of hidden candidates

```asm
319760  mov   rax, [rsp+58h]
319765  test  rax, rax
319768  je    319773
31976a  cmp   byte ptr [rax], 0
31976d  je    319dd3
319773  mov   rax, [rsp+50h]
319778  mov   rdx, [rax+18h]
31977c  mov   r8,  [rax+10h]
...
319dd3  mov   r8d, 70h
319dd9  lea   rdx, [rsp+30h]
319dde  mov   rcx, r12
319de1  call  9c8e30
319dec  test  al, al
319dee  jne   319760
```

The skipped path runs the iterator advance with no append. A null visibility component continues down the normal path. The old `0f 84 60 06 00 00` and its destination still implement the same skip. The two tail loads in the old signature use `+0x10` then `+0x18`; the current signature uses `+0x18` then `+0x10`. The succeeding XOR/OR comparisons use the two halves in their current order. The new anchor covers the null branch, the hidden branch and the actual two loads. The separately checked iterator block branches back to it. **Confidence: high** for location, inputs and skip behavior.

### Site 2 · Output visibility and change time

```asm
319a04  mov    [rsi+08h], eax
319a07  movups xmm0, [rdi]
319a0a  movups [rsi+10h], xmm0
319a0e  movsd  xmm1, [rdi+10h]
319a13  movsd  [rsi+20h], xmm1
319a18  mov    byte ptr [rsi+34h], 2
...
319b4d  mov    [rsi+30h], eax
...
319d99  mov    rax, [rsp+58h]
319d9e  test   rax, rax
319da1  je     319db8
319da3  mov    rax, [rax+8]
319da7  mov    [rsi+40h], rax
319dab  mov    rax, [rsp+58h]
319db0  movzx  ecx, byte ptr [rax]
319db3  mov    [rsi+34h], cl
319db6  jmp    319dd3
319db8  mov    rax, [rsp+70h]
319dbd  test   rax, rax
319dc0  je     319dcb
319dc2  mov    rax, [rax]
319dc5  mov    [rsi+40h], rax
319dc9  jmp    319dd3
319dcb  mov    qword ptr [rsi+40h], 0
```

The 58-byte original window still matches. Vanilla copies the visibility byte and the component's change time, or leaves visibility at the default 2 and falls back to a timestamp or zero. The original mod preserves 3 and the timestamp and otherwise keeps 2, including for 0 (Hidden) and 1 (Hint). It stores the original state with tag `0x10` in game row byte `+0x35` or `0xff` for no component. Its drawing/filtering code uses that tag and separately handles locked spire rows. The current client also reads `+0x34` when choosing the normal or unknown icon, for example at `0xcfda8b` and `0xd09a25`. A future port should keep mod visibility metadata in mod-owned memory. The local trace supports these layout observations:

| Address or field | Evidence | Confidence |
| --- | --- | --- |
| Iterator output `rsp+0x30` | Passed once on entry and once on each advance. Per-row pointers observed at frame-relative `+0x50` (two adjacent GUIDs), `+0x58` (optional visibility), `+0x68` (24-byte position source), `+0x70` (fallback timestamp). | High for offsets. Fixed-point units and mandatory scope need qualification before capture. |
| Visibility component `+0x00`, `+0x08` | Byte read by both sites; qword at +8 is copied to the UI row. 0 is proven hidden by its branch; the 1/2/3 enum meanings agree with the original mod and Kiln's map trace. | High for offsets and hidden behavior. |
| UI vector and stride | `0x3197fe` calls append at `0x305cc0`; it increments vector count at +8 and returns `data + count * 0xa0` when capacity allows. RSI is the returned row. | High. |
| UI row `+0x08/+0x10/+0x18/+0x20/+0x30` | Marker ID and type dwords are computed from respective 16-byte values at source +0 and +0x10 with null-to-zero and FNV-1a-32. The position is copied in 16+8 bytes. Kiln's earlier trace establishes signed 32.32 XYZ. | High for copies/hash and 24-byte signed XYZ layout, corroborated by current type reflection. Fixed-point scale should be checked against live coordinates. |
| UI row `+0x34/+0x40/+0x48` | Visibility and timestamp stores above; `0x31980f` clears +0x48 and `0x319897` writes a grouping code determined by tag comparisons. | High for stores; exact tag semantics deferred. |
| UI row `+0x35` | Legacy tag location. No established ownership contract for private row bytes. | Unsupported for use by this port. |

## Sites 3 and 4 · Marker-type lookup

**Function** `[0xd4b450, 0xd4b605)`. Win64 RCX points at a `0xa0` UI row. The routine reads row +0x30 as a type hash and +0x08 as a marker ID. The return in RAX is a borrowed type descriptor pointer returned by the tail resolver `0xeb66f0` (ECX hash, RDX type registry). Unwind ranges start at `d4b450`, `d4b488`, `d4b4ef`, `d4b4f7`, `d4b5d1` and `d4b5e3`. A mode check at `0xd4b47b` can select the original hash directly. The lookup also has separate cases for `0xa447cba3` and `0xafce0c5f`.

```asm
d4b48d  mov    ebx, [rsi+30h]       ; original type
...
d4b4ef  mov    ecx, [rsi+8]         ; marker id
d4b4f2  mov    ebp, 8ba7c122h      ; lore question mark
...
d4b514  mov    rcx, rax
d4b517  call   1251420
d4b51c  test   al, al
d4b51e  mov    ebx, 0c52e92e5h     ; side quest icon
d4b523  cmovne ebx, r14d            ; main quest icon a7cadc08h
d4b527  jmp    d4b558
...
d4b53a  call   d60e90               ; active quest lookup by id
d4b53f  test   rax, rax
d4b542  jne    d4b514               ; site 4
d4b544  mov    ecx, [rsi+8]
d4b547  call   d41a00               ; lore lookup by id
d4b54c  test   rax, rax
d4b54f  je     d4b558
d4b551  cmp    byte ptr [rax+8], dil
d4b555  cmove  ebx, ebp             ; site 3 (DIL is zero here)
d4b558  mov    rax, [rip+...]
```

- **Site 3.** The `cmove ebx,ebp` remains byte-identical. The old signature describes a separate compare against `[r8-0x34]`, an adjacent immediate and an unconditional jump. The current block compares at `[rax+0x08]`, loads the immediate earlier and falls through to the common suffix. A null lore lookup and a nonzero flag both leave the real type in place. The `0xafce0c5f` placeholder has its own path which can assign the lore hash at `0xd4b536`. **Confidence: high** for the replacement condition and consumed byte. The absolute layout of the old lore record and the completion flag name remain inferences.
- **Site 4.** The active lookup returns a pointer or null. Its implementation at `[d60e90,d60f5e)` checks quest flags/state and scans `0x50`-byte objectives matching the marker id before returning a pointer. The current `jne` displacement is `0xd0` to `d4b514`, replacing the old `0xc7` branch displacement. The fallthrough now reloads ECX, calls the lore helper and checks RAX. The legacy NOP would now send a successful quest lookup down the lore path. **Confidence: high** for location, control flow and main/side hash selection. The exact quest status enum names are inferred.
- **Common suffix.** `d4b575` and `d4b57f` test hint visibility and the original placeholder type. The following block conditionally reverts the selected rumor hash to the original hash when a filter entry is off (`d4b5bf–d4b5c6`). A shared type result can outlive the lookup. `[d4b380,d4b44f)` searches a 16-byte entry cache by marker ID at UI row +8, calls the lookup at `d4b3cd` on a miss and caches the returned descriptor. A renderer-side caller at `d099f6` uses this cache. An uncached caller at `cfda60` uses the same resolver. This scope prevents assuming that a global change to EBX or RAX is confined to drawing a single icon.

## Missing hint renderer and independent ABI changes

The old bar prologue still matches `0xcffb40`. Bar function range `[cffb40,cffd50)`, split at `cffc58` and `cffd28`. Win64 RCX is a span (`+0` data pointer, `+8` count), RDX points to options. The loop at `cffc90` loads each entry, places its pointer in RCX at `cffcc4` and builds a parameter block addressed by RDX. `cffce0` calls the missing function at `cff390`; the `cffb28` wrapper call independently reaches the same entry.

The row renderer spans `[cff390,cffad2)`. The entry unwind range is `[cff390,cff5bd)`; the return is in `[cffa8c,cffad2)`. The old prologue allocated `0x308` with a different save sequence. The current one saves RBP/RBX/RSI/RDI, allocates `0x2f8` and carries the options pointer in RSI and row pointer in RDI. It still tests `[rcx+0x1a] & 4` at `cff3a4`, reads row +0, +0x20 and +0x48, and sets AL to 0 or 1 at `cffab8/cffabc`. The caller consumes AL at `cffcf0`, so its observed return ABI is byte Boolean. The old mod declares a 64-bit return. At `cffd05` the bar advances the row offset by **0x50**. The original's `0x48` stride would misalign copied entries and omit the new trailing qword. **Confidence: high** for target, entry ABI and stride; hint construction and detailed options/layout semantics are deferred.

## Signature evidence

The catalog stores dedicated Kiln AOB strings. Each pattern is exact for this build. The scanner confirms the unique match, expected RVA, starting unwind record, and the listed relative edges and targets. Exact bytes preserve the disassembled memory offsets and instruction forms. The replication entry also verifies its association with the named ECS program and the FNV-1a contract of all descriptor access lists, masks, flags and interval. This is byte/edge verification of reviewed code. It does not infer instruction boundaries or prove data flow by itself.

| Anchor | What identifies it |
| --- | --- |
| `replication_entry`, `replication_iterator_setup` | Named descriptor and update-pointer link, access contract, RCX capture, stack setup, `0x70` iterator output, initializer/advance calls and the initial empty-loop branch. |
| `visibility_skip`, `replication_iterator_advance` | Null optional component, hidden-byte predicate, type GUID loads and fully checked back edge. |
| `position_and_default`, `marker_type_store`, `visibility_store` | Output copy width and offsets, default 2, hash storage and the alternative timestamp paths. |
| `marker_lookup_entry`, `marker_type_selection`, `rumor_hash_setup` | Scoped global registry walk, source hash read, separate special-case branch and lore/quest constants. |
| `quest_kind_selection`, `quest_and_lore` | Non-null branch into side/main hash selection, helper targets and the lore conditional move. |
| `hint_bar_entry`, `hint_bar_row_call` | Surviving prologue validated through the loop's call into the row, returning AL and advancing by `0x50`. |
| `hint_row_entry`, `hint_row_return` | New frame allocation, retained flag test, false branch target and explicit AL returns. |

## Kiln-native implementation decision

| Option | Current evidence and disposition |
| --- | --- |
| Repeat the four byte patches | Now locatable offline. The scheme alters stock admission and shared type/visibility behavior. Site 2 touches a record byte with no ownership contract. Single-range Gate writes do not provide a safe compare-and-commit transaction across these sites. |
| One hook that changes the iterator's output | Both iterator calls reach `0x9c8e30`, but both perform generic iteration and this callee services many programs. Call-site scoping could select the replication pair, but replacing the visibility pointer would change both admission and the downstream UI visibility/last-change read. The null-pointer shortcut would use a different timestamp. Pointing to a temporary component would need iterator lifetime, worker and interop proof and still publish a false discovery state to the shared UI. |
| Checked mid hooks reproducing the four changes | Possible to target the skip with register context and the type assignments independently. This would still admit stock interactive records and alter shared decisions. At site 1, changing ZF at the conditional branch or jumping after it also requires relocation-span and inbound-edge review. At site 2, changing only the stored byte after the copy does not resolve the shared-field problem. Functional staging alone cannot qualify these semantics. |
| Type resolver detour | A single mid hook at the common suffix or a checked typed entry hook could override both rumor icon substitutions in principle. It cannot observe site 1's skipped records. A global override feeds the entity-ID cache and other call sites. Return-address scoping would need a proven draw-only caller and care with cache hits, native tooltip and interaction classification. |
| **Read-only Kiln Before wrap of the named replication program** | `kiln.world.game_program_wrap` offers one logical boundary per slice. Resolve the live client program by name, require the expected update RVA and descriptor contract, find the declared components by name, and read through `game_slice_iterate` / `game_slice_slot`. Kiln restores the iteration position for vanilla. This captures hidden candidates and leaves the game's update, state and output intact, with no mod-installed executable detour. Kiln manages a single scheduler update-pointer wrap. |
| Own, read-only client ECS program | `register_program_world` can independently declare the same required/optional inputs with no write slots. This avoids wrapping a stock program and protects declared reads via the scheduler. It starts in the next client world and adds a scheduled program. Its candidate set and timing need comparison with the stock replication slices. A general copied ECS query is another possibility, but separately validated component snapshots do not give a whole-frame snapshot. |
| Read-only mid hook at the replication loop | At `0x319760` the iterator has produced the component pointers before any skip. One checked `mid2_checked` handler can observe that frame. It can leave GPRs, flags, continuation, game memory and all native rows intact. Downstream rendering can use Kiln's documented map viewport and UI facilities. This avoids native hit targets. Capture at both visible and hidden states can support deduplication and preserve the distinction between Hidden, Hint, Visible and Checked. This has stronger dependence on a private frame layout and a physical code detour than the supported wrap. |
| Publish captures via `kiln.markers.set_local` | Uses Kiln-owned session rows and may be adequate for a subset of icons. The public catalog restricts map-safe kinds and explicitly excludes fast-travel icons from map admission. Publishing existing POI identities as native rows would need a separate proof of stock interaction and list-capacity behavior. This is a reasonable reduced-scope option. |
| Static assets through public services | Existing assets cover terrain and other overlays. They cannot identify the current character's marker visibility, quest associations or moving/session-specific rows. Suitable as a separate presentation layer. |

The wrap and the mid-hook fallback capture before stock admission. Visible changes happen only in the mod's own presentation. A hidden fast-travel location can eventually be drawn as a locked visual with no vanilla record, tooltip action or travel request. Original rumor and quest markers remain game-owned. A replacement-style rumor presentation needs an independently tested draw-only suppression boundary or an explicit coexistence rule to avoid duplicate glyphs. Stock-map action handling and genuine discovery remain on the vanilla path.

### Preferred registration boundary

The earlier installed Kiln capability snapshot for this client hash reports `systems.wraps.client`, `world.programs.client`, `map.view` and `map.view.clip` available. A live wrap still needs the client world directory, an exact game-owned descriptor match, a slot view and a successful transition from PENDING to ACTIVE. On each world session validate those again. Require the exact program contract, check `update_rva == 0x319680`, resolve required and optional slots by name, and check reported type sizes before copying. The pinned reflection gives `MapMarker` size 40 with marker ID and type GUIDs at +0 and +16, `RenderTransform` size 176 with its first `WorldTransform` at +0, a 24-byte `WorldPosition` at the start, and `MapMarkerVisibilityState` size 24 with the state byte at +0 and timestamp at +8. Cross-check the optional-null policy and type sizes in a real wrapped slice. [Native world ABI](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/native/core/abi/services/kiln_world.h) · [Pinned program catalog](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/sigdb/programs/client/20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d.json)

A Before callback should return immediately while disabled. Once active, it can copy a bounded payload into mod-owned state and return so the registry runs vanilla automatically. Publish only complete epoch-scoped copies after client jobs finish. Client Pre and Post through `subscribe_world_tick` provide a candidate collection window, since Post follows completed client jobs. Gate the collector to that window and keep rendering the last complete snapshot on render-only frames. Clear results on session change and validate paused, unticked and world-transition behavior.

Registration is asynchronous. A successful API return supplies a PENDING handle. Use `game_wrap_info` to confirm activation and `game_world_session` to invalidate snapshots. On a failed stage, close admission and use `game_program_unwrap` / `game_wraps_release` before freeing resources. Kiln compares the live scheduler pointer before restoring it and refuses foreign originals. An earlier external runner, a foreign update slot, a missing slot view or an unsafe scope disables this feature. The wrap changes a scheduler pointer under Kiln ownership. It supplies no executable-byte transaction. [Wrap implementation](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/native/services/world/wraps.cpp)

### Qualification still required

- Confirm the client-only descriptor scope and worker completion boundary in a disposable session. At the capture point, verify the required component pointers, nullable cases, coordinate conversion and stable ID inputs on the pinned build. Copy fields while the iterator owns their lifetime. A solution also needs an epoch and a stable snapshot boundary for the first and last chunk, including frames with no simulation tick.
- Determine which candidates pass the native GUID, position and context filters beyond the visibility branch. A raw observer at the top of the loop also sees entries vanilla skips for unrelated reasons. Establish an allowlist of display-only POI kinds and test invalid, zero and duplicate IDs, inaccessible/dungeon markers, separate worlds and transient records.
- Verify the map viewport and clip on this build, qualify the game-to-overlay coordinate transform, and define icon/label and keyboard/controller behavior. Keep the stock cache and action list out of the path. For community-hosted or remote clients, prove that data is already present locally and that the layer produces no network messages.
- For the mid-hook fallback, validate the relocation span and control flow at the chosen hook target, including initial fallthrough and the loop back edge. At `0x319760` the first instruction is a five-byte frame load. A longer physical detour could include the null-branch path, so a five-byte estimate alone is insufficient. Check actual Kiln relocation and continuation behavior in a disposable lab. Exercise SEH/refusal, disabled callbacks, contention and world teardown before packaging.

### Installation and functional failure

Use the loader-supplied native owner, a client-only boot manifest with Gate generation 1, checked service prefixes and hook capability checks. Use `KilnApi.build_info` to require the reviewed executable hash and hooks-enabled policy. The build list in a native manifest is informational. `kiln.hooks.scan` must return `KILN_OK` and exactly one match at the approved RVA relative to the loaded image base. Verify `read_original` and `code_state` capabilities, read back the instructions and refuse managed, foreign and unknown code on the reviewed span. Compare displacements and field offsets with the build record. Complete inspection and state allocation before requesting any registrations. [Native loader](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/native/core/src/native_mods.cpp) · [Hook ABI](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/native/core/abi/services/kiln_hooks.h)

A checked mid hook exposes the current frame and register context and can be a strict pass-through before activation. An entry hook with a verified exact Win64 prototype can use `detour_typed_checked` and its validated frame continuation. That verifier checks an ABI descriptor, which is useful at a true entry and insufficient at an arbitrary interior instruction. Raw detours preserve full native signatures and offer a continuation and caller query, but the raw member has no checked variant in the pinned SDK. There is no reason to use an unchecked fallback here.

Even one hook should start inactive. If an overlay registration is also required, prepare its buffers and callbacks with the same inactive state. A viable order is preflight, prepare mod-owned resources, register pass-through callbacks, check every status and handle, then publish one release-store flag. Inactive mid handlers return without modifying any register or memory and inactive draw callbacks issue no draws. An inactive typed or raw detour, if used at another qualified boundary, must call the rest of the chain exactly once and preserve its return and side effects. Its continuation has to be available before the callback can observe it. Active callbacks acquire the flag and snapshot for their operation. A staged multi-hook handler design must not use one hook's active state as an assumption about a different invocation that began before activation.

On failed registration, keep the flag false, revoke successful mod registrations through their APIs, and return failure so the loader revokes its owner. Stop and drain any mod-owned publishing and keep callback state valid for in-flight handlers. A successfully installed physical detour can remain as a forwarding target after its last link is revoked. This meets the intended *functional* failure invariant once continuation and callback behavior are qualified. It does not restore executable bytes. A checked installation can refuse when threads cannot be inspected or stand in the overwritten range. Existing target chains can add links without that physical-install check. `code_state` is an observation and cannot reserve the target between checking it and installing. If the game has a prior Greeneye or other hook at the selected target, decline qualification. [Registry implementation](https://github.com/frostdev-ops/kiln/blob/2c4466f6feb5c60e31b57684261ccba2e77f8096/native/core/src/services/hooks_chain.cpp)

### Infrastructure, separately

The preferred wrap requires neither a private executable hook nor a batch patch API. For the mid-hook fallback, a checked expected-original install under the same code-registry lock would close the preflight-to-install race. A future stock-marker presentation service could cover draw-only rumor substitution and remove the need for separate overlay rendering. A transactional patch API would be relevant only if someone revisits the rejected multi-site write design. No changes to Kiln, alternate hook manager or raw game-memory/code writes are required by the proposed implementation.

## Offline validation and update workflow

Run in the existing `kiln-build` Distrobox from the feature worktree:

```sh
client="$HOME/.local/share/Steam/steamapps/common/Enshrouded/enshrouded.exe"
python3 compat/scan_client.py "$client"
python3 -m unittest discover -s tests -p test_client_compatibility.py -v
scan_dir=$(mktemp -d)
python3 compat/scan_client.py "$client" --sigdb > "$scan_dir/client.json"
python3 -B /path/to/pinned/kiln/tools/sigport/sigdb_check.py "$scan_dir/client.json" "$client"
```

The scanner reads the executable as data. It emits feature-by-feature offline status, verified RVAs, and runtime activation disabled. The normal exit codes are 0 for a reviewed build with all evidence verified, 1 for an unsupported build or failed evidence, and 2 for invalid input. Export mode emits the Kiln format-1 fragment only on success. Its three Kiln feature rows represent signature resolution alone. The hash and semantic evidence checks stay with this mod. A future runtime loader should use the corresponding owner-scoped fragment or scan the same AOB strings via `kiln.hooks` after build admission, and fail closed on a missing required runtime capability.

1. Keep this build record. On a game update, hash the read-only client, record its Steam build ID, PE timestamp and image size, and first confirm it is unsupported. Copy no game binary or profile data into this repository.
2. Reidentify candidate functions from control flow, names or data references, branch targets and callee roles. Compare instructions, argued register/stack layouts, unwind boundaries and fields. Use the prior reviewed build and Kiln's optional offline `sigport` for suggestions. Review generated changes against disassembly before accepting them.
3. Add a profile with the exact reviewed hash and new evidence. Prefer complete instructions. If a dedicated AOB needs variable displacement bytes, wildcard only those bytes and independently check the decoded target. Keep observed RVAs and exact field offsets as evidence. Document confidence and update the fixtures if the accepted control flow or failure cases change. Skip activation for features missing any requirement.
4. Run the scanner, synthetic fixtures, Kiln verifier and a previously validated client's regression when available. Validate relocation and inactive behavior in an isolated test profile before enabling coverage for a new build. Follow the [gameplay checklist](KILN-PORT-AUDIT.md#manual-gameplay-checklist-for-an-eventual-candidate) before producing package artifacts.

| Check in `kiln-build` | Result |
| --- | --- |
| SHA-256, Steam and PE identity | Matched the installed Steam client and the recorded Kiln identity. |
| Mod-owned scanner and Kiln's pinned `sigdb_check.py` | 16 unique anchors at the reviewed RVAs, contract `0xbb026310`, and three verified offline feature groups. |
| Synthetic PE fixtures | 16 passed, covering allowlist refusal, PE identity, uniqueness and overlap, backed executable scope, instruction/field drift, unwind boundaries, branch destinations, program contract and update-pointer drift, and fragment refusal. |
| Existing C++ regressions rerun | Filter-notice and HD-pool binaries passed. Original patch scanner still reproduced misses at 1, 3 and 4, with site 2's private-memory round trip passing. |
| Legacy render scanner rerun | All six terrain/opacity signatures and the hint bar matched. Expected failure at the old `one` signature. |
| Native DLL, deployment and gameplay | Pending capture and presentation qualification. No native DLL, manifest, ZIP or package checksums produced. |

The original code remains under the repository's [MIT license and Greeneye attribution](../LICENSE). The compatibility records come from the current client and can be maintained here using the pinned Kiln SDK contracts and the above offline workflow.
