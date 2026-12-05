import unittest

from kiln_report import PIN, report


def release(tag, day, body="", draft=False):
    return dict(tag_name=tag, published_at=f"2026-12-{day:02}T00:00:00Z",
                id=day, body=body, draft=draft)


class ReportTests(unittest.TestCase):
    def test_current_pin_and_later_draft(self):
        text = report([release("v9-draft", 9, draft=True), release(PIN, 5)], self.fail)
        self.assertIn("latest release matches the pin", text)

    def test_intermediate_note_and_latest_source(self):
        releases = [release("v1-dev.22", 7, "Server windows wrap."), release(PIN, 5),
                    release("v1-dev.21", 6, "Changed Greeneye host rollback.")]
        diff = dict(status="ahead", ahead_by=2, behind_by=0,
                    files=[dict(filename="native/core/abi/kiln_render.h")])
        text = report(releases, lambda path: diff)
        for fragment in ("Greeneye host rollback", "kiln_render.h", "Rendering and resource lifetime",
                         "v1-dev.21", "v1-dev.22", "without a keyword match"):
            self.assertIn(fragment, text)
        self.assertNotIn("### Map and HUD", text)

    def test_missing_baseline_fails(self):
        with self.assertRaises(ValueError):
            report([], self.fail)
