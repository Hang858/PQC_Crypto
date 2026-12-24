"""Compile the firmware self-test natively with host models of the peripherals."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from validate import ROOT, CC

archive = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT.parent / "ngcc_lac.zip"
ts = ROOT / "platform/ts300v"
pc = ROOT / "platform/pc"
test = ROOT / "test"
core = ROOT / "core"

sanitizers = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"] if os.environ.get("SANITIZE") else []

for level in ("Light", "128", "256", "512"):
    variant = core / level
    polar = core / "small" if level in ("Light", "128") else variant
    for shake in (0, 1):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            with (d / "vector.h").open("w") as header:
                subprocess.run([sys.executable, test / "firmware_vector.py", archive,
                                level, str(shake)], stdout=header, check=True)
            sources = [core / "kem.c", core / "ntt.c", core / "symmetric.c", polar / "polar.c",
                       variant / "poly.c", variant / "sample.c", variant / "pke.c",
                       test / "ntt_model.c", test / "drng.c", test / "entropy.c",
                       ts / "ntt/lac_ntt.c", ts / "test_lac.c", pc / "sha256.c",
                       pc / "sm3.c", pc / "endian.c"]
            sources += ([test / "sha3_model.c", ts / "sha3/sha3.c", ts / "sha3/lac_hash.c"]
                        if shake else [pc / "op_hash.c"])
            dirs = [ROOT / "include", variant, polar, core, ts / "ntt", ts / "sha3", test, d]
            subprocess.run([CC, *sanitizers, "-O2", "-std=gnu11", "-DLAC_HW_NTT", "-DLAC_HOST_MODEL",
                            "-DNTESTS=10", f"-DBIT_USE_SHAKE={shake}",
                            *["-I" + str(p) for p in dirs], *sources, "-o", d / "test"], check=True)
            subprocess.run([d / "test"], check=True)
            print(level, "SHAKE" if shake else "SM3", "model 10/10", flush=True)
