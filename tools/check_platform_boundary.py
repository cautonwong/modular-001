#!/usr/bin/env python3
"""Enforce the platform boundary.

Vendor SoC HAL and RTOS code may live unchanged under infra/soc or infra/rtos
and include their own headers. The product target may include and call them to
adapt component ports. Shared application, domain and component code must stay
platform-free, and only target/infra implementation code may call RTOS
scheduling APIs directly. Legacy application and domain directories are
reported as staging debt, not failed, until they leave the staging list.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAYERS = ("application", "domain", "components", "infra")
PLATFORM_PREFIXES = (
    "infra/soc/",
    "infra/rtos/",
    "targets/",
    "zephyr/",
)
PLATFORM_HEADERS = {
    "zephyr.h",
    "cpu_surport.h",
    "target.h",
    "lib_gpio.h",
    "lib_uart.h",
    "lib_clk.h",
    "rn8318.h",
    "rn8209.h",
}
# Platform implementations are allowed to include their own SDK headers.
PLATFORM_IMPLEMENTATION = (
    os.path.join("infra", "soc"),
    os.path.join("infra", "rtos"),
    os.path.join("infra", "boot"),
)
STAGING = (
    os.path.join("application", "apps"),
    os.path.join("application", "adapters"),
    os.path.join("application", "upgrade"),
    os.path.join("domain", "metering", "legacy"),
    os.path.join("domain", "tariff", "legacy"),
    os.path.join("domain", "events", "legacy"),
    os.path.join("domain", "freeze", "legacy"),
    os.path.join("domain", "load_control", "legacy"),
    os.path.join("domain", "display", "legacy"),
)
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
RTOS_CALL = re.compile(
    r"\b(ndv_timer_\w+|ndv_tasklet\w*|send_mesg|recv_mesg|"
    r"tasklet_create|tasklet_start|k_timer\w*|k_thread\w*|k_mutex\w*|"
    r"k_msgq\w*)\s*\("
)


def is_platform(include):
    return include.startswith(PLATFORM_PREFIXES) or include in PLATFORM_HEADERS


def in_paths(path, roots):
    return any(path == root or path.startswith(root + os.sep) for root in roots)


def main():
    failures = []
    staging = []
    for layer in LAYERS:
        for dirpath, _dirs, files in os.walk(os.path.join(ROOT, layer)):
            rel_dir = os.path.relpath(dirpath, ROOT)
            if in_paths(rel_dir, PLATFORM_IMPLEMENTATION):
                continue
            for name in files:
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, ROOT)
                with open(path, encoding="utf-8", errors="replace") as handle:
                    for number, line in enumerate(handle, 1):
                        match = INCLUDE.match(line)
                        rtos = RTOS_CALL.search(line)
                        if (match and is_platform(match.group(1))) or rtos:
                            what = match.group(1) if match and is_platform(match.group(1)) else rtos.group(1)
                            entry = f"{rel}:{number}: {what}"
                            if in_paths(rel_dir, STAGING):
                                staging.append(entry)
                            else:
                                failures.append(entry)
    for entry in failures:
        print(f"FAIL {entry}")
    print(f"platform boundary ok ({len(staging)} staging include(s))")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
