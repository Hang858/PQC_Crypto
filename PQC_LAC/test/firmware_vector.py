"""Use one archived SM3 case or a reproducible SHAKE reference case on RV32."""
from validate import Kem, Path, reference, require, sys, tempfile, vectors, zipfile

def generate(archive, level, shake):
    v = next(vectors(archive, level))
    if shake:
        with tempfile.TemporaryDirectory() as tmp:
            ref = Kem(reference(archive, Path(tmp) / "ref", level, 1, deterministic=True))
            ref.seed(v["Seed"])
            v["PK"], v["SK"] = ref.keygen()
            v["CT"], v["SS"] = ref.enc(v["PK"])
            require(ref.dec(v["SK"], v["CT"]) == v["SS"], "SHAKE reference")
    return v

if __name__ == "__main__":
    with zipfile.ZipFile(sys.argv[1]) as z:
        v = generate(z, sys.argv[2], int(sys.argv[3]))
    for name, buf in v.items():
        print("static const unsigned char expected_" + name + "[] = {")
        for i in range(0, len(buf), 16):
            print("    " + ", ".join(map(str, buf[i:i+16])) + ",")
        print("};")
