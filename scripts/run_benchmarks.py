#!/usr/bin/env python3
"""Build DistributedLogEngine, generate data if needed, and run benchmark mode."""

import argparse
import platform
import subprocess
import sys
from pathlib import Path


def run(command: list[str], cwd: Path) -> None:
    print("+", " ".join(command))
    subprocess.run(command, cwd=cwd, check=True)


def find_executable(build_dir: Path) -> Path:
    name = "DistributedLogEngine.exe" if platform.system() == "Windows" else "DistributedLogEngine"
    candidates = [
        build_dir / name,
        build_dir / "Release" / name,
        build_dir / "Debug" / name,
        build_dir / "RelWithDebInfo" / name,
    ]

    for candidate in candidates:
        if candidate.exists():
            return candidate

    raise FileNotFoundError(f"Could not find {name} under {build_dir}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build and benchmark DistributedLogEngine.")
    parser.add_argument("--lines", type=int, default=100_000, help="Generated log lines if input is missing")
    parser.add_argument("--file", type=Path, default=Path("data/large.log"), help="Benchmark input file")
    parser.add_argument("--threads", type=int, default=8, help="Worker thread count")
    parser.add_argument("--batch-size", type=int, default=10_000, help="Buffered batch size")
    parser.add_argument("--build-dir", type=Path, default=Path("build"), help="CMake build directory")
    args = parser.parse_args()

    if args.lines <= 0:
        raise SystemExit("--lines must be greater than zero")
    if args.threads <= 0:
        raise SystemExit("--threads must be greater than zero")
    if args.batch_size <= 0:
        raise SystemExit("--batch-size must be greater than zero")

    project_root = Path(__file__).resolve().parents[1]
    build_dir = project_root / args.build_dir
    log_file = args.file if args.file.is_absolute() else project_root / args.file

    run(["cmake", "-S", ".", "-B", str(build_dir)], cwd=project_root)
    run(["cmake", "--build", str(build_dir), "--config", "Release"], cwd=project_root)

    if not log_file.exists():
        run(
            [
                sys.executable,
                "scripts/generate_logs.py",
                "--lines",
                str(args.lines),
                "--output",
                str(log_file),
            ],
            cwd=project_root,
        )

    executable = find_executable(build_dir)
    run(
        [
            str(executable),
            "--mode",
            "benchmark",
            "--file",
            str(log_file),
            "--threads",
            str(args.threads),
            "--batch-size",
            str(args.batch_size),
        ],
        cwd=project_root,
    )


if __name__ == "__main__":
    main()
