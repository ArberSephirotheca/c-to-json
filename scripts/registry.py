#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pyyaml>=6"]
# ///
"""Build and push c-to-json's per-LLVM Docker images.

The list of supported LLVM versions is sourced from .gitlab-ci.yml's
`compile.parallel.matrix` — that file is the single source of truth.

`build` and `push` accept one or more versions; each is processed in
turn. The script exits non-zero on the first failure (subsequent
versions are skipped).
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
import uuid
from pathlib import Path

import yaml

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
DOCKER_DIR = REPO_ROOT / "docker"
CI_FILE = REPO_ROOT / ".gitlab-ci.yml"
REGISTRY_BASE = "registry.gitlab.com/umb-svl/c-to-json"
REGISTRY_PREFIX = f"{REGISTRY_BASE}/llvm-"


def is_matrix_version(name: str) -> bool:
    """Numeric names are LLVM versions managed by the compile matrix; everything
    else is an ad-hoc image (e.g. win) keyed only on its Dockerfile."""
    return name.isdigit()


def matrix_versions() -> list[str]:
    """Read the LLVM versions from .gitlab-ci.yml's compile matrix."""
    data = yaml.safe_load(CI_FILE.read_text())
    try:
        rows = data["compile"]["parallel"]["matrix"]
        return [str(v) for row in rows for v in row["VERSION"]]
    except (KeyError, TypeError) as e:
        sys.exit(f"error: could not find compile.parallel.matrix.VERSION in {CI_FILE} ({e})")


def dockerfile_for(name: str) -> Path:
    if is_matrix_version(name):
        return DOCKER_DIR / f"llvm-{name}.Dockerfile"
    return DOCKER_DIR / f"{name}.Dockerfile"


def image_tag(name: str) -> str:
    if is_matrix_version(name):
        return f"{REGISTRY_PREFIX}{name}"
    return f"{REGISTRY_BASE}/{name}"


def special_images() -> list[str]:
    """Names of Dockerfiles in docker/ that don't follow the llvm-<N> matrix
    convention (e.g. win)."""
    return sorted(
        df.stem
        for df in DOCKER_DIR.glob("*.Dockerfile")
        if not df.stem.startswith("llvm-")
    )


def require_docker() -> None:
    if not shutil.which("docker"):
        sys.exit("error: `docker` is not on PATH")


def explain_missing(version: str, in_matrix: bool, has_dockerfile: bool) -> None:
    """Print actionable guidance and exit 1."""
    matrix = matrix_versions()
    print(f"error: LLVM {version} is not fully wired up.", file=sys.stderr)
    print(f"  in .gitlab-ci.yml matrix: {'yes' if in_matrix else 'no'}", file=sys.stderr)
    print(
        f"  docker/llvm-{version}.Dockerfile present: {'yes' if has_dockerfile else 'no'}",
        file=sys.stderr,
    )
    print(f"  versions currently in matrix: {', '.join(matrix) or '(none)'}", file=sys.stderr)
    print(file=sys.stderr)
    print("To add an LLVM version:", file=sys.stderr)
    if not has_dockerfile:
        print(
            f"  - copy a recent docker/llvm-N.Dockerfile to docker/llvm-{version}.Dockerfile",
            file=sys.stderr,
        )
        print(f"    and bump every version reference inside", file=sys.stderr)
        print(f"  - add an `llvm-{version}` service block to docker/docker-compose.yml",
              file=sys.stderr)
    if not in_matrix:
        print(f"  - add \"{version}\" to compile.parallel.matrix.VERSION in .gitlab-ci.yml",
              file=sys.stderr)
        print(f"  - add a `gitlab-compile-{version}` target in the top-level Makefile",
              file=sys.stderr)
    sys.exit(1)


def image_exists_locally(name: str) -> bool:
    return subprocess.run(
        ["docker", "image", "inspect", image_tag(name)], capture_output=True
    ).returncode == 0


def validate(name: str) -> None:
    df = dockerfile_for(name)
    if is_matrix_version(name):
        in_matrix = name in matrix_versions()
        if not (in_matrix and df.exists()):
            explain_missing(name, in_matrix, df.exists())
    elif not df.exists():
        sys.exit(f"error: {df} not found")


def run(cmd: list[str]) -> int:
    """Print the command, then run it with stdout/stderr inherited from the parent."""
    print("$", " ".join(cmd), flush=True)
    return subprocess.call(cmd)


def build_one(version: str) -> int:
    return run([
        "docker", "build",
        "-f", str(dockerfile_for(version)),
        "-t", image_tag(version),
        str(REPO_ROOT),
    ])


def push_one(version: str) -> int:
    if not image_exists_locally(version):
        print(
            f"error: {image_tag(version)} is not in the local docker cache.\n"
            f"hint: run `{Path(__file__).name} build {version}` first.",
            file=sys.stderr,
        )
        return 1
    return run(["docker", "push", image_tag(version)])


def cmd_build(args: argparse.Namespace) -> int:
    require_docker()
    for v in args.versions:
        validate(v)
    for v in args.versions:
        rc = build_one(v)
        if rc:
            return rc
    return 0


def cmd_push(args: argparse.Namespace) -> int:
    require_docker()
    for v in args.versions:
        validate(v)
    for v in args.versions:
        rc = push_one(v)
        if rc:
            return rc
    return 0


def cmd_test(args: argparse.Namespace) -> int:
    """Run a command inside an image with the repo bind-mounted read-only and
    a tmpfs at /src/build so the host's build/ directory is never touched."""
    require_docker()
    validate(args.image)
    if not image_exists_locally(args.image):
        print(
            f"error: {image_tag(args.image)} is not in the local docker cache.\n"
            f"hint: run `{Path(__file__).name} build {args.image}` first.",
            file=sys.stderr,
        )
        return 1
    tty_flags = ["-it"] if sys.stdin.isatty() else []
    return run([
        "docker", "run", "--rm", *tty_flags,
        "--mount", f"type=bind,source={REPO_ROOT},target=/src,readonly",
        "--tmpfs", "/src/build:rw,exec,size=2g",
        "-w", "/src",
        image_tag(args.image),
        "bash", "-c", args.cmd,
    ])


def cmd_extract(args: argparse.Namespace) -> int:
    """Build the project inside an image, then `docker cp` the bdist archive
    out. Saves to the current directory under the archive's own name unless
    -o overrides. The image's Makefile picks the format (.tar.bz2 on
    Linux/mac matrix, .zip on the Windows cross image)."""
    require_docker()
    validate(args.image)
    if not image_exists_locally(args.image):
        print(
            f"error: {image_tag(args.image)} is not in the local docker cache.\n"
            f"hint: run `{Path(__file__).name} build {args.image}` first.",
            file=sys.stderr,
        )
        return 1
    container = f"c-to-json-extract-{uuid.uuid4().hex[:8]}"
    rc = run([
        "docker", "run", "--name", container,
        "--mount", f"type=bind,source={REPO_ROOT},target=/src,readonly",
        "--tmpfs", "/src/build:rw,exec,size=2g",
        "-w", "/src",
        image_tag(args.image),
        "bash", "-c",
        "make && make bdist && mkdir -p /out && cp build/c-to-json-bin.* /out/",
    ])
    try:
        if rc:
            return rc
        with tempfile.TemporaryDirectory() as staging:
            cp_rc = run(["docker", "cp", f"{container}:/out/.", staging])
            if cp_rc:
                return cp_rc
            files = list(Path(staging).iterdir())
            if not files:
                print("error: build succeeded but /out is empty", file=sys.stderr)
                return 1
            src = files[0]
            dest = Path(args.output).resolve() if args.output else Path.cwd() / src.name
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(src), str(dest))
            print(f"Wrote: {dest}")
            return 0
    finally:
        subprocess.run(["docker", "rm", container], capture_output=True)


def cmd_list(_: argparse.Namespace) -> int:
    versions = matrix_versions()
    specials = special_images()
    if not versions and not specials:
        print("no images defined")
        return 0
    print(f"{'name':<18} {'dockerfile':<12} {'local image':<14} registry tag")
    for v in versions:
        df = "yes" if dockerfile_for(v).exists() else "MISSING"
        local = "cached" if image_exists_locally(v) else "-"
        print(f"llvm-{v:<13} {df:<12} {local:<14} {image_tag(v)}")
    for name in specials:
        local = "cached" if image_exists_locally(name) else "-"
        print(f"{name:<18} {'yes':<12} {local:<14} {image_tag(name)}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    sub = parser.add_subparsers(dest="cmd", required=True, metavar="COMMAND")

    p_build = sub.add_parser(
        "build", help="build the image(s) for one or more LLVM versions"
    )
    p_build.add_argument(
        "versions", nargs="+", metavar="VERSION", help="LLVM major version(s) (e.g. 15 16 17)"
    )
    p_build.set_defaults(func=cmd_build)

    p_push = sub.add_parser(
        "push", help="push image(s) to GitLab's registry for one or more LLVM versions"
    )
    p_push.add_argument(
        "versions", nargs="+", metavar="VERSION", help="LLVM major version(s) (e.g. 15 16 17)"
    )
    p_push.set_defaults(func=cmd_push)

    p_list = sub.add_parser("list", help="list versions from the CI matrix and their state")
    p_list.set_defaults(func=cmd_list)

    p_test = sub.add_parser(
        "test",
        help="run a command in an image with the repo bind-mounted read-only "
             "(host build/ is preserved via tmpfs)",
    )
    p_test.add_argument("image", help="image name (e.g. win, or 22 for llvm-22)")
    p_test.add_argument(
        "cmd", nargs="?", default="make",
        help="shell command to run (default: make). Quote multi-arg commands.",
    )
    p_test.set_defaults(func=cmd_test)

    p_extract = sub.add_parser(
        "extract",
        help="build inside an image and `docker cp` the bdist archive out "
             "(default: into the current directory under its own name)",
    )
    p_extract.add_argument("image", help="image name (e.g. win, or 22 for llvm-22)")
    p_extract.add_argument(
        "-o", "--output", default=None,
        help="destination file path (default: ./<artifact-name>)",
    )
    p_extract.set_defaults(func=cmd_extract)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
