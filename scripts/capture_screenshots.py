#!/usr/bin/env python3
"""Capture representative BARTwatch screens on each configured Pebble platform."""

import argparse
from datetime import datetime
import json
import re
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BUILD_DIR = ROOT / "build"
PBW = BUILD_DIR / "BARTwatch.pbw"
KEYS_FILE = BUILD_DIR / "js" / "message_keys.json"
CLI_PLATFORMS = {
    "aplite",
    "basalt",
    "chalk",
    "diorite",
    "emery",
    "flint",
    "gabbro",
}
FAULT_PATTERN = re.compile(
    r"(App|Worker) fault! \{([0-9a-f-]{36})\} PC: (\S+) LR: (\S+)"
)
STARTUP_MARKER = "BARTwatch started"
CRASH_LOG = ROOT / "screenshots" / "CRASH.LOG"


def run_pebble(*args):
    subprocess.run(["pebble", *map(str, args)], cwd=ROOT, check=True)


class CrashLogMonitor:
    def __init__(self, platform, app_uuid):
        self.platform = platform
        self.app_uuid = app_uuid.lower()
        self.crash_pending_restart = False
        self.process = subprocess.Popen(
            ["pebble", "logs", "--emulator", platform, "--no-color"],
            cwd=ROOT,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            bufsize=1,
        )
        self.reader = threading.Thread(target=self._read_logs, daemon=True)
        self.reader.start()
        time.sleep(0.5)
        if self.process.poll() is not None:
            raise RuntimeError(
                f"Pebble log monitor exited early for {platform}; "
                "crash monitoring is unavailable"
            )

    def _append(self, event):
        CRASH_LOG.parent.mkdir(parents=True, exist_ok=True)
        timestamp = datetime.now().astimezone().isoformat(timespec="seconds")
        with CRASH_LOG.open("a", encoding="utf-8") as log:
            log.write(f"[{timestamp}] {self.platform}: {event}\n")
        print(f"Logged crash event to {CRASH_LOG.name}")

    def _read_logs(self):
        for line in self.process.stdout:
            sys.stdout.write(f"[{self.platform} log] {line}")
            sys.stdout.flush()
            fault = FAULT_PATTERN.search(line)
            if fault and fault.group(2).lower() == self.app_uuid:
                self.crash_pending_restart = True
                self._append(
                    f"{fault.group(1)} fault; PC={fault.group(3)} LR={fault.group(4)}"
                )
            elif self.crash_pending_restart and STARTUP_MARKER in line:
                self._append("app restart observed after fault")
                self.crash_pending_restart = False

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.reader.join(timeout=2)


def message(platform, keys, integers=None, strings=None):
    command = ["send-app-message", "--emulator", platform]
    if integers:
        values = (f"{keys[key]}={value}" for key, value in integers.items())
        command.extend(["--int", *values])
    if strings:
        values = (f"{keys[key]}={value}" for key, value in strings.items())
        command.extend(["--string", *values])
    run_pebble(*command)


def seed_screens(platform, keys, dark_mode=False):
    message(
        platform,
        keys,
        integers={
            "CMD": 4,
            "CLOCK_DIGITAL": 1,
            "CLOCK_ANALOG": 0,
            "CLOCK_LARGE": 0,
            "COLOR_BLIND": 0,
            "DARK_MODE": 1 if dark_mode else 0,
            "LABEL_SIZE": 1,
            "COUNTDOWN_SIZE": 2,
            "ANNOUNCEMENTS_ENABLED": 1,
            "DEFAULT_SECTION": 1,
            "ANNOUNCEMENT_FONT_SIZE": 1,
        },
    )
    message(
        platform,
        keys,
        integers={"CMD": 1},
        strings={
            "STATION_ABBR": "EMBR",
            "STATION_NAME": "Embarcadero",
        },
    )
    message(
        platform,
        keys,
        integers={
            "CMD": 6,
            "ANNOUNCEMENT_COUNT": 1,
        },
        strings={
            "ANNOUNCEMENT_TYPE": "SERVICE",
            "ANNOUNCEMENT_SUMMARY": "Sample BART service update",
            "ANNOUNCEMENT_TEXT": (
                "SERVICE: Sample BART service update. "
                "This announcement is included to make screenshots reproducible."
            ),
        },
    )
    item_fields = {
        "ITEM_INDEX": 0,
        "ITEM_COUNT": 1,
        "ITEM_NEXT_MINUTES": 8,
        "ITEM_FOLLOWING_MINUTES": 14,
        "LINE_COLOR": 16711680,
    }
    item_strings = {
        "ITEM_SUBTITLE": "Platform 1",
        "ITEM_ARRIVAL": "5m to Richmond\nArrive 8:42",
        "ITEM_LINE_NAMES": "Red Line",
        "ITEM_LINE_COLORS": "16711680",
        "ITEM_PLATFORM": "1",
        "ITEM_FOLLOWING_PLATFORM": "2",
        "ITEM_TERM_ABBR": "RICH",
        "ITEM_TRAIN_DATA": "8,1,16711680;14,2,16711680",
    }
    for direction, title in ((2, "Richmond"), (0, "Richmond"), (1, "Berryessa")):
        message(
            platform,
            keys,
            integers={"CMD": 2, "DIR_INDEX": direction, **item_fields},
            strings={"ITEM_TITLE": title, **item_strings},
        )


def press(platform, button, settle):
    command = ["pebble", "emu-button", "--emulator", platform, "click", button]
    for attempt in range(3):
        result = subprocess.run(
            command, cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
        )
        if result.returncode == 0:
            if result.stdout:
                print(result.stdout, end="")
            break
        if "Connected, but the watch didn't answer." not in result.stdout or attempt == 2:
            print(result.stdout, file=sys.stderr, end="")
            raise subprocess.CalledProcessError(result.returncode, command)
        time.sleep(1)
    time.sleep(settle)


def capture(platform, name, output_dir, settle):
    path = output_dir / f"{platform}-{name}.png"
    run_pebble("screenshot", "--emulator", platform, "--no-open", path)
    if not path.is_file() or path.stat().st_size == 0:
        raise RuntimeError(f"Pebble did not produce a screenshot at {path}")
    try:
        display_path = path.relative_to(ROOT)
    except ValueError:
        display_path = path
    print(f"Saved {display_path}")
    time.sleep(settle)


def capture_platform(platform, keys, app_uuid, output_dir, startup_wait, settle, dark_mode=False):
    print(f"\n== {platform} ==")
    with tempfile.TemporaryDirectory(prefix="bartwatch-") as temp_dir:
        run_pebble(
            "screenshot",
            "--emulator",
            platform,
            "--no-open",
            Path(temp_dir) / "emulator-start.png",
        )
        monitor = CrashLogMonitor(platform, app_uuid)
        try:
            run_pebble("install", "--emulator", platform, PBW)
            time.sleep(startup_wait)
            seed_screens(platform, keys, dark_mode=dark_mode)
            time.sleep(settle)

            capture(platform, "overview", output_dir, settle)
            press(platform, "select", settle)
            capture(platform, "announcement", output_dir, settle)
            press(platform, "back", settle)
            press(platform, "down", settle)
            capture(platform, "favorites", output_dir, settle)
            press(platform, "down", settle)
            capture(platform, "departures", output_dir, settle)
            press(platform, "select", settle)
            capture(platform, "train-queue", output_dir, settle)

            press(platform, "select", settle)
            press(platform, "select", settle)
            message(
                platform,
                keys,
                integers={
                    "CMD": 5,
                    "REQUEST_ID": 2,
                    "ARRIVAL_COUNT": 4,
                    "ARRIVAL_OFFSET": 0,
                },
                strings={
                    "ARRIVAL_DATA": "EMBR,642,648;MONT,647,653;POWL,652,658;CIVC,657,663;"
                },
            )
            time.sleep(settle)
            capture(platform, "followed-train", output_dir, settle)

            press(platform, "select", settle)
            press(platform, "select", settle)
            capture(platform, "station-arrivals", output_dir, settle)

            press(platform, "back", settle)
            press(platform, "back", settle)
            press(platform, "back", settle)
            press(platform, "select", settle)
            capture(platform, "station-picker", output_dir, settle)
        except (RuntimeError, subprocess.CalledProcessError):
            time.sleep(2)
            raise
        finally:
            monitor.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--platform",
        action="append",
        help="Capture only this configured platform; may be supplied more than once.",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=ROOT / "screenshots" / "generated",
        help="Screenshot output directory (default: screenshots/generated).",
    )
    parser.add_argument(
        "--startup-wait",
        type=float,
        default=5.0,
        help="Seconds to wait after installing the app on each emulator.",
    )
    parser.add_argument(
        "--settle",
        type=float,
        default=3.0,
        help="Seconds to wait after injecting data or pressing a button.",
    )
    parser.add_argument(
        "--skip-build",
        action="store_true",
        help="Use the existing build/BARTwatch.pbw instead of building first.",
    )
    parser.add_argument(
        "--dark-mode",
        action="store_true",
        help="Enable dark mode when seeding settings for screenshots.",
    )
    args = parser.parse_args()

    manifest = json.loads((ROOT / "package.json").read_text())
    configured = manifest["pebble"]["targetPlatforms"]
    platforms = args.platform or configured
    invalid = [platform for platform in platforms if platform not in configured]
    unsupported = [platform for platform in platforms if platform not in CLI_PLATFORMS]
    if invalid:
        parser.error(f"not configured in package.json: {', '.join(invalid)}")
    if unsupported:
        parser.error(f"not supported by the Pebble CLI: {', '.join(unsupported)}")
    if args.startup_wait < 0 or args.settle < 0:
        parser.error("wait durations cannot be negative")

    if not args.skip_build:
        run_pebble("build")
    if not PBW.is_file():
        parser.error(f"app bundle not found: {PBW}; run pebble build first")
    if not KEYS_FILE.is_file():
        parser.error(f"generated message keys not found: {KEYS_FILE}; run pebble build first")
    keys = json.loads(KEYS_FILE.read_text())
    app_uuid = manifest["pebble"].get("uuid")
    if "CMD" not in keys or not app_uuid:
        parser.error("project manifest or generated message-key file is incomplete")
    args.output = args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=True)

    try:
        for platform in platforms:
            capture_platform(platform, keys, app_uuid, args.output, args.startup_wait, args.settle, dark_mode=args.dark_mode)
    except subprocess.CalledProcessError as error:
        print(f"Pebble command failed with exit code {error.returncode}", file=sys.stderr)
        return error.returncode
    except RuntimeError as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
