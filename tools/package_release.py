"""Package a clean committed source tree after CMake Release build/install (Python 3.9+)."""
import argparse
import hashlib
import io
from pathlib import Path
import struct
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
COMPONENT = "NativeCamera"
BINARY = "NativeCamera.asi"
BINARY_ZIP = f"GoWR-{COMPONENT}-win64.zip"
SOURCE_ZIP = f"GoWR-{COMPONENT}-source.zip"
MINHOOK_COMMIT = "c3fcafdc10146beb5919319d0683e44e3c30d537"


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])


def require_x64_pe(path):
    # Check the staged file is actually a Windows x64 PE DLL/ASI.
    with path.open("rb") as f:
        header = f.read(64)
        if len(header) != 64 or header[:2] != b"MZ":
            raise SystemExit(f"Expected Windows PE: {path}")
        off = struct.unpack_from("<I", header, 0x3c)[0]
        if off < 64 or off > path.stat().st_size - 26:
            raise SystemExit(f"Invalid PE header: {path}")
        f.seek(off)
        pe = f.read(26)
        if pe[:4] != b"PE\0\0" or struct.unpack_from("<H", pe, 4)[0] != 0x8664:
            raise SystemExit(f"Expected x64 PE: {path}")
        if not struct.unpack_from("<H", pe, 22)[0] & 0x2000 or struct.unpack_from("<H", pe, 24)[0] != 0x20b:
            raise SystemExit(f"Expected PE32+ DLL: {path}")


def package(build: Path, out: Path):
    if git("status", "--porcelain", "--untracked-files=no").strip():
        raise SystemExit("Commit tracked modifications and rebuild before packaging.")
    commit = git("rev-parse", "HEAD").decode("ascii").strip()
    stage = build / "package"
    binary = stage / BINARY
    if not binary.is_file():
        raise SystemExit(f"Missing staged binary {binary}; run cmake --install first.")
    require_x64_pe(binary)
    manifest = f"Component: {COMPONENT}\nCommit: {commit}\nArchitecture: Windows x64\n"
    minhook = Path((build / "minhook-source-dir.txt").read_text().strip()).resolve()
    license_file = minhook / "LICENSE.txt"
    if not license_file.is_file() or not (minhook / "CMakeLists.txt").is_file():
        raise SystemExit("MinHook corresponding source or LICENSE.txt not found.")
    manifest += f"MinHook: {MINHOOK_COMMIT}\n"
    out.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out / BINARY_ZIP, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(binary, BINARY)
        for name in ("INSTALL.md", "LICENSE"):
            z.write(ROOT / name, "NativeCamera-docs/" + name)
        z.write(stage / "version.ini", "version.ini")
        z.write(ROOT / "THIRD_PARTY_NOTICES.md", "NativeCamera-docs/THIRD_PARTY_NOTICES.md")
        z.write(license_file, "NativeCamera-docs/MinHook-LICENSE.txt")
        z.writestr("NativeCamera-docs/BUILD-INFO.txt", manifest)

    # Archive only tracked content from the exact release commit. The mod
    # also carries its complete statically linked dependency's source.
    with zipfile.ZipFile(out / SOURCE_ZIP, "w", zipfile.ZIP_DEFLATED) as z:
        with zipfile.ZipFile(io.BytesIO(git("archive", "--format=zip", "HEAD"))) as tracked:
            for entry in tracked.infolist():
                if not entry.is_dir() and not entry.filename.startswith("third_party/minhook/"):
                    z.writestr(entry.filename, tracked.read(entry))
        for path in sorted(minhook.rglob("*")):
            if path.is_file() and ".git" not in path.relative_to(minhook).parts:
                z.write(path, "third_party/minhook/" + path.relative_to(minhook).as_posix())
        z.writestr("BUILD-INFO.txt", manifest)
    sums = []
    for name in (BINARY_ZIP, SOURCE_ZIP):
        digest = hashlib.sha256((out / name).read_bytes()).hexdigest()
        sums.append(f"{digest}  {name}\n")
    (out / "SHA256SUMS.txt").write_bytes("".join(sums).encode("ascii"))
    print(f"Packaged {COMPONENT} commit {commit} into {out}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "dist")
    args = parser.parse_args()
    package(args.build_dir.resolve(), args.output_dir.resolve())
