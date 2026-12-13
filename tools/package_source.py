"""Archive only the standalone plugin's rebuild inputs, preserving the workspace layout."""
import argparse
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

PROJECT = Path(__file__).resolve().parents[1]
WORKSPACE = PROJECT.parents[1]
MANIFEST = WORKSPACE / "tools" / "build_manifests" / "mhw_rng_weapon_meld.json"
PRODUCTION_HEADERS = PROJECT / "include" / "weapon_meld"
SCRIPTS = (
    "README.md", ".clang-format", ".gitignore", "build.bat", "sync_sdk.bat",
    "tools/package_source.py", "tests/compare_release.py", "tests/native_seed_flow.py",
)
REBUILD = (
    "Restore into the MIRA workspace, then run mods/mhw_rng_weapon_meld/build.bat --test.\n"
    "The SDK is synced from the adjacent MIRA checkout. The original game data and binaries are not included.\n"
    "For the binary differential, supply the released 0.4.0 runtime ZIP to tests/compare_release.py --baseline.\n"
)


def archive_inputs():
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    sources = {PROJECT / name for target in manifest["targets"] for name in target["sources"]}
    production = set((PROJECT / "src").rglob("*.cpp"))
    if not production or not production.issubset(sources):
        raise SystemExit("Production sources missing from the build manifest")
    if any(PROJECT.glob("*.cpp")) or any(PROJECT.glob("*.h")):
        raise SystemExit("A production C++ file is still in the project root")
    headers = set(PRODUCTION_HEADERS.rglob("*.h"))
    if not headers or any(not path.relative_to(PRODUCTION_HEADERS).parent.parts for path in headers):
        raise SystemExit("Project headers must be grouped by feature")
    paths = sources | headers | set((PROJECT / "tests").glob("*.h")) | {PROJECT / name for name in SCRIPTS}
    for path in paths:
        if not path.resolve().is_relative_to(PROJECT) or not path.is_file():
            raise SystemExit(f"Invalid build input: {path}")
    return sorted(paths | {MANIFEST})


def write_file(archive, name, contents):
    info = ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    info.compress_type = ZIP_DEFLATED
    archive.writestr(info, contents)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", help="New ZIP filename under build/, not a path")
    name = parser.parse_args().name
    if Path(name).name != name or not name.endswith(".zip"):
        parser.error("Supply a filename ending in .zip, without directories")
    destination = PROJECT / "build" / name
    files = archive_inputs()
    with ZipFile(destination, "x") as archive:
        for path in files:
            write_file(archive, path.relative_to(WORKSPACE).as_posix(), path.read_bytes())
        write_file(archive, "REBUILD.txt", REBUILD.encode("utf-8"))
    with ZipFile(destination) as archive:
        for path in files:
            member = path.relative_to(WORKSPACE).as_posix()
            if archive.read(member) != path.read_bytes():
                raise SystemExit(f"Archive verification failed: {member}")
        if archive.read("REBUILD.txt") != REBUILD.encode("utf-8") or len(archive.namelist()) != len(files) + 1:
            raise SystemExit("Invalid source archive")
    print(f"Verified {len(files) + 1} source/build entries: {destination.name}")


if __name__ == "__main__":
    main()
