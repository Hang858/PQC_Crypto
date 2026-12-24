"""Bidirectional tests of the old wire format using the migrated PC operators."""
import ctypes as ct
from pathlib import Path
import sys
import tempfile
from validate import ROOT, compile_lib, require


def build(old, output, migrated):
    core = old / "core"
    pc = old / "platform/pc"
    dirs = [old / "include", core, core / "include", pc, pc / "include", *core.glob("lac*")]
    sources = [*core.glob("*.c"), *core.glob("lac*/*.c"), pc / "rand.c", ROOT / "test/legacy.c"]
    # The old decoder indexes lambda_offset[-1] in three loops on macOS.
    # Apply only this bounds fix to both builds in the temporary directory.
    polar = core / "polar.c"
    fixed = output.with_suffix(".c")
    fixed.write_text(polar.read_text().replace("layer >= -1;", "layer >= 0;"))
    sources[sources.index(polar)] = fixed
    ops = ROOT / "platform/pc" if migrated else pc
    sources.extend(ops / name for name in ("op-ntt.c", "op_hash.c", "op_trng.c",
                                            "sm3.c", "sha256.c", "endian.c"))
    return compile_lib(output, ["-fno-builtin", "-Wno-macro-redefined", "-Wno-unknown-attributes"] + ["-I" + str(d) for d in dirs], sources)


def check(old, new):
    for level, label in enumerate(("Light", "128", "256")):
        sizes = (ct.c_size_t * 4)()
        require(old.legacy_sizes(level, sizes) == 0, "legacy sizes")
        for owner, sender in [(old, new), (new, old)]:
            for _ in range(10):
                pk, sk, c, key = map(ct.create_string_buffer, sizes)
                actual = ct.create_string_buffer(len(key))
                require(owner.polarlac_crypto_kem_keypair(level, pk, sk) == 0, "legacy keygen")
                require(sender.polarlac_crypto_kem_enc(level, c, key, pk) == 0, "legacy enc")
                require(owner.polarlac_crypto_kem_dec(level, actual, c, sk) == 0, "legacy dec")
                require(key.raw == actual.raw, f"legacy {label} mismatch")
        print(label, list(sizes), "legacy format cross 20/20")


if __name__ == "__main__":
    old = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / "PolarLAC"
    with tempfile.TemporaryDirectory() as tmp:
        check(build(old, Path(tmp) / "old.so", False), build(old, Path(tmp) / "new.so", True))
