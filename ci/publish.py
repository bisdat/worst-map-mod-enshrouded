"""Verify an annotated approval against Actions, then finish an immutable prerelease."""
import argparse
import json
import os
import re
import subprocess
import tempfile
import time
from pathlib import Path
from zipfile import ZipFile

from inputs import digest, require
from package import PREFIX, REPO, VERSION, manifest_version

WORKFLOW = ".github/workflows/candidate.yml"
API = f"repos/{REPO}"


def gh(*args):
    return subprocess.check_output(["gh", *map(str, args)])


def api(path):
    return json.loads(gh("api", f"{API}/{path}"))


def pages(path):
    return json.loads(gh("api", "--paginate", "--slurp", f"{API}/{path}"))


def download(path, dest):
    headers = ["-H", "Accept: application/octet-stream"] if path.startswith("releases/assets/") else []
    with dest.open("wb") as stream:
        subprocess.run(["gh", "api", *headers, f"{API}/{path}"],
                       stdout=stream, check=True)


def approval(tag, obj):
    require(re.fullmatch("v" + VERSION, tag), "invalid release tag")
    require(obj["tag"] == tag and obj["object"]["type"] == "commit", "tag must annotate a commit")
    commit = obj["object"]["sha"]
    require(re.fullmatch("[0-9a-f]{40}", commit), "invalid tag commit")
    fields = []
    for label, pattern in [("Candidate-Run", "[1-9][0-9]*"), ("Candidate-Attempt", "[1-9][0-9]*"),
                           ("ZIP-SHA256", "[0-9a-f]{64}")]:
        values = re.findall("^" + label + r":(.*)$", obj["message"], re.MULTILINE)
        require(len(values) == 1 and re.fullmatch(" " + pattern, values[0]), f"invalid {label}")
        fields.append(values[0].strip())
    return commit, *fields


def check_run(info, workflow_id, commit, run, attempt):
    expected = dict(workflow_id=workflow_id, path=WORKFLOW, head_sha=commit, head_branch="main",
                    event="push", status="completed", conclusion="success", id=int(run),
                    run_attempt=int(attempt))
    for key, value in expected.items():
        require(info[key] == value, f"candidate run {key} mismatch")
    for field in ("repository", "head_repository"):
        require(info[field]["full_name"] == REPO, f"candidate {field} mismatch")


def verify_files(directory, tag, commit, run, attempt, sha):
    bundle = directory / f"Worst-Map-{tag}.zip"
    sidecar = directory / (bundle.name + ".sha256")
    provenance = directory / "provenance.json"
    require(set(directory.iterdir()) == {bundle, sidecar, provenance}, "unexpected candidate files")
    require(digest(bundle) == sha, "approved ZIP digest mismatch")
    require(sidecar.read_bytes() == f"{sha}  {bundle.name}\n".encode(), "checksum sidecar mismatch")
    with ZipFile(bundle) as z:
        require(z.testzip() is None and z.namelist().count(PREFIX+"mod.json") == 1, "invalid ZIP")
        require(manifest_version(z.read(PREFIX+"mod.json")) == tag[1:], "manifest version mismatch")
    p = json.loads(provenance.read_bytes())
    for key, value in dict(repository=REPO, workflow=WORKFLOW, source_commit=commit, run_id=run,
                           run_attempt=attempt, version=tag[1:], zip_sha256=sha).items():
        require(p[key] == value, f"provenance {key} mismatch")
    require(all(p.get(k) for k in ("game", "kiln", "inputs", "toolchain")), "incomplete provenance")
    return [bundle, sidecar, provenance]


def accepted(tag, temp, expected_object=None):
    require(re.fullmatch("v" + VERSION, tag), "invalid release tag")
    ref = api("git/ref/tags/" + tag)["object"]
    require(ref["type"] == "tag", "lightweight tag has no approval")
    if expected_object is not None:
        require(ref["sha"] == expected_object, "tag changed after dry run")
    commit, run, attempt, sha = approval(tag, api("git/tags/" + ref["sha"]))
    event_sha = os.environ.get("APPROVAL_EVENT_SHA")
    if event_sha:
        require(event_sha in (ref["sha"], commit), "approval differs from pushed ref")
    wf = api("actions/workflows/candidate.yml")
    require(wf["path"] == WORKFLOW, "candidate workflow path")
    check_run(api(f"actions/runs/{run}/attempts/{attempt}"), wf["id"], commit, run, attempt)
    name = f"worst-map-candidate-{run}-{attempt}"
    artifacts = [a for page in pages(f"actions/runs/{run}/artifacts?per_page=100")
                 for a in page["artifacts"] if a["name"] == name]
    require(len(artifacts) == 1 and not artifacts[0]["expired"], "candidate absent, ambiguous or expired")
    outer = temp / "artifact.zip"
    download(f"actions/artifacts/{artifacts[0]['id']}/zip", outer)
    directory = temp / "candidate"
    directory.mkdir()
    with ZipFile(outer) as z:
        bundle = f"Worst-Map-{tag}.zip"
        require(sorted(z.namelist()) == sorted([bundle, bundle+".sha256", "provenance.json"]),
                "unexpected Actions artifact layout")
        z.extractall(directory)
    return verify_files(directory, tag, commit, run, attempt, sha), ref


def existing(tag):
    matches = [r for page in pages("releases?per_page=100") for r in page if r["tag_name"] == tag]
    require(len(matches) <= 1, "ambiguous release")
    return matches[0] if matches else None


def upstream_notes(tag, commit):
    """Read the candidate tree, even when the publisher is running newer code from main."""
    def version(name):
        return tuple(map(int, re.findall(r"[0-9]+", name)))

    current = version(tag)
    ancestors = set(subprocess.check_output(
        ["git", "tag", "--merged", commit, "--list", "v*-kiln.*"], text=True).splitlines())
    previous = max((r["tag_name"] for page in pages("releases?per_page=100") for r in page
                    if not r["draft"] and r["tag_name"] in ancestors
                    and re.fullmatch("v" + VERSION, r["tag_name"]) and version(r["tag_name"]) < current),
                   key=version, default=None)
    lower = version(previous)[:3] if previous else None
    upper = current[:3]
    if lower == upper:
        return ""

    names = subprocess.check_output(
        ["git", "ls-tree", "--name-only", commit + ":dist/nexus"], text=True).splitlines()
    sections = ["## Upstream changes"]
    for name in sorted(names, key=version):
        match = re.fullmatch(r"changelog-([0-9]+[.][0-9]+[.][0-9]+)[.]txt", name)
        if not match:
            continue
        number = version(name)
        if number > upper or (lower and number <= lower) or (lower is None and number != upper):
            continue
        body = subprocess.check_output(["git", "show", f"{commit}:dist/nexus/{name}"]).decode("utf-8-sig").strip()
        if body:
            sections.extend([f"### {match[1]}", body])
    if previous:
        sections.append(f"[Full changes since {previous}](https://github.com/{REPO}/compare/{previous}...{tag})")
    return "\n\n".join(sections) if len(sections) > 1 else ""


def compare(release, files, temp):
    require(release["prerelease"], "existing release is not a prerelease")
    expected = {p.name: p for p in files}
    for page in pages(f"releases/{release['id']}/assets?per_page=100"):
        for asset in page:
            name = asset["name"]
            require(name in expected and asset["state"] == "uploaded", f"conflicting asset: {name}")
            fetched = temp / "downloaded"
            download(f"releases/assets/{asset['id']}", fetched)
            require(digest(fetched) == digest(expected.pop(name)), f"existing asset differs: {name}")
    return list(expected.values())


def publish(tag, files, ref, temp, dry_run):
    release = existing(tag)
    missing = compare(release, files, temp) if release else files
    require(not release or release["draft"] or not missing, "published release incomplete")
    require(api("git/ref/tags/" + tag)["object"] == ref, "approval tag changed")
    if not release or release["draft"]:
        p = json.loads(files[2].read_bytes())
        provenance = (f"Approved candidate from {p['source_commit']} for Enshrouded {p['game']} "
                      f"and Kiln {p['kiln']}. ZIP SHA-256: {digest(files[0])}")
        changes = upstream_notes(tag, p["source_commit"])
        notes = temp / "release-notes.md"
        notes.write_text((changes + "\n\n" if changes else "") + provenance, encoding="utf-8")
    if dry_run:
        print("Dry run passed:", tag, digest(files[0]))
        return
    if not release:
        gh("release", "create", tag, "--repo", REPO, "--verify-tag", "--draft", "--prerelease",
           "--title", f"Worst Map {tag}", "--notes-file", notes)
        release = existing(tag)
        # The release list can lag a successful draft creation.
        for delay in (1, 2, 4, 8, 16):
            if release is not None:
                break
            time.sleep(delay)
            release = existing(tag)
        require(release is not None, f"created draft for {tag} still not visible; retry the publishing job")
        require(release["draft"], "expected a draft after release creation")
        missing = compare(release, files, temp)
    if release["draft"]:
        for path in missing:
            gh("release", "upload", tag, path, "--repo", REPO)
        require(not compare(release, files, temp), "incomplete draft")
        edit_notes = []
        body = release.get("body") or ""
        if changes and changes not in body:
            notes.write_text(changes + "\n\n" + (body or provenance), encoding="utf-8")
            edit_notes = ["--notes-file", notes]
        gh("release", "edit", tag, "--repo", REPO, "--draft=false", "--prerelease", *edit_notes)
    final = existing(tag)
    require(final and not final["draft"] and not compare(final, files, temp), "final download verification")
    print("Verified published ZIP:", digest(files[0]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("tag")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--expected-object", help="tag object observed by the read-only job")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        temp = Path(folder)
        files, ref = accepted(args.tag, temp, args.expected_object)
        publish(args.tag, files, ref, temp, args.dry_run)
        if args.dry_run and os.environ.get("GITHUB_OUTPUT"):
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
                print("tag_object=" + ref["sha"], file=output)
