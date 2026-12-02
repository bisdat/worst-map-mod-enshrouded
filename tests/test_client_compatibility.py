"""Synthetic PE fixtures for the mod-owned compatibility scanner."""
import copy
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from compat.scan_client import ClientImage, scan, sigdb_fragment


TEXT_RAW = 0x200
PDATA_RAW = 0x300
RDATA_RAW = 0x400
IMAGE_BASE = 0x140000000
ENTRY = bytes.fromhex("80 79 00 00 74 06 8b 41 08")
INDEPENDENT = bytes.fromhex("40 53 48 83 ec 20")


def fixture():
    data = bytearray(0x600)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x40)
    data[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHI", data, 0x44, 0x8664, 3, 0x12345678)
    struct.pack_into("<H", data, 0x54, 0xF0)
    struct.pack_into("<H", data, 0x58, 0x20B)
    struct.pack_into("<Q", data, 0x58 + 24, IMAGE_BASE)
    struct.pack_into("<I", data, 0x58 + 56, 0x4000)
    struct.pack_into("<I", data, 0x58 + 108, 16)
    struct.pack_into("<II", data, 0x58 + 136, 0x2000, 24)
    struct.pack_into("<8sIIII12xI", data, 0x148, b".text", 0x80, 0x1000, 0x100, TEXT_RAW, 0x60000020)
    struct.pack_into("<8sIIII12xI", data, 0x170, b".pdata", 0x18, 0x2000, 0x100, PDATA_RAW, 0x40000040)
    struct.pack_into("<8sIIII12xI", data, 0x198, b".rdata", 0x200, 0x3000, 0x200, RDATA_RAW, 0x40000040)
    struct.pack_into("<IIIIII", data, PDATA_RAW, 0x1010, 0x1030, 0x2020, 0x1040, 0x1050, 0x2040)
    data[TEXT_RAW:TEXT_RAW + 0x100] = b"\xcc" * 0x100
    data[TEXT_RAW + 0x10:TEXT_RAW + 0x10 + len(ENTRY)] = ENTRY
    data[TEXT_RAW + 0x40:TEXT_RAW + 0x40 + len(INDEPENDENT)] = INDEPENDENT
    return data


class CompatibilityTests(unittest.TestCase):
    def setUp(self):
        self.data = fixture()
        self.profile = {
            "steam_app": 1203620, "steam_build": 1,
            "sha256": ClientImage(self.data).sha256, "timestamp": "0x12345678", "size_of_image": "0x4000",
            "features": {"markers": ["skip"], "hints": ["row"]},
            "anchors": {
                "skip": {"rva": "0x1010", "pattern": "80 79 00 00 74 ?? 8b 41 08",
                         "unwind": ["0x1010", "0x1030"],
                         "edges": [{"offset": "0x4", "opcode": "74", "target": "0x101c"}]},
                "row": {"rva": "0x1040", "pattern": INDEPENDENT.hex(" "),
                        "unwind": ["0x1040", "0x1050"]},
            },
        }

    def scan(self, allow_fixture_mutation=False):
        image = ClientImage(self.data)
        profile = copy.deepcopy(self.profile)
        if allow_fixture_mutation:
            # Keep identity admission out of the way when testing individual evidence checks.
            profile["sha256"] = image.sha256
        return scan(image, [profile])

    def assert_marker_failure(self, reason):
        result = self.scan(allow_fixture_mutation=True)
        self.assertEqual(result["anchors"]["skip"]["status"], reason)
        self.assertEqual(result["features"]["markers"]["status"], "evidence-failed")
        self.assertEqual(result["features"]["hints"]["status"], "offline-verified")
        self.assertEqual(result["runtime_activation"], "disabled")

    def test_verified_fixture(self):
        result = self.scan()
        self.assertEqual(result["build_status"], "identified")
        self.assertEqual(result["anchors"]["skip"]["status"], "verified")
        self.assertEqual(result["runtime_activation"], "disabled")
        fragment = sigdb_fragment(self.profile)
        self.assertEqual(fragment["features"]["markers"]["symbols"], ["skip"])
        self.assertEqual(fragment["symbols"]["skip"]["find"][0]["pattern"],
                         self.profile["anchors"]["skip"]["pattern"])

    def test_hash_mismatch_disables_every_feature(self):
        self.data[-1] ^= 1
        result = self.scan()
        self.assertEqual(result["build_status"], "unsupported")
        self.assertNotIn("anchors", result)
        self.assertTrue(all(f["status"] == "unsupported-build" for f in result["features"].values()))

    def test_pe_identity_mismatch(self):
        struct.pack_into("<I", self.data, 0x48, 0x12345679)
        self.assertEqual(self.scan(allow_fixture_mutation=True)["build_status"], "unsupported")

    def test_executable_padding_and_noncode_copies_ignored(self):
        for offset in [TEXT_RAW + 0x90, PDATA_RAW + 0x20]:
            self.data[offset:offset + len(ENTRY)] = ENTRY
        self.assertEqual(self.scan(allow_fixture_mutation=True)["anchors"]["skip"]["status"], "verified")

    def test_duplicate_refused(self):
        self.data[TEXT_RAW + 0x50:TEXT_RAW + 0x50 + len(ENTRY)] = ENTRY
        self.assert_marker_failure("ambiguous")

    def test_overlapping_matches_refused(self):
        self.profile["anchors"]["skip"].update(pattern="AA AA", edges=[])
        self.data[TEXT_RAW + 0x10:TEXT_RAW + 0x13] = b"\xaa" * 3
        self.assert_marker_failure("ambiguous")

    def test_wrong_position_refused(self):
        self.profile["anchors"]["skip"]["rva"] = "0x1011"
        self.assert_marker_failure("wrong-rva")

    def test_wrong_field_offset_refused(self):
        self.data[TEXT_RAW + 0x18] = 0x0C
        self.assert_marker_failure("missing")

    def test_wrong_unwind_boundary_refused(self):
        struct.pack_into("<I", self.data, PDATA_RAW + 4, 0x1031)
        self.assert_marker_failure("wrong-unwind-range")

    def test_wrong_branch_destination_refused(self):
        self.data[TEXT_RAW + 0x15] = 0x07
        self.assert_marker_failure("wrong-control-flow")

    def test_branch_outside_executable_refused(self):
        self.data[TEXT_RAW + 0x15] = 0x6A
        self.profile["anchors"]["skip"]["edges"][0]["target"] = "0x1080"
        self.assert_marker_failure("target-outside-text")

    def add_program_descriptor(self):
        # A named client program with one read slot and no writes.
        struct.pack_into("<QQQ", self.data, RDATA_RAW, IMAGE_BASE + 0x31C0, 7, IMAGE_BASE + 0x1010)
        struct.pack_into("<QQ", self.data, RDATA_RAW + 0x38, IMAGE_BASE + 0x31D0, 1)
        struct.pack_into("<II", self.data, RDATA_RAW + 0x180, 0x201, 1)
        self.data[RDATA_RAW + 0x1C0:RDATA_RAW + 0x1C7] = b"fixture"
        struct.pack_into("<QQ", self.data, RDATA_RAW + 0x1D0, IMAGE_BASE + 0x31E0, 6)
        self.data[RDATA_RAW + 0x1E0:RDATA_RAW + 0x1E6] = b"Marker"
        self.profile["anchors"]["skip"]["game_program"] = {
            "descriptor_rva": "0x3000", "name": "fixture", "contract": "0x8bf578e3",
        }

    def test_program_name_update_and_contract_verified(self):
        self.add_program_descriptor()
        self.assertEqual(self.scan(allow_fixture_mutation=True)["anchors"]["skip"]["status"], "verified")

    def test_program_access_contract_drift_refused(self):
        self.add_program_descriptor()
        self.data[RDATA_RAW + 0x1E0] = ord("O")
        self.assert_marker_failure("wrong-game-program")

    def test_program_update_pointer_drift_refused(self):
        self.add_program_descriptor()
        struct.pack_into("<Q", self.data, RDATA_RAW + 0x10, IMAGE_BASE + 0x1040)
        self.assert_marker_failure("wrong-game-program")

    def test_wrong_architecture_or_truncated_image_refused(self):
        with self.assertRaisesRegex(ValueError, "truncated"):
            ClientImage(self.data[:-1])
        struct.pack_into("<H", self.data, 0x44, 0x14C)
        with self.assertRaisesRegex(ValueError, "x64"):
            ClientImage(self.data)

    def test_unsupported_cli_does_not_emit_fragment(self):
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / "synthetic.exe"
            exe.write_bytes(self.data)
            script = Path(__file__).resolve().parents[1] / "compat" / "scan_client.py"
            result = subprocess.run([sys.executable, str(script), str(exe), "--sigdb"],
                                    text=True, capture_output=True)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")
        self.assertIn("unsupported-build", result.stderr)


if __name__ == "__main__":
    unittest.main()
