#!/usr/bin/env python3
import os
import re
import shutil
import subprocess
import sys
import urllib.request

CACERT_URL = "https://curl.se/ca/cacert.pem"
REQUIRED_HASHES = {
    "6187b673.0": "ISRG Root X1",
    "8794b4e3.0": "ISRG Root X2",
}


def download_cacert_pem():
    try:
        req = urllib.request.Request(CACERT_URL, headers={"User-Agent": "grandppltedx-cm11-builder/1.0"})
        with urllib.request.urlopen(req, timeout=60) as resp:
            data = resp.read().decode("utf-8")
    except Exception:
        curl = shutil.which("curl")
        if not curl:
            raise
        proc = subprocess.run([curl, "-fsSL", CACERT_URL], capture_output=True, check=True)
        data = proc.stdout.decode("utf-8")
    if "-----BEGIN CERTIFICATE-----" not in data:
        raise RuntimeError(f"Downloaded content from {CACERT_URL} is not a PEM bundle")
    return data


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} <cm11_root>")
    cm11_root = sys.argv[1]
    out_dir = os.path.join(cm11_root, "system", "ca-certificates", "files")
    if not os.path.isdir(out_dir):
        raise RuntimeError(f"Expected CA certificates directory not found: {out_dir}")

    openssl = shutil.which("openssl")
    if not openssl:
        raise RuntimeError("openssl binary not found in PATH")

    pem_text = download_cacert_pem()
    certs = re.findall(
        r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----",
        pem_text,
        re.S,
    )
    if len(certs) < 100:
        raise RuntimeError(f"Expected >= 100 root CA certs, found {len(certs)}")

    tmp_dir = out_dir + ".new"
    if os.path.exists(tmp_dir):
        shutil.rmtree(tmp_dir)
    os.makedirs(tmp_dir, exist_ok=True)

    counts = {}
    written = 0
    for cert in certs:
        cert_bytes = cert.encode("ascii")
        h_proc = subprocess.run(
            [openssl, "x509", "-inform", "PEM", "-subject_hash_old", "-noout"],
            input=cert_bytes,
            capture_output=True,
            check=True,
        )
        h = h_proc.stdout.decode("ascii").strip()
        if len(h) != 8:
            raise RuntimeError(f"Unexpected subject_hash_old: {h!r}")
        idx = counts.get(h, 0)
        counts[h] = idx + 1
        fname = f"{h}.{idx}"

        t_proc = subprocess.run(
            [openssl, "x509", "-inform", "PEM", "-noout", "-text", "-fingerprint", "-sha1"],
            input=cert_bytes,
            capture_output=True,
            check=True,
        )
        content = cert_bytes + b"\n" + t_proc.stdout
        with open(os.path.join(tmp_dir, fname), "wb") as f:
            f.write(content)
        written += 1

    for req_file, label in REQUIRED_HASHES.items():
        if not os.path.isfile(os.path.join(tmp_dir, req_file)):
            raise RuntimeError(f"Missing expected root CA {req_file} ({label})")

    for old_name in os.listdir(out_dir):
        old_path = os.path.join(out_dir, old_name)
        if os.path.isfile(old_path):
            os.remove(old_path)
    for new_name in os.listdir(tmp_dir):
        shutil.move(os.path.join(tmp_dir, new_name), os.path.join(out_dir, new_name))
    shutil.rmtree(tmp_dir)

    print(f"Updated {out_dir} with {written} Mozilla root CA certificates from {CACERT_URL}")


if __name__ == "__main__":
    main()
