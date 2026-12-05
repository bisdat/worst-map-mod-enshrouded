"""Summarize upstream Kiln releases for Worst Map qualification."""
import json
import re
import subprocess
from urllib.parse import quote

from inputs import GAME, KILN

UPSTREAM = "frostdev-ops/kiln"
WEB = f"https://github.com/{UPSTREAM}"
PIN = f"v{KILN}"
# Each rule can match upstream notes or a changed source path.
CHECKS = [
    ("Greeneye host and hooks", r"greeneye|hot.reload|kiln[._]hooks|native/plugins/compat/|hook ownership",
     "Exercise startup, refusal, rejected replacement and marker restoration in the scratch host."),
    ("Rendering and resource lifetime", r"gpu|frame clock|kiln[._]render|native/services/ui/|image registry|allocator|graphics device",
     "Check tile uploads and frame completion, then leave the world and exit with the terrain minimap visible."),
    ("Map and HUD", r"mini.?map|world map|map (projection|marker|icon|layout)|terrain imagery|fog.of.war|explored pins|road tiles",
     "Check road alignment at several zoom levels, Explored pins, and minimap imagery and heading."),
    ("Controller and input", r"controller|gamepad|kiln[._]input|native/services/input/",
     "Check Map Key navigation, Find, Back/B and right-stick interactions in an isolated profile."),
    ("Game and native ABI", r"native/core/abi/|game (build|bindings?)|client executable|signature scan|breaking change",
     "Review ABI and provider fingerprints and run installed-client qualification before any compatibility claim."),
]


def api(path, *options):
    command = ["gh", "api", f"repos/{UPSTREAM}/{path}", *options]
    return json.loads(subprocess.check_output(command))


def link(tag):
    return f"[{tag}]({WEB}/releases/tag/{quote(tag, safe='')})"


def report(releases, comparison):
    published = sorted((r for r in releases if r["published_at"] and not r["draft"]
                        and re.fullmatch(r"v?\d[\w.+-]*", r["tag_name"])),
                       key=lambda r: (r["published_at"], r["id"]))
    tags = [r["tag_name"] for r in published]
    start = tags.index(PIN)  # Missing pin or upstream API errors must fail the job.
    latest = tags[-1]
    lines = ["# Weekly Kiln update", "", f"Worst Map targets Enshrouded {GAME} and {link(PIN)}.",
             f"Most recently published Kiln release (including prereleases): {link(latest)} "
             f"({published[-1]['published_at'][:10]} UTC).", ""]
    if latest == PIN:
        return "\n".join(lines + ["The latest release matches the pin. No newer release needs qualification."])

    pair = f"{quote(PIN, safe='')}...{quote(latest, safe='')}"
    diff = comparison("compare/" + pair)
    files = diff["files"]
    paths = [f[k] for f in files for k in ("filename", "previous_filename") if k in f]
    lines.extend([f"[Upstream source comparison]({WEB}/compare/{pair}) "
                  f"({diff['status']}, {diff['ahead_by']} commits ahead, {diff['behind_by']} behind).",
                  "", "## Changes worth testing", ""])
    if len(files) >= 300:
        lines.extend(["GitHub's changed-file list reached its 300-file limit. Review the full diff locally.", ""])
    changes = published[start + 1:]
    unflagged = []
    for r in changes:
        if not any(re.search(pattern, r["body"] or "", re.I) for _, pattern, _ in CHECKS):
            unflagged.append(link(r["tag_name"]))
    flagged = False
    for title, pattern, test in CHECKS:
        rx = re.compile(pattern, re.I)
        evidence = []
        for r in changes:
            line = next((s.strip() for s in (r["body"] or "").splitlines() if rx.search(s)), "")
            if line:
                match = rx.search(line)
                excerpt = line[max(0, match.start()-60):match.end()+110]
                evidence.extend([f"- Release notes for {link(r['tag_name'])}", "", "      " + excerpt, ""])
        hits = [p for p in paths if rx.search(p)]
        if hits:
            evidence.extend([f"- Matching source paths ({len(hits)}, showing up to three)", "",
                             *["      " + p.replace("\n", " ") for p in hits[:3]], ""])
        if evidence:
            flagged = True
            lines.extend([f"### {title}", "", *evidence, f"Suggested check: {test}", ""])
    if not flagged:
        lines.extend(["No matching release-note or source-path signals. Review the upstream comparison for omissions.", ""])
    if unflagged:
        lines.extend(["Release notes without a keyword match: " + ", ".join(unflagged) + ".", ""])
    lines.append("These are review leads. A newer runtime still needs separate qualification and gameplay testing.")
    return "\n".join(lines)


if __name__ == "__main__":
    releases = api("releases?per_page=100", "--paginate", "--slurp", "--jq",
                   "[.[][] | {tag_name, published_at, draft, id, body}]")
    print(report(releases, api))
