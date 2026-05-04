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
from pathlib import Path

import yaml

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
DOCKER_DIR = REPO_ROOT / "docker"
CI_FILE = REPO_ROOT / ".gitlab-ci.yml"
REGISTRY_PREFIX = "registry.gitlab.com/umb-svl/c-to-json/llvm-"


def matrix_versions() -> list[str]:
    """Read the LLVM versions from .gitlab-ci.yml's compile matrix."""
    data = yaml.safe_load(CI_FILE.read_text())
    try:
        rows = data["compile"]["parallel"]["matrix"]
        return [str(v) for row in rows for v in row["VERSION"]]
    except (KeyError, TypeError) as e:
        sys.exit(f"error: could not find compile.parallel.matrix.VERSION in {CI_FILE} ({e})")


def dockerfile_for(version: str) -> Path:
    return DOCKER_DIR / f"llvm-{version}.Dockerfile"


def image_tag(version: str) -> str:
    return f"{REGISTRY_PREFIX}{version}"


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
    print("To add an LLVM version, follow the recipe in:", file=sys.stderr)
    print("  ~/Work/claude-docs/c-to-json/docker.md", file=sys.stderr)
    print("  (section: 'Recipe — adding a new LLVM version')", file=sys.stderr)
    print(file=sys.stderr)
    print("Short version:", file=sys.stderr)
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


def image_exists_locally(version: str) -> bool:
    return subprocess.run(
        ["docker", "image", "inspect", image_tag(version)], capture_output=True
    ).returncode == 0


def validate(version: str) -> None:
    in_matrix = version in matrix_versions()
    has_dockerfile = dockerfile_for(version).exists()
    if not (in_matrix and has_dockerfile):
        explain_missing(version, in_matrix, has_dockerfile)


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


def cmd_list(_: argparse.Namespace) -> int:
    versions = matrix_versions()
    if not versions:
        print("no versions in .gitlab-ci.yml matrix")
        return 0
    print(f"{'version':<10} {'dockerfile':<12} {'local image':<14} registry tag")
    for v in versions:
        df = "yes" if dockerfile_for(v).exists() else "MISSING"
        local = "cached" if image_exists_locally(v) else "-"
        print(f"llvm-{v:<5} {df:<12} {local:<14} {REGISTRY_PREFIX}{v}")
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

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
