"""Regression checks for the private demo delivery filter. No actual art needed."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest
import zipfile

from verify_assets import check_stream, verify, EXCLUDED_ART, RIG


class AssetTest(unittest.TestCase):
    def test_binary_boundaries(self):
        for name, signature in EXCLUDED_ART.items():
            raw = b"_" * (1024 * 1024 - 9) + signature + b"x"
            with self.subTest(asset=name):
                self.assertIsNone(check_stream("game", io.BytesIO(raw)))
                with self.assertRaisesRegex(ValueError, name):
                    check_stream("game", io.BytesIO(raw), demo=True)

    def test_source_reference_and_names(self):
        for name in EXCLUDED_ART:
            text = f'#embed "assets/{name}"'.encode()
            with self.subTest(asset=name):
                for filename, contents in [("web/data.cpp", text),
                                           ("dist/Assets/" + name.upper(), b"x")]:
                    with self.assertRaises(ValueError):
                        check_stream(filename, io.BytesIO(contents), demo=True)
                check_stream("notice.txt", io.BytesIO(text), demo=True)
        for demo in (True, False):
            with self.assertRaises(ValueError):
                check_stream("renamed", io.BytesIO(RIG), demo=demo)

    def test_archives_and_folders(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            clean = root / "clean"
            clean.mkdir()
            (clean / "demo").write_bytes(b"ink")
            self.assertEqual(verify(clean, demo=True), 1)
            bad = root / "delivery"
            bad.mkdir()
            file = bad / "game.wasm"
            file.write_bytes(b"wasm" + EXCLUDED_ART["press.png"])
            with zipfile.ZipFile(root / "a.zip", "w", zipfile.ZIP_DEFLATED) as z:
                z.write(file, "demo/game.wasm")
            with tarfile.open(root / "b.tar.gz", "w:gz") as t:
                t.add(file, "demo/game.wasm")
            for path in (root / "a.zip", root / "b.tar.gz", bad):
                with self.subTest(path=path):
                    self.assertEqual(verify(path), 1)
                    with self.assertRaisesRegex(ValueError, "press.png"):
                        verify(path, demo=True)


if __name__ == "__main__":
    unittest.main()
