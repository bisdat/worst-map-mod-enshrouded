# Agent instructions

## Repository scope

This repository is `bisdat/worst-map-mod-enshrouded`, the Worst Map fork for Kiln. Verify the checkout, branch and remote before editing or publishing. Preserve unrelated changes and use an isolated worktree for implementation.

Treat upstream Worst Map and Kiln repositories as read-only unless the owner explicitly authorises an upstream write. Scope authorised pushes and releases to this fork.

## Build and verification

Use the checked-in target configuration and checksum-verified Kiln inputs. Use the existing `kiln-build` Distrobox for checks that require a local Enshrouded installation. The [release guide](RELEASING.md) records supported versions and commands.

Use scratch hosts for automated launch checks. Changes to installed game files, Steam launch options, normal Kiln profiles or compatibility rules require separate owner authorisation. The package must run through Kiln’s built-in Greeneye host with a normal Steam launch and without a standalone Greeneye loader.

Report portable tests, packaged scratch-host tests and owner gameplay results separately. Identify checks that remain unverified.

## Releases

Build one candidate ZIP and record its source commit, Actions run ID and SHA-256. The owner gameplay-tests that ZIP. Push a release tag only with explicit owner approval for that candidate.

The tag workflow publishes the approved ZIP and verifies the published checksum. Missing or mismatched metadata or bytes must stop publication. Treat existing tags and release assets as immutable unless the owner explicitly authorises a repair.

See the [release guide](RELEASING.md) for candidate builds, acceptance, tag annotations and recovery.
