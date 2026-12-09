"""Offline tag, Actions artifact and retry checks. No Git refs or releases are created."""
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

import publish as pub
from inputs import digest
from package import DLL, PREFIX, REPO


class UpstreamNotesTests(unittest.TestCase):
    @patch.object(pub, "pages")
    @patch.object(pub.subprocess, "check_output")
    def test_published_ancestor_and_candidate_tree(self, git, pages):
        tags = ["v1.2.8-kiln.1", "v1.2.9-kiln.1", "v1.2.9-kiln.2", "v1.2.10-kiln.1"]
        pages.return_value = [[dict(tag_name=tags[2], draft=True),
                               dict(tag_name=tags[1], draft=False)],  # unrelated branch
                              [dict(tag_name=tags[0], draft=False)]]
        git.side_effect = ["\n".join([tags[0], tags[2], tags[3]]),
                           "changelog-1.2.10.txt\nchangelog-1.2.8.txt\nchangelog-1.2.9.txt\nother",
                           b"nine", b"ten"]
        notes = pub.upstream_notes(tags[3], "candidate")
        self.assertIn("### 1.2.9\n\nnine\n\n### 1.2.10\n\nten", notes)
        self.assertIn(tags[0] + "..." + tags[3], notes)
        self.assertEqual(git.call_args.args[0], ["git", "show", "candidate:dist/nexus/changelog-1.2.10.txt"])

    @patch.object(pub, "pages")
    @patch.object(pub.subprocess, "check_output")
    def test_first_release_and_kiln_only_revision(self, git, pages):
        previous = "v1.3.62-kiln.1"
        pages.return_value = [[]]
        git.side_effect = ["", "changelog-1.3.61.txt\nchangelog-1.3.62.txt", b"current"]
        self.assertEqual(pub.upstream_notes(previous, "candidate"), "## Upstream changes\n\n### 1.3.62\n\ncurrent")
        pages.return_value = [[dict(tag_name=previous, draft=False)]]
        git.side_effect = [previous]
        self.assertEqual(pub.upstream_notes("v1.3.62-kiln.2", "candidate"), "")


class ApprovalTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.tag = "v1.2.3-kiln.9"
        self.commit = "a" * 40
        self.bundle = self.root / f"Worst-Map-{self.tag}.zip"
        self.manifest = dict(version=self.tag[1:], id=PREFIX[:-1], dll=DLL, side="client", api=2)
        self.run = dict(workflow_id=42, path=pub.WORKFLOW, head_sha=self.commit, head_branch="main",
                        event="push", status="completed", conclusion="success", id=12, run_attempt=2,
                        repository=dict(full_name=REPO), head_repository=dict(full_name=REPO))
        self.ref = dict(type="tag", sha="b"*40)
        self.artifact = dict(id=13, name="worst-map-candidate-12-2", expired=False)
        self.assets = []
        self.release = None
        self.hidden_draft_reads = 0
        self.dl = self.root / "download"
        self.dl.mkdir()
        self.write_artifact()
        notes = patch.object(pub, "upstream_notes", return_value="## Upstream changes\n\nMap fixes")
        self.notes = notes.start()
        self.addCleanup(notes.stop)
        for name in ("api", "pages", "download", "gh"):
            patcher = patch.object(pub, name, side_effect=getattr(self, name))
            m = patcher.start()
            self.addCleanup(patcher.stop)
            if name == "gh":
                self.mutations = m

    def write_artifact(self):
        with ZipFile(self.bundle, "w") as z:
            z.writestr(PREFIX+"mod.json", json.dumps(self.manifest))
        self.sha = digest(self.bundle)
        self.message = f"Approved\n\nCandidate-Run: 12\nCandidate-Attempt: 2\nZIP-SHA256: {self.sha}\n"
        p = dict(repository=REPO, workflow=pub.WORKFLOW, source_commit=self.commit, run_id="12",
                 run_attempt="2", version=self.tag[1:], zip_sha256=self.sha, game="27093864",
                 kiln="0.2.0-dev.32.20", inputs={"test": "pin"}, toolchain={"test": "fixture"})
        with ZipFile(self.root/"outer", "w") as z:
            z.write(self.bundle, self.bundle.name)
            z.writestr(self.bundle.name+".sha256", f"{self.sha}  {self.bundle.name}\n")
            z.writestr("provenance.json", json.dumps(p))

    def api(self, path):
        return {"git/ref/tags/"+self.tag: {"object": self.ref},
                "git/tags/"+"b"*40: dict(tag=self.tag, object=dict(type="commit", sha=self.commit),
                                          message=self.message),
                "actions/workflows/candidate.yml": dict(path=pub.WORKFLOW, id=42),
                "actions/runs/12/attempts/2": self.run}[path]

    def pages(self, path):
        if path.startswith("actions/runs/12/artifacts?"):
            return [dict(artifacts=[self.artifact])]
        if path.startswith("releases?"):
            if self.release and self.release["draft"] and self.hidden_draft_reads:
                self.hidden_draft_reads -= 1
                return [[]]
            return [[self.release] if self.release else []]
        self.assertEqual(path, "releases/7/assets?per_page=100")
        return [self.assets]

    def download(self, path, dest):
        if path == "actions/artifacts/13/zip":
            shutil.copyfile(self.root/"outer", dest)
        else:
            shutil.copyfile(self.root/path.split("/")[-1], dest)

    def gh(self, *args):
        self.assertEqual(args[0], "release")
        if args[1] == "create":
            body = args[args.index("--notes-file")+1].read_text() if "--notes-file" in args else ""
            self.release = dict(id=7, tag_name=self.tag, draft=True, prerelease=True, body=body)
        elif args[1] == "upload":
            path = args[3]
            number = len(self.assets) + 1
            self.assets.append(dict(id=number, state="uploaded", name=path.name))
            shutil.copyfile(path, self.root/str(number))
        elif args[1] == "edit":
            if "--notes-file" in args:
                self.release["body"] = args[args.index("--notes-file")+1].read_text()
            self.release["draft"] = False
        else:
            self.fail(args)

    def resolve(self):
        return pub.accepted(self.tag, self.dl)

    def test_dry_run(self):
        files, ref = self.resolve()
        pub.publish(self.tag, files, ref, self.dl, True)
        self.mutations.assert_not_called()

    def test_identity(self):
        for key, bad in dict(head_sha="c"*40, path=".github/workflows/other.yml", workflow_id=99,
                             event="pull_request", conclusion="failure", head_branch="dev",
                             run_attempt=1, head_repository=dict(full_name="other/fork")).items():
            with self.subTest(key=key), patch.dict(self.run, {key: bad}), self.assertRaises(ValueError):
                self.resolve()

    def test_changed_approval(self):
        with self.assertRaisesRegex(ValueError, "changed after dry run"):
            pub.accepted(self.tag, self.dl, expected_object="f"*40)

    def test_provenance_commit(self):
        files, _ = self.resolve()
        p = json.loads(files[2].read_bytes())
        p["source_commit"] = "c"*40
        files[2].write_text(json.dumps(p))
        with self.assertRaisesRegex(ValueError, "source_commit"):
            pub.verify_files(files[0].parent, self.tag, self.commit, "12", "2", self.sha)

    def test_version(self):
        self.manifest["version"] = "9.9.9-kiln.9"
        self.write_artifact()
        with self.assertRaisesRegex(ValueError, "manifest version"):
            self.resolve()

    def test_digest(self):
        self.message = self.message.replace(self.sha, "0"*64)
        with self.assertRaisesRegex(ValueError, "ZIP digest"):
            self.resolve()

    def test_missing_expired_lightweight_duplicate(self):
        for changed in ({"expired": True}, {"name": "unapproved"}):
            with patch.dict(self.artifact, changed), self.assertRaisesRegex(ValueError, "expired"):
                self.resolve()
        with patch.dict(self.ref, type="commit"), self.assertRaisesRegex(ValueError, "lightweight"):
            self.resolve()
        self.message += "Candidate-Run: 99\n"
        with self.assertRaisesRegex(ValueError, "Candidate-Run"):
            self.resolve()

    @patch("time.sleep")
    def test_delayed_draft_visibility(self, sleep):
        files, ref = self.resolve()
        self.hidden_draft_reads = 2
        pub.publish(self.tag, files, ref, self.dl, False)
        self.assertEqual(sleep.call_count, 2)
        self.assertEqual([c.args[1] for c in self.mutations.call_args_list],
                         ["create", "upload", "upload", "upload", "edit"])
        self.assertFalse(self.release["draft"])
        self.assertIn("Map fixes", self.release["body"])
        self.assertIn(self.sha, self.release["body"])

    @patch("time.sleep")
    def test_draft_visibility_timeout(self, sleep):
        files, ref = self.resolve()
        self.hidden_draft_reads = 100
        with self.assertRaisesRegex(ValueError, "draft.*visible"):
            pub.publish(self.tag, files, ref, self.dl, False)
        self.assertGreater(sleep.call_count, 0)
        self.assertEqual([c.args[1] for c in self.mutations.call_args_list], ["create"])

    def test_resume_and_conflict(self):
        files, ref = self.resolve()
        self.gh("release", "create")
        self.gh("release", "upload", self.tag, files[0])
        pub.publish(self.tag, files, ref, self.dl, False)
        self.assertEqual([c.args[1] for c in self.mutations.call_args_list], ["upload", "upload", "edit"])
        self.assertEqual(self.release["body"].count("Map fixes"), 1)
        self.mutations.reset_mock()
        pub.publish(self.tag, files, ref, self.dl, False)
        (self.root/"1").write_bytes(b"conflicting bytes")
        with self.assertRaisesRegex(ValueError, "asset differs"):
            pub.publish(self.tag, files, ref, self.dl, False)
        self.mutations.assert_not_called()
