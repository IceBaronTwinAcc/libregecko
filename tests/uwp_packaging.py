import hashlib
import os
import secrets
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from zipfile import ZipFile

root = Path(__file__).resolve().parents[1]
openappx = shutil.which("openappx")
openssl = shutil.which("openssl")
osslsigncode = shutil.which("osslsigncode")


class UwpPackaging(unittest.TestCase):
    def setUp(self):
        directory = root / "bin" / "UWP" / "tests"
        directory.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(prefix="uwp packaging.", dir=directory)
        self.addCleanup(self.temporary.cleanup)
        self.work = Path(self.temporary.name)
        self.source = self.work / "source"
        shutil.copytree(root / "uwp", self.source / "uwp")
        shutil.copyfile(root / "COPYING", self.source / "COPYING")
        self.executable = self.work / "synthetic.exe"
        self.metadata = self.work / "synthetic.winmd"
        self.executable.write_bytes(b"MZ synthetic packaging fixture")
        self.metadata.write_bytes(b"synthetic metadata")
        self.license = self.work / "license.txt"
        self.license.write_text("Synthetic dependency license\n")
        self.output = self.work / "output" / "Gex-x64-unsigned.appx"
        self.output.parent.mkdir()

    def pack(self, tool=None, ffmpeg_license=None, ffmpeg_required=True):
        return subprocess.run(
            [
                "cmake",
                f"-DOUTPUT={self.output}",
                f"-DGEX_EXECUTABLE={self.executable}",
                f"-DGEX_METADATA={self.metadata}",
                f"-DSOURCE_DIR={self.source}",
                f"-DSDL_LICENSE={self.license}",
                f"-DFFMPEG_REQUIRED={'TRUE' if ffmpeg_required else 'FALSE'}",
                f"-DFFMPEG_LICENSE={ffmpeg_license or self.license}",
                f"-DOPENAPPX={tool or openappx or sys.executable}",
                "-DCONFIG=Release",
                "-P",
                str(root / "cmake" / "package-uwp.cmake"),
            ],
            capture_output=True,
            text=True,
        )

    @unittest.skipUnless(openappx, "openappx is not installed")
    def test_fresh_allowlisted_package_and_repeatability(self):
        (self.source / "uwp" / "Assets" / "private.png").write_bytes(b"not a package asset")
        stale = self.output.parent / "layout"
        stale.mkdir()
        (stale / "GEX.exe").write_bytes(b"not a package input")
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        with ZipFile(self.output) as package:
            expected = {
                "Gex.exe", "Gex.winmd", "AppxManifest.xml", "COPYING.txt",
                "SDL2-LICENSE.txt", "FFmpeg-LICENSE.txt", "AppxBlockMap.xml", "[Content_Types].xml",
            }
            expected.update("Assets/" + path.name for path in (root / "uwp" / "Assets").glob("*.png"))
            self.assertEqual(set(package.namelist()), expected)
            self.assertIsNone(package.testzip())
            self.assertEqual(package.read("Gex.exe"), self.executable.read_bytes())
            self.assertEqual(package.read("AppxManifest.xml"), (root / "uwp" / "AppxManifest.xml").read_bytes())
        first = self.output.read_bytes()
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.output.read_bytes(), first)
        self.assertEqual(list(self.output.parent.glob(".gex-uwp-*")), [])

    def test_missing_ffmpeg_license_preserves_existing_output(self):
        self.output.write_bytes(b"previous package")
        result = self.pack(ffmpeg_license=self.work / "missing.txt")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("GEX_UWP_FFMPEG_LICENSE", result.stderr)
        self.assertEqual(self.output.read_bytes(), b"previous package")
        self.assertEqual(list(self.output.parent.glob(".gex-uwp-*")), [])

    @unittest.skipUnless(openappx, "openappx is not installed")
    def test_ffmpeg_disabled_omits_its_license(self):
        result = self.pack(ffmpeg_license=self.work / "missing.txt", ffmpeg_required=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        with ZipFile(self.output) as package:
            self.assertNotIn("FFmpeg-LICENSE.txt", package.namelist())

    @unittest.skipUnless(openappx and os.name == "posix", "requires openappx and a POSIX launcher")
    def test_failed_inspection_preserves_existing_output_and_cleans_staging(self):
        tool = self.work / "openappx-fail-inspect"
        tool.write_text(
            f"#!{sys.executable}\n"
            "import subprocess, sys\n"
            "if sys.argv[1] == 'inspect':\n"
            "    sys.exit(1)\n"
            f"sys.exit(subprocess.call([{openappx!r}, *sys.argv[1:]]))\n"
        )
        tool.chmod(0o700)
        self.output.write_bytes(b"previous package")
        result = self.pack(tool=tool)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("openappx inspect failed", result.stderr)
        self.assertEqual(self.output.read_bytes(), b"previous package")
        self.assertEqual(list(self.output.parent.glob(".gex-uwp-*")), [])

    def signing_inputs(self, publisher="CN=LibreGecko"):
        self.password = secrets.token_hex(16)
        self.signing_env = {**os.environ, "GEX_UWP_PFX_PASSWORD": self.password}
        self.certificate = self.work / "certificate.pem"
        self.pfx = self.work / "signer.pfx"
        key = self.work / "key.pem"
        subprocess.run(
            [openssl, "req", "-x509", "-newkey", "rsa:2048", "-noenc", "-keyout", str(key),
             "-out", str(self.certificate), "-subj", "/" + publisher, "-days", "1",
             "-addext", "extendedKeyUsage=codeSigning", "-addext", "keyUsage=digitalSignature"],
            capture_output=True, check=True,
        )
        subprocess.run(
            [openssl, "pkcs12", "-export", "-inkey", str(key), "-in", str(self.certificate),
             "-out", str(self.pfx), "-passout", "env:GEX_UWP_PFX_PASSWORD"],
            env=self.signing_env, capture_output=True, check=True,
        )
        self.pfx.chmod(0o600)
        self.signed = self.work / "signed.appx"

    def sign(self, tool=None):
        return subprocess.run(
            [sys.executable, str(root / "tools/sign_uwp.py"),
             "--package", str(self.output), "--pfx", str(self.pfx),
             "--certificate", str(self.certificate), "--out", str(self.signed),
             "--openappx", openappx, "--openssl", openssl, "--osslsigncode", tool or osslsigncode],
            env=self.signing_env, capture_output=True, text=True,
        )

    @unittest.skipUnless(openappx and openssl and osslsigncode, "requires native signing tools")
    def test_signing_encrypted_pfx_preserves_payload_and_verifies(self):
        self.signing_inputs()
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        original = self.output.read_bytes()
        result = self.sign()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn(self.password, result.stdout + result.stderr)
        self.assertEqual(self.output.read_bytes(), original)
        with ZipFile(self.output) as unsigned, ZipFile(self.signed) as signed:
            self.assertEqual(set(signed.namelist()), set(unsigned.namelist()) | {"AppxSignature.p7x"})
            for name in unsigned.namelist():
                if name != "[Content_Types].xml":
                    self.assertEqual(signed.read(name), unsigned.read(name))
        verification = self.signed.with_suffix(".verification.txt").read_text()
        self.assertIn("Signature verification: ok", verification)
        self.assertIn("Leaf hash match: ok", verification)
        self.assertEqual(list(self.work.glob(".gex-uwp-sign-*")), [])

    @unittest.skipUnless(openappx and openssl and osslsigncode, "requires native signing tools")
    def test_wrong_publisher_preserves_previous_signed_output(self):
        self.signing_inputs(publisher="CN=WrongPublisher")
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.signed.write_bytes(b"previous signed package")
        result = self.sign()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("does not match publisher", result.stderr)
        self.assertEqual(self.signed.read_bytes(), b"previous signed package")
        self.assertEqual(list(self.work.glob(".gex-uwp-sign-*")), [])

    @unittest.skipUnless(openappx and openssl and osslsigncode, "requires native signing tools")
    def test_signing_refuses_to_overwrite_private_key(self):
        self.signing_inputs()
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        original = hashlib.sha256(self.pfx.read_bytes()).digest()
        self.signed = self.pfx
        result = self.sign()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("must not overwrite", result.stderr)
        self.assertEqual(hashlib.sha256(self.pfx.read_bytes()).digest(), original)

    @unittest.skipUnless(openappx and openssl and osslsigncode and os.name == "posix", "requires POSIX signing tools")
    def test_failed_signature_verification_preserves_previous_signed_output(self):
        self.signing_inputs()
        result = self.pack()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        tool = self.work / "osslsigncode-fail-verify"
        tool.write_text(
            f"#!{sys.executable}\n"
            "import subprocess, sys\n"
            "if sys.argv[1] == 'verify':\n"
            "    sys.exit(1)\n"
            f"sys.exit(subprocess.call([{osslsigncode!r}, *sys.argv[1:]]))\n"
        )
        tool.chmod(0o700)
        self.signed.write_bytes(b"previous signed package")
        result = self.sign(tool=tool)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("failed with exit status 1", result.stderr)
        self.assertEqual(self.signed.read_bytes(), b"previous signed package")
        self.assertEqual(list(self.work.glob(".gex-uwp-sign-*")), [])


if __name__ == "__main__":
    unittest.main()
