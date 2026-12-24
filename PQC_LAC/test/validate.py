"""Compare NGCC's two reference implementations with the integrated operators."""
import ctypes as ct
import io
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
CC = os.environ.get("CC", "cc")
SHARED = "-dynamiclib" if sys.platform == "darwin" else "-shared"
U64 = ct.c_ulonglong
PTR = ct.c_void_p
LENGTH = ct.POINTER(U64)


def require(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def compile_lib(output, flags, sources):
    subprocess.run([CC, "-O2", "-std=gnu11", "-fPIC", SHARED, *flags,
                    *sources, "-o", output], check=True)
    return ct.CDLL(str(output))


def reference(archive, directory, level, shake, deterministic=False):
    directory.mkdir()
    prefix = "Reference_Implementation/x86/POLARLAC-" + level + "/"
    for name in archive.namelist():
        if prefix in name and name.endswith((".h", ".c")) and not name.endswith("KAT_KEM.c"):
            (directory / Path(name).name).write_bytes(archive.read(name))
    if deterministic and shake:
        # Test-only entropy injection. Keep the actual SHAKE hash and sampler.
        source = directory / "KEM_AlgorithmInstance.c"
        code = source.read_bytes()
        for name in (b"polarlac_get_random_number(", b"kem_get_random_number("):
            code = code.replace(name, b"get_random_number(")
        source.write_bytes(code)
    ctx = directory / "context.c"
    ctx.write_text('#include "drng.h"\nDRNG_ctx drng_algorithm;\n')
    return compile_lib(directory / "ref.so", [f"-DBIT_USE_SHAKE={shake}"],
                       sorted(directory.glob("*.c")))


def integrated(directory, level, shake, deterministic):
    pc = ROOT / "platform/pc"
    build = directory / "build"
    subprocess.run(["make", "-s", "-C", pc, f"LEVEL={level}", f"USE_SHAKE={shake}",
                    f"BUILD_DIR={build}", "CFLAGS=-O2 -std=gnu11 -fPIC"], check=True)
    sources = [ROOT / "test/entropy.c", ROOT / "test/drng.c"] if deterministic else []
    # Link object files to retain API symbols even when the loader dead-strips archives.
    objects = [p for p in build.glob("*.o") if not sources or p.name != "op_trng.o"]
    output = "kat.so" if deterministic else "integrated.so"
    return compile_lib(directory / output, ["-I", ROOT / "include"], sources + objects)


class Kem:
    def __init__(self, lib):
        self.lib = lib
        self.size = {}
        for name in ("pk", "sk", "ct", "ss"):
            func = getattr(lib, f"kem_get_{name}_len_bytes")
            func.restype = U64
            self.size[name] = func()
        lib.kem_keygen.argtypes = [PTR, LENGTH, PTR, LENGTH]
        lib.kem_enc.argtypes = [PTR, U64, PTR, LENGTH, PTR, LENGTH]
        lib.kem_dec.argtypes = [PTR, U64, PTR, U64, PTR, LENGTH]

    def seed(self, seed):
        ctx = ct.c_char.in_dll(self.lib, "drng_algorithm")
        self.lib.init_random_number.argtypes = [PTR, PTR, U64]
        require(self.lib.init_random_number(ct.byref(ctx), seed, len(seed)) == 0, "seed")

    def keygen(self):
        pk, sk = [ct.create_string_buffer(self.size[k]) for k in ("pk", "sk")]
        n, m = U64(), U64()
        require(self.lib.kem_keygen(pk, ct.byref(n), sk, ct.byref(m)) == 0, "keygen")
        require((n.value, m.value) == (len(pk), len(sk)), "key sizes")
        return pk.raw, sk.raw

    def enc(self, pk):
        ss, c = [ct.create_string_buffer(self.size[k]) for k in ("ss", "ct")]
        n, m = U64(), U64()
        require(self.lib.kem_enc(pk, len(pk), ss, ct.byref(n), c, ct.byref(m)) == 0, "enc")
        require((n.value, m.value) == (len(ss), len(c)), "enc sizes")
        return c.raw, ss.raw

    def dec(self, sk, c):
        ss, n = ct.create_string_buffer(self.size["ss"]), U64()
        require(self.lib.kem_dec(sk, len(sk), c, len(c), ss, ct.byref(n)) == 0, "dec")
        require(n.value == len(ss), "dec size")
        return ss.raw


def vectors(archive, level):
    suffix = f"/KAT_KEM_POLARLAC-{level}.original.txt"
    name, = [n for n in archive.namelist() if n.endswith(suffix)]
    original = archive.read(name)
    require(original.replace(b"\r", b"") ==
            archive.read(name.replace(".original.txt", ".txt")).replace(b"\r", b""), "archive KAT copies")
    records = original.decode("ascii").strip().replace("\r", "").split("\n\n")
    require(len(records) == 10, "KAT count")
    for i, record in enumerate(records):
        fields = dict(line.split(" = ") for line in record.splitlines())
        require(int(fields["Count"]) == i, "KAT index")
        values = {}
        for k in ("Seed", "PK", "SK", "CT", "SS"):
            values[k] = bytes.fromhex(fields[k])
            require(len(values[k]) == int(fields[k + "_Len"]), k + " length")
        yield values


def validate(outer, inner, level, shake):
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        current = Kem(integrated(d, level, shake, False))
        seeded = Kem(integrated(d, level, shake, True))
        refs = [Kem(reference(archive, d / tag, level, shake))
                for archive, tag in [(outer, "op"), (inner, "original")]]
        for ref in refs:
            require(current.size == ref.size, "version sizes")
        if shake:
            fixed = [Kem(reference(z, d / name, level, shake, deterministic=True))
                     for z, name in [(outer, "fixed-op"), (inner, "fixed-original")]]
        for i, v in enumerate(vectors(outer, level)):
            if shake:
                outputs = []
                for kem in [seeded, *fixed]:
                    kem.seed(v["Seed"])
                    pk, sk = kem.keygen()
                    c, ss = kem.enc(pk)
                    require(kem.dec(sk, c) == ss, f"{level} SHAKE dec {i}")
                    outputs.append((pk, sk, c, ss))
                require(outputs[0] == outputs[1] == outputs[2], f"{level} SHAKE bytes {i}")
            if not shake:
                for tag, kem in zip(("integrated", "op", "original"), [seeded, *refs]):
                    kem.seed(v["Seed"])
                    pk, sk = kem.keygen()
                    c, ss = kem.enc(pk)
                    for k, actual in zip(("PK", "SK", "CT", "SS"), (pk, sk, c, ss)):
                        require(actual == v[k], f"{level} {tag} KAT {i} {k}")
                    require(kem.dec(sk, c) == ss, "KAT dec")
            for pair in [(current, refs[0]), (current, refs[1]), (refs[0], refs[1])]:
                for a, b in (pair, pair[::-1]):
                    pk, sk = a.keygen()
                    c, ss = b.enc(pk)
                    require(a.dec(sk, c) == ss, f"cross dec {level} {i}")
                    changed = bytes([c[0] ^ 1]) + c[1:]
                    reject = a.dec(sk, changed)
                    require(reject != ss and reject == b.dec(sk, changed), "implicit rejection")
        print(level, "SHAKE deterministic 10/10" if shake else "SM3 KAT 10/10", current.size,
              "cross 60/60, rejection 60/60", flush=True)


if __name__ == "__main__":
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / "ngcc_lac.zip"
    with zipfile.ZipFile(path) as outer:
        nested, = [n for n in outer.namelist() if n.endswith(".zip")]
        with zipfile.ZipFile(io.BytesIO(outer.read(nested))) as inner:
            for level in ("Light", "128", "256", "512"):
                for shake in (0, 1):
                    validate(outer, inner, level, shake)
