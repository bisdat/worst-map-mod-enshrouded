import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("package", Path(__file__).resolve().parents[1] / "native/package.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class Dependencies(unittest.TestCase):
    clean = "Format: COFF-x86-64\nAddressSize: 64bit\nImport {\n  Name: KERNEL32.dll\n}\nExport {\n  Name: kiln_native_init\n}\n"

    def test_only_system_import(self):
        module.check_pe(self.clean)

    def test_reject_companion_and_delay_imports(self):
        for extra in ("Import {\n  Name: Greeneye.dll\n}\n", "DelayImport {\n  Name: companion.dll\n}\n"):
            with self.assertRaises(ValueError):
                module.check_pe(self.clean + extra)

    def test_wrong_architecture_or_export(self):
        for text in (self.clean.replace("x86-64", "i386"), self.clean.replace("kiln_native_init", "init")):
            with self.assertRaises(ValueError):
                module.check_pe(text)
