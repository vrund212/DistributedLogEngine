#!/usr/bin/env python3
"""Serve the DistributedLogEngine browser console without external packages."""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any


PROJECT_ROOT = Path(__file__).resolve().parents[1]
FRONTEND_ROOT = PROJECT_ROOT / "frontend"
BENCHMARK_DOC = PROJECT_ROOT / "benchmarks" / "benchmark_results.md"


def executable_path() -> Path:
    if os.name == "nt":
        candidates = [
            PROJECT_ROOT / "build" / "Release" / "DistributedLogEngine.exe",
            PROJECT_ROOT / "build" / "Debug" / "DistributedLogEngine.exe",
            PROJECT_ROOT / "build" / "DistributedLogEngine.exe",
        ]
    else:
        candidates = [
            PROJECT_ROOT / "build" / "DistributedLogEngine",
            PROJECT_ROOT / "build" / "Release" / "DistributedLogEngine",
        ]

    for candidate in candidates:
        if candidate.exists():
            return candidate
    return candidates[0]


def read_json_body(handler: SimpleHTTPRequestHandler) -> dict[str, Any]:
    length = int(handler.headers.get("Content-Length", "0"))
    if length <= 0:
        return {}
    raw = handler.rfile.read(length).decode("utf-8")
    return json.loads(raw)


def json_response(handler: SimpleHTTPRequestHandler, status: int, payload: dict[str, Any]) -> None:
    encoded = json.dumps(payload, indent=2).encode("utf-8")
    handler.send_response(status)
    handler.send_header("Content-Type", "application/json")
    handler.send_header("Content-Length", str(len(encoded)))
    handler.end_headers()
    handler.wfile.write(encoded)


def safe_project_path(value: str, default: str) -> Path:
    raw = value.strip() if isinstance(value, str) and value.strip() else default
    path = Path(raw)
    if path.is_absolute():
        resolved = path.resolve()
    else:
        resolved = (PROJECT_ROOT / path).resolve()

    if PROJECT_ROOT.resolve() not in [resolved, *resolved.parents]:
        raise ValueError(f"Path must stay inside project folder: {raw}")
    return resolved


def relative_to_project(path: Path) -> str:
    return str(path.resolve().relative_to(PROJECT_ROOT.resolve()))


def positive_int(value: Any, default: int, name: str) -> int:
    if value in (None, ""):
        return default
    try:
        parsed = int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"{name} must be a positive integer") from exc
    if parsed <= 0:
        raise ValueError(f"{name} must be a positive integer")
    return parsed


def run_command(command: list[str], timeout: int = 180) -> dict[str, Any]:
    completed = subprocess.run(
        command,
        cwd=PROJECT_ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=timeout,
        check=False,
    )
    output = completed.stdout
    if completed.stderr:
        output += ("\n" if output else "") + completed.stderr
    return {
        "returnCode": completed.returncode,
        "output": output.strip(),
        "command": " ".join(command),
    }


class DashboardHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args: Any, **kwargs: Any) -> None:
        super().__init__(*args, directory=str(FRONTEND_ROOT), **kwargs)

    def log_message(self, format: str, *args: Any) -> None:
        sys.stdout.write("[frontend] " + format % args + "\n")

    def do_GET(self) -> None:
        if self.path == "/api/status":
            exe = executable_path()
            json_response(
                self,
                200,
                {
                    "projectRoot": str(PROJECT_ROOT),
                    "executable": str(exe),
                    "executableExists": exe.exists(),
                    "sampleLogExists": (PROJECT_ROOT / "data" / "sample.log").exists(),
                    "validationLogExists": (PROJECT_ROOT / "tests" / "sample_validation.log").exists(),
                    "largeLogExists": (PROJECT_ROOT / "data" / "large.log").exists(),
                },
            )
            return

        if self.path == "/api/benchmark-doc":
            content = BENCHMARK_DOC.read_text(encoding="utf-8") if BENCHMARK_DOC.exists() else ""
            json_response(self, 200, {"content": content})
            return

        super().do_GET()

    def do_POST(self) -> None:
        try:
            if self.path == "/api/run":
                self.handle_run()
                return
            if self.path == "/api/generate":
                self.handle_generate()
                return
            json_response(self, 404, {"error": "Unknown API endpoint"})
        except subprocess.TimeoutExpired:
            json_response(self, 408, {"error": "Command timed out"})
        except Exception as exc:
            json_response(self, 400, {"error": str(exc)})

    def handle_run(self) -> None:
        body = read_json_body(self)
        mode = str(body.get("mode", "single")).strip()
        allowed_modes = {"single", "threaded", "buffered", "benchmark", "coordinator", "split"}
        if mode not in allowed_modes:
            raise ValueError(f"Unsupported mode: {mode}")

        exe = executable_path()
        if not exe.exists():
            raise FileNotFoundError("Executable not found. Build the project first with CMake.")

        file_path = safe_project_path(str(body.get("file", "")), "tests/sample_validation.log")
        threads = positive_int(body.get("threads"), 4, "threads")
        batch_size = positive_int(body.get("batchSize"), 2000, "batchSize")
        chunks = positive_int(body.get("chunks"), 4, "chunks")
        output = safe_project_path(str(body.get("output", "")), "frontend_runs")
        filter_level = str(body.get("filterLevel", "") or "").strip()
        filter_action = str(body.get("filterAction", "") or "").strip()
        filter_user = body.get("filterUser")
        time_window = str(body.get("timeWindow", "minute") or "minute").strip()

        if filter_level and filter_level not in {"INFO", "WARN", "ERROR", "DEBUG"}:
            raise ValueError("filterLevel must be INFO, WARN, ERROR, or DEBUG")
        if time_window not in {"minute", "hour", "none"}:
            raise ValueError("timeWindow must be minute, hour, or none")

        command = [str(exe), "--mode", mode, "--file", relative_to_project(file_path)]

        if mode in {"threaded", "buffered", "benchmark", "coordinator"}:
            command += ["--threads", str(threads)]
        if mode in {"buffered", "benchmark"}:
            command += ["--batch-size", str(batch_size)]
        if mode in {"split", "coordinator"}:
            command += ["--chunks", str(chunks), "--output", relative_to_project(output)]
        if filter_level:
            command += ["--filter-level", filter_level]
        if filter_action:
            command += ["--filter-action", filter_action]
        if filter_user not in (None, ""):
            command += ["--filter-user", str(positive_int(filter_user, 0, "filterUser"))]
        command += ["--time-window", time_window]

        result = run_command(command, timeout=240)
        status = 200 if result["returnCode"] == 0 else 500
        json_response(self, status, result)

    def handle_generate(self) -> None:
        body = read_json_body(self)
        lines = positive_int(body.get("lines"), 100000, "lines")
        output = safe_project_path(str(body.get("output", "")), "data/large.log")
        command = [
            sys.executable,
            str(PROJECT_ROOT / "scripts" / "generate_logs.py"),
            "--lines",
            str(lines),
            "--output",
            relative_to_project(output),
        ]
        result = run_command(command, timeout=240)
        status = 200 if result["returnCode"] == 0 else 500
        json_response(self, status, result)


def main() -> None:
    parser = argparse.ArgumentParser(description="Serve the DistributedLogEngine web console.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8080)
    args = parser.parse_args()

    server = ThreadingHTTPServer((args.host, args.port), DashboardHandler)
    url = f"http://{args.host}:{args.port}"
    print(f"DistributedLogEngine frontend running at {url}")
    print("Press Ctrl+C to stop.")
    server.serve_forever()


if __name__ == "__main__":
    main()
