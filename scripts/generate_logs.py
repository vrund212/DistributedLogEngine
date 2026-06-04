#!/usr/bin/env python3
"""Generate synthetic logs for DistributedLogEngine."""

import argparse
import random
from datetime import datetime, timedelta
from pathlib import Path


LEVELS = ["INFO", "WARN", "ERROR", "DEBUG"]
ACTIONS = [
    "login",
    "logout",
    "payment_success",
    "payment_failed",
    "view_page",
    "update_profile",
    "cache_hit",
    "slow_response",
    "api_call",
    "download",
    "api_timeout",
    "auth_failed",
]


def random_ip() -> str:
    return f"192.168.{random.randint(0, 255)}.{random.randint(1, 254)}"


def generate_logs(lines: int, output: Path) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    current = datetime(2026, 6, 3, 10, 0, 0)

    with output.open("w", encoding="utf-8") as handle:
        for index in range(1, lines + 1):
            level = random.choice(LEVELS)
            user_id = random.randint(1, 100_000)
            action = random.choice(ACTIONS)
            ip = random_ip()
            timestamp = current.strftime("%Y-%m-%d %H:%M:%S")
            handle.write(f"{timestamp} {level} user_id={user_id} action={action} ip={ip}\n")
            current += timedelta(seconds=random.randint(1, 3))

            if index % 100_000 == 0:
                print(f"Generated {index:,} lines")

    print(f"Wrote {lines:,} log lines to {output}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate synthetic log data.")
    parser.add_argument("--lines", type=int, default=1_000_000, help="Number of log lines to generate")
    parser.add_argument("--output", type=Path, default=Path("data/large.log"), help="Output log file")
    args = parser.parse_args()

    if args.lines <= 0:
        raise SystemExit("--lines must be greater than zero")

    generate_logs(args.lines, args.output)


if __name__ == "__main__":
    main()
