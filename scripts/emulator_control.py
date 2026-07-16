#!/usr/bin/env python3
"""Deterministic install, launch, control, and capture for Pebble QEMU."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import time
from pathlib import Path
from uuid import UUID

from libpebble2.communication import PebbleConnection
from libpebble2.protocol.apps import AppRunState, AppRunStateStart
from pebble_tool.sdk import get_sdk_persist_dir
from pebble_tool.sdk.emulator import ManagedEmulatorTransport


APP_UUID = UUID("fd4eba65-5fbc-4ddf-8928-1de3825dd0b9")
PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_PLATFORM = "gabbro"
FRAME_SETTLE_SECONDS = 0.4


def pebble(*arguments: str) -> None:
    subprocess.run(["pebble", *arguments], cwd=PROJECT_ROOT, check=True)


def launch(platform: str) -> None:
    transport = ManagedEmulatorTransport(platform)
    connection = PebbleConnection(transport)
    connection.connect()
    connection.run_async()
    try:
        connection.send_packet(AppRunState(data=AppRunStateStart(uuid=APP_UUID)))
    finally:
        if transport.ws is not None:
            transport.ws.close()


def screenshot(platform: str, output: Path) -> Path:
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    pebble("screenshot", "--emulator", platform, "--no-open", str(output))
    return output


def start(platform: str, output: Path) -> None:
    pebble("build")
    pebble("kill", "--force")
    shutil.rmtree(get_sdk_persist_dir(platform), ignore_errors=True)
    pebble("install", "--emulator", platform)
    launch(platform)
    time.sleep(0.75)
    screenshot(platform, output)


def button(platform: str, name: str) -> None:
    pebble("emu-button", "click", name, "--emulator", platform)
    # Wait for the framebuffer update so the next screenshot is deterministic.
    time.sleep(FRAME_SETTLE_SECONDS)


def install_fixture(platform: str) -> None:
    environment = os.environ.copy()
    environment["RINGVIEW_SCREENSHOT_FIXTURE"] = "1"
    subprocess.run(["pebble", "build"], cwd=PROJECT_ROOT, check=True,
                   env=environment)
    pebble("kill", "--force")
    shutil.rmtree(get_sdk_persist_dir(platform), ignore_errors=True)
    pebble("install", "--emulator", platform)
    launch(platform)
    time.sleep(0.75)


def gallery(platform: str, output: Path) -> None:
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    def capture(name: str) -> None:
        screenshot(platform, output / name)

    capture("01-readiness.png")
    button(platform, "select")
    capture("02-readiness-detail.png")
    button(platform, "back")
    button(platform, "down")
    capture("03-sleep.png")
    button(platform, "select")
    capture("04-sleep-last-night.png")
    button(platform, "down")
    capture("05-sleep-trend.png")
    button(platform, "back")
    button(platform, "down")
    capture("06-activity.png")
    button(platform, "select")
    capture("07-activity-detail.png")
    button(platform, "back")
    button(platform, "down")
    capture("08-heart-rate.png")
    button(platform, "select")
    capture("09-heart-rate-detail.png")
    button(platform, "back")
    button(platform, "down")
    capture("10-stress.png")
    button(platform, "select")
    capture("11-stress-detail.png")


def store_gallery(platform: str, output: Path) -> None:
    install_fixture(platform)
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    def capture(name: str) -> None:
        screenshot(platform, output / name)

    capture("01-readiness.png")
    button(platform, "down")
    button(platform, "select")
    capture("02-sleep-last-night.png")
    button(platform, "back")
    button(platform, "down")
    capture("03-activity.png")
    button(platform, "down")
    button(platform, "select")
    capture("04-heart-rate-today.png")
    button(platform, "back")
    button(platform, "down")
    capture("05-stress.png")


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description="Manage RingView in Pebble QEMU.")
    result.add_argument("--platform", default=DEFAULT_PLATFORM,
                        choices=("gabbro", "emery"))
    subcommands = result.add_subparsers(dest="command", required=True)

    start_parser = subcommands.add_parser(
        "start", help="Build, reset, install, launch, and capture"
    )
    start_parser.add_argument("output", nargs="?", type=Path)
    subcommands.add_parser("launch", help="Launch the already-installed watchface")
    shot_parser = subcommands.add_parser("shot", help="Capture the watch screen")
    shot_parser.add_argument("output", type=Path)
    gallery_parser = subcommands.add_parser(
        "gallery", help="Capture every populated overview and detail screen"
    )
    gallery_parser.add_argument("output", type=Path)
    store_parser = subcommands.add_parser(
        "store-gallery", help="Build fixture and capture five store screenshots"
    )
    store_parser.add_argument("output", type=Path)
    button_parser = subcommands.add_parser("button", help="Click a hardware button")
    button_parser.add_argument("name", choices=("back", "up", "select", "down"))
    return result


def main() -> None:
    arguments = parser().parse_args()
    if arguments.command == "start":
        output = arguments.output or PROJECT_ROOT / "screenshots" / (
            f"emulator-{arguments.platform}.png"
        )
        start(arguments.platform, output)
    elif arguments.command == "launch":
        launch(arguments.platform)
    elif arguments.command == "shot":
        screenshot(arguments.platform, arguments.output)
    elif arguments.command == "gallery":
        gallery(arguments.platform, arguments.output)
    elif arguments.command == "store-gallery":
        store_gallery(arguments.platform, arguments.output)
    elif arguments.command == "button":
        button(arguments.platform, arguments.name)


if __name__ == "__main__":
    main()
