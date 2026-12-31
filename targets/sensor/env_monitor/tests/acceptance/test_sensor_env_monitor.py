from __future__ import annotations

from pathlib import Path

from cases import case

TARGET = "targets/sensor/env_monitor"


def read(root: Path, relative: str) -> str:
    path = root / relative
    assert path.is_file(), f"missing {relative}"
    return path.read_text(encoding="utf-8")


@case(
    "sensor_env_monitor.contract",
    "the environment monitor target declares its STM32U5 build, board resources, "
    "sensor/Modbus manifest, and alarm-guarded step loop",
    ("sensor", "env_monitor", "target"),
)
def sensor_env_monitor_contract(ctx):
    root = Path(ctx.harness.root)
    product = read(root, f"{TARGET}/product.toml")
    for needle in (
        "schema_version = 2",
        'name = "sensor_env_monitor"',
        'line = "sensor"',
        'target = "env_monitor"',
        'soc = "st/stm32u5"',
        'domains = ["domain.sensor"]',
        'profiles = ["profiles.env_modbus"]',
        'tier = "L1"',
        "hard_loop_us = 10000",
        "critical_section_max_us = 10",
        'name = "sample_blocks"',
        'full_policy = "drop_old"',
        'region = "alarm_log"',
        "[budgets.env_monitor_baremetal]",
    ):
        assert needle in product, f"product.toml missing {needle}"
    assert "order =" not in product, "v2 product must not carry hand-written order"
    module = read(root, f"{TARGET}/module.cmake")
    assert "hfp_module_unit(target.sensor.env_monitor product)" in module
    assert "env_board.c" in module
    assert "entry_baremetal.c" in module
    resources = read(root, f"{TARGET}/board/board_resources.h")
    assert "BOARD_I2C_TX_DMA" in resources
    assert "BOARD_UART_TX_DMA" in resources
    build = read(root, f"{TARGET}/build/CMakeLists.txt")
    assert "--cmake env_monitor" in build
    assert "hfp_visibility.cmake" in build
    assert "stm32u5.ld" in build
    assert "-mcpu=cortex-m33" in build
    entry = read(root, f"{TARGET}/app/entry_baremetal.c")
    app = read(root, f"{TARGET}/app/app_core.c")
    assert "nd_cycle_counter_init()" in entry
    assert "nd_env_monitor_step" in app
