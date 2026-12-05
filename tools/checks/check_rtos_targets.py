#!/usr/bin/env python3
"""Check product-local RTOS target copies.

Under docs/device-model.md a target that switches RTOS is copied and owns
FreeRTOSConfig.h and freertos.c. The FreeRTOS kernel itself stays under
infra/third_party; shared domains/components must not include it.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
SHARED = ("domains", "components")
FREERTOS_HEADERS = {
    "FreeRTOS.h", "task.h", "queue.h", "semphr.h", "timers.h",
    "event_groups.h", "stream_buffer.h", "portmacro.h", "FreeRTOSConfig.h",
}
OS_SYMBOLS = re.compile(
    r"\b(xTaskCreate|xQueueCreate|xSemaphoreCreate|vTaskDelay|vTaskStartScheduler|"
    r"xTaskGetTickCount|TaskHandle_t|QueueHandle_t|SemaphoreHandle_t|"
    r"TickType_t|portMAX_DELAY|pdMS_TO_TICKS)\b")


def target_dirs():
    base = os.path.join(ROOT, "targets")
    if not os.path.isdir(base):
        return []
    found = []
    for line in sorted(os.listdir(base)):
        line_dir = os.path.join(base, line)
        if not os.path.isdir(line_dir):
            continue
        for name in sorted(os.listdir(line_dir)):
            app = os.path.join(line_dir, name, "app")
            if os.path.isfile(os.path.join(app, "entry_freertos.c")):
                found.append(os.path.join(line_dir, name))
    return found


def main():
    failures = []
    for target in target_dirs():
        app = os.path.join(target, "app")
        for required in ("entry_freertos.c", "FreeRTOSConfig.h",
                         "entry_baremetal.c", "app_core.c"):
            if not os.path.isfile(os.path.join(app, required)):
                failures.append(f"{os.path.relpath(app, ROOT)} missing {required}")
        # The shared zero-OS core must stay OS-free. Its two entries own the
        # kernel API; the product wiring may call the save hooks only.
        app_core = os.path.join(app, "app_core.c")
        if os.path.isfile(app_core):
            text = open(app_core, encoding="utf-8", errors="replace").read()
            for line in text.splitlines():
                match = INCLUDE.match(line)
                if match and os.path.basename(match.group(1)) in FREERTOS_HEADERS:
                    failures.append(
                        f"{os.path.relpath(app_core, ROOT)} includes FreeRTOS "
                        f"header {match.group(1)}")
            if OS_SYMBOLS.search(text):
                failures.append(
                    f"{os.path.relpath(app_core, ROOT)} uses an OS symbol; "
                    "keep the runtime core OS-free")
        entry = os.path.join(app, "entry_freertos.c")
        if os.path.isfile(entry):
            text = open(entry, encoding="utf-8", errors="replace").read()
            if "xTaskCreateStatic" not in text or "xSemaphoreCreateBinaryStatic" not in text:
                failures.append(
                    f"{os.path.relpath(entry, ROOT)} must create tasks and the "
                    "save signal statically")
            if re.search(r"\bxTaskCreate\(", text):
                failures.append(
                    f"{os.path.relpath(entry, ROOT)} uses the dynamic "
                    "xTaskCreate; the product has no kernel heap")
        for dirpath, _dirs, files in os.walk(target):
            for name in files:
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, ROOT)
                if "FreeRTOS-Kernel" in rel:
                    failures.append(f"{rel}: kernel must stay in infra/third_party")
                if not name.endswith((".c", ".h")):
                    continue
                with open(path, encoding="utf-8", errors="replace") as handle:
                    for line in handle:
                        match = INCLUDE.match(line)
                        if match and "targets/" in match.group(1) \
                                and not match.group(1).startswith(
                                    os.path.relpath(target, ROOT) + "/"):
                            failures.append(
                                f"{rel} includes another target: {match.group(1)}")
    for layer in SHARED:
        for dirpath, _dirs, files in os.walk(os.path.join(ROOT, layer)):
            for name in files:
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, ROOT)
                with open(path, encoding="utf-8", errors="replace") as handle:
                    for line in handle:
                        match = INCLUDE.match(line)
                        if match and os.path.basename(match.group(1)) in FREERTOS_HEADERS:
                            failures.append(
                                f"{rel} includes FreeRTOS header {match.group(1)}")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"rtos targets ok ({len(target_dirs())} copied target(s))")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
