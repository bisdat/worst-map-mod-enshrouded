# Worst Map release guide

The release source is `main` in `bisdat/worst-map-mod-enshrouded`. The supported pair is Enshrouded client **27093864** and Kiln with the required Greeneye and render contracts (build SDK **0.2.0-dev.32.20**, qualification targets **dev.32.20** and **dev.32.22**). See [native compatibility](KILN-COMPATIBILITY.md). The [package notes](KILN-RELEASE.md) cover installation, the short gameplay retest and known limitations. The [repository policy](AGENTS.md) covers authorisation.

## Build and qualify a candidate

1. Prepare a fresh, unused version in `mod.json` and update the package notes. The existing `v1.3.58-kiln.1` tag and load-fix assets are already released. Changes to the map data require reviewing the inventory fingerprint in `ci/package.py` against the intended content.
2. Open the change for review. Pull requests run the portable suites on Linux. A trusted push to the fork's `main` runs those suites, then builds the Windows x64 release DLL with LLVM, the MSVC SDK and the shared release flags in `ci/release.rsp`. Both Kiln downloads are checked against the SHA-256 pins in `ci/inputs.py`. CI checks every member of the standalone ZIP against the source layout, all 1,859 map assets, the PE entry point and the Greeneye exports.
3. The official scratch executable runs the DLL extracted from the ZIP with the experiment variable removed. The DLL must connect to the runtime’s actual Greeneye provider, log the scratch core version, decline the unsupported executable and leave the original bytes intact. A separate DLL compiled from the fork's activation fixture exercises acceptance, retirement, write/flush refusal, panel refusal, late rejection and rejected replacement. It substitutes target observations, private marker storage, native renderer operations and frame samples. Successful startup of the **packaged** DLL on the supported game requires gameplay.
4. Run installed-client qualification in the existing `kiln-build` Distrobox from the candidate source checkout. The local checks read the game executable and texture index. The optional full-panel scratch case uses copied client sections to exercise the load fix. Run the commands below inside `distrobox enter kiln-build`, with the game closed. The scratch prefix and build products stay in a temporary directory.

```bash
set -eu
game="$HOME/.local/share/Steam/steamapps/common/Enshrouded"
tmp=$(mktemp -d)
python3 ci/inputs.py "$tmp/cache" "$tmp/native"
python3 ci/inputs.py "$tmp/cache" "$tmp/native22" --version 0.2.0-dev.32.22
bash ci/portable.sh "$tmp/native"
bash ci/local-client.sh "$game"
python3 ci/build.py "$tmp/native" "$tmp/win" --xwin "$HOME/.cache/cargo-xwin/xwin"
# Use the ZIP downloaded from Actions in the next section.
: "${APPROVED_ZIP:?set to the absolute path of the downloaded candidate}"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$HOME/.local/share/Steam"
export STEAM_COMPAT_DATA_PATH="$tmp/proton" WINEDEBUG=-all
mkdir -p "$STEAM_COMPAT_DATA_PATH"
export WM_FIXTURE_CLIENT="Z:${game//\//\\}\\enshrouded.exe"
for provider in "$tmp/native" "$tmp/native22"; do
  python3 ci/scratch.py "$provider" "$tmp/win" "$APPROVED_ZIP" --full-panel \
    --proton "$STEAM_COMPAT_CLIENT_INSTALL_PATH/steamapps/common/Proton 10.0/proton"
done
```

## Download and gameplay-test

Set `RUN` and `ATTEMPT` to the successful **Worst Map candidate** push run and attempt. Run the following in Bash from the fork checkout. Preserve the three downloaded files together.

```bash
set -eu
repo=bisdat/worst-map-mod-enshrouded
: "${RUN:?set the candidate run ID}" "${ATTEMPT:?set the run attempt}"
candidate=$(mktemp -d)
gh run download "$RUN" -R "$repo" -n "worst-map-candidate-$RUN-$ATTEMPT" -D "$candidate"
commit=$(jq -er .source_commit "$candidate/provenance.json")
version=$(jq -er .version "$candidate/provenance.json")
tag="v$version"
zip="Worst-Map-$tag.zip"
(cd "$candidate" && sha256sum -c "$zip.sha256")
sha=$(sha256sum "$candidate/$zip" | cut -d' ' -f1)
jq -e --arg sha "$sha" --arg run "$RUN" --arg attempt "$ATTEMPT" \
  '.zip_sha256 == $sha and .run_id == $run and .run_attempt == $attempt' "$candidate/provenance.json"
export APPROVED_ZIP="$candidate/$zip"
```

The owner imports this ZIP into an isolated Kiln profile and follows the [gameplay retest](KILN-RELEASE.md). Record the run, attempt, commit, digest and gameplay result together. Controller Map Key access remains limited. Clean exit with all frames completed leaves GPU-pending teardown unverified.

## Approve and publish

After explicit owner approval of that exact digest, use the variables above. Confirm the fork URL and push only the new annotated tag. The second tag message is machine-read approval metadata.

```bash
git remote get-url --push origin
git tag -a "$tag" "$commit" -m "Gameplay approved Worst Map $tag" \
  -m "$(printf 'Candidate-Run: %s\nCandidate-Attempt: %s\nZIP-SHA256: %s' "$RUN" "$ATTEMPT" "$sha")"
git push "https://github.com/$repo.git" "refs/tags/$tag:refs/tags/$tag"
```

The read-only job resolves the annotation and verifies the successful candidate workflow, repository, push branch, attempt, peeled commit, ZIP bytes, manifest version and provenance. Release notes use the candidate commit’s upstream changelogs in numeric version order, starting after the highest earlier published Kiln version in its Git history. The first release uses its own upstream version. A Kiln-only revision omits the upstream section.

The publisher repeats verification, stages a GitHub prerelease, compares uploaded files, publishes and downloads all three assets for a final byte check. Retry the same publishing run after a transient failure. Matching draft assets can be reused. An incomplete published release, extra asset or differing bytes require owner review.

Candidates have a requested retention of **30 days**, subject to repository retention limits and manual deletion. Download promptly and complete gameplay and tagging before expiry. An expired or deleted Actions artifact blocks publication even when a local copy survives. Before tagging, a fresh trusted build needs its own run metadata, gameplay test and approval. If the tag already exists, preserve it and prepare a new, unused version for that process. Never substitute a rebuild under the old approval.

For a read-only check of an existing approval, run `python3 ci/publish.py "$tag" --dry-run` with GitHub CLI credentials that can read this fork's Actions artifacts. Offline publication tests use simulated GitHub responses. Real runner permissions, retention, uploads and release downloads are exercised by hosted Actions.

## Weekly Kiln update report

Every Monday at 09:17 UTC, the [weekly workflow](https://github.com/bisdat/worst-map-mod-enshrouded/actions/workflows/weekly-kiln.yml) compares the target in `ci/inputs.py` with the most recently published Kiln release, including prereleases. Open the run summary for upstream evidence and suggested Worst Map checks. Use **Run workflow** for an on-demand report.

The report reads intervening release notes and compares changed source paths from the pin to the latest tag. Keyword matches are prompts for review. The workflow has read-only access and makes no changes to the target or packages.
