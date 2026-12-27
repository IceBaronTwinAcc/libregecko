import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZipFile


def run(command, **kwargs):
    return subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True, **kwargs).stdout


def sign(args):
    inputs = (args.package, args.pfx, args.certificate)
    for path in inputs:
        if not path.is_file():
            raise ValueError(f"Missing signing input: {path}")
    outputs = (args.out, args.out.with_suffix(".signer.pem"), args.out.with_suffix(".verification.txt"))
    if any(output.resolve() == path.resolve() for output in outputs for path in inputs):
        raise ValueError("Signing outputs must not overwrite the unsigned package, private key, or public certificate.")
    password = os.environ.get("GEX_UWP_PFX_PASSWORD", "")
    if "\n" in password or "\r" in password:
        raise ValueError("The signing password must not contain a line break.")
    with ZipFile(args.package) as package:
        manifest = ET.fromstring(package.read("AppxManifest.xml"))
        identity = manifest.find("{http://schemas.microsoft.com/appx/manifest/foundation/windows10}Identity")
        if identity is None or not identity.get("Publisher"):
            raise ValueError("The package has no publisher identity.")
        publisher = identity.get("Publisher")
        blockmap = ET.fromstring(package.read("AppxBlockMap.xml"))
        if blockmap.get("HashMethod") != "http://www.w3.org/2001/04/xmlenc#sha256":
            raise ValueError("A SHA-256 Appx blockmap is required.")
    run([args.openappx, "inspect", "--package", str(args.package)])

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".gex-uwp-sign-", dir=args.out.parent) as directory:
        staging = Path(directory)
        trusted = staging / "trusted.pem"
        signer = staging / "signer.pem"
        pending = staging / args.out.name
        form = "PEM" if args.certificate.read_bytes().startswith(b"-----BEGIN") else "DER"
        run([args.openssl, "x509", "-inform", form, "-in", str(args.certificate), "-out", str(trusted)])
        run(
            [args.openssl, "pkcs12", "-in", str(args.pfx), "-passin", "env:GEX_UWP_PFX_PASSWORD",
             "-clcerts", "-nokeys", "-out", str(signer)],
            env={**os.environ, "GEX_UWP_PFX_PASSWORD": password},
        )
        certificate_der = run([args.openssl, "x509", "-in", str(trusted), "-outform", "DER"])
        signer_der = run([args.openssl, "x509", "-in", str(signer), "-outform", "DER"])
        if signer_der != certificate_der:
            raise ValueError("The PFX signing certificate does not match the trusted public certificate.")
        subject = run(
            [args.openssl, "x509", "-in", str(trusted), "-noout", "-subject", "-nameopt", "RFC2253"]
        ).decode().strip().removeprefix("subject=").strip()
        if subject != publisher:
            raise ValueError(f"Signing certificate subject {subject!r} does not match publisher {publisher!r}.")
        fingerprint = hashlib.sha256(certificate_der).hexdigest()
        run(
            [args.osslsigncode, "sign", "-pkcs12", str(args.pfx), "-readpass", "-",
             "-in", str(args.package), "-out", str(pending)],
            input=(password + "\n").encode(),
        )
        verification = run(
            [args.osslsigncode, "verify", "-CAfile", str(trusted),
             "-require-leaf-hash", "sha256:" + fingerprint, "-in", str(pending)]
        )
        run([args.openappx, "inspect", "--package", str(pending)])
        with ZipFile(args.package) as original, ZipFile(pending) as signed:
            if set(signed.namelist()) != set(original.namelist()) | {"AppxSignature.p7x"}:
                raise ValueError("Signing changed the package inventory unexpectedly.")
            for name in original.namelist():
                if name != "[Content_Types].xml" and original.read(name) != signed.read(name):
                    raise ValueError(f"Signing changed package payload: {name}")
        header = (
            f"Artifact: {args.out}\n"
            f"Artifact SHA256: {hashlib.sha256(pending.read_bytes()).hexdigest()}\n"
            f"Signing certificate SHA256: {fingerprint}\n\n"
        )
        (staging / "verification.txt").write_bytes(header.encode() + verification)
        trusted.replace(args.out.with_suffix(".signer.pem"))
        (staging / "verification.txt").replace(args.out.with_suffix(".verification.txt"))
        pending.replace(args.out)
    print(f"Signed and verified development package: {args.out}")
    print("The target must trust this certificate; installation is not verified and no timestamp was requested.")


def main():
    parser = argparse.ArgumentParser(description="Sign a UWP package with an existing, explicitly trusted certificate.")
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--pfx", type=Path, required=True)
    parser.add_argument("--certificate", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--openappx", default="openappx")
    parser.add_argument("--osslsigncode", default="osslsigncode")
    parser.add_argument("--openssl", default="openssl")
    args = parser.parse_args()
    try:
        sign(args)
    except subprocess.CalledProcessError as error:
        print(error.stderr.decode(errors="replace"), file=sys.stderr)
        print(f"{error.cmd[0]} failed with exit status {error.returncode}.", file=sys.stderr)
        return 1
    except (OSError, ValueError, KeyError, ET.ParseError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
