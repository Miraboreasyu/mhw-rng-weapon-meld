"""Compare observable CLI and hook records from two real plugin DLLs on the same host."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

BASELINE_SHA256 = "79faa30e5662827b99aabe28ed52ee345ac9bb9ac06dfee7dceecdd4f5092b08"
PROJECT = Path(__file__).resolve().parents[1]
BUILD = PROJECT / "build"
ARCHIVE_MEMBER = "nativePC/plugins/mhw_rng/rng_weapon_meld.dll"


def compare():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, default=BUILD / "weapon_meld_control-0.4.0.zip")
    options = parser.parse_args()
    env = os.environ.copy()
    env.setdefault("MHW_TEXT_BIN", str(PROJECT.parents[1] / "mhw_semantic/index_final/text_1523.bin"))
    with zipfile.ZipFile(options.baseline) as archive:
        reference = archive.read(ARCHIVE_MEMBER)
    if hashlib.sha256(reference).hexdigest() != BASELINE_SHA256:
        raise SystemExit("Reference DLL does not match the released 0.4.0 binary")
    with tempfile.TemporaryDirectory(prefix="wmeld_diff_", dir=BUILD) as temp:
        directory = Path(temp)
        released = directory / "reference.dll"
        released.write_bytes(reference)
        transcripts = []
        for kind, dll in (("release", released), ("candidate", BUILD / "rng_weapon_meld.dll")):
            trace = directory / (kind + ".txt")
            subprocess.run([str(BUILD / "test_weapon_meld.exe"), str(trace)], cwd=PROJECT,
                           env={**env, "WMELD_TEST_DLL": str(dll)}, check=True)
            transcripts.append(trace.read_bytes())
        before, after = transcripts
        if before != after:
            for index, pair in enumerate(zip(before.splitlines(), after.splitlines()), start=1):
                if pair[0] != pair[1]:
                    raise SystemExit(f"Observable behavior differs at record {index}: {pair!r}")
            raise SystemExit("Transcript lengths differ")
        if not before:
            raise SystemExit("Host emitted no records")
        counts = {tag: sum(line.startswith(tag + b" ") or line == tag
                           for line in before.splitlines()) for tag in (b"command", b"chat", b"pre", b"post")}
        print("Identical records:", len(before.splitlines()), "|", counts, "| SHA256", hashlib.sha256(before).hexdigest())


if __name__ == "__main__":
    compare()
