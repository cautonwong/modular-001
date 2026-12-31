from __future__ import annotations

from pathlib import Path

from cases import case

TARGET = "targets/drive/bldc_pump"


def read(root: Path, relative: str) -> str:
    path = root / relative
    assert path.is_file(), f"missing {relative}"
    return path.read_text(encoding="utf-8")


@case(
    "drive_bldc.contract",
    "the BLDC pump target declares its realtime safety manifest, board resources, "
    "MCXN947 build and protected control loop",
    ("drive", "bldc", "target"),
)
def drive_bldc_contract(ctx):
    root = Path(ctx.harness.root)
    product = read(root, f"{TARGET}/product.toml")
    for needle in (
        "schema_version = 2",
        'name = "drive_bldc_pump"',
        'line = "drive"',
        'target = "bldc_pump"',
        'soc = "nxp/mcxn947"',
        'domains = ["domain.drive"]',
        'profiles = ["profiles.drive_pump"]',
        'tier = "L2"',
        'hard_loop_us = 40',
        'critical_section_max_us = 5',
        'direct_bypass = ["pwm_trip"]',
        'name = "dma_blocks"',
        'full_policy = "drop_old"',
        'region = "fault_log"',
        "[budgets.bldc_pump_baremetal]",
    ):
        assert needle in product, f"product.toml missing {needle}"
    assert "order =" not in product, "v2 product must not carry hand-written order"
    module = read(root, f"{TARGET}/module.cmake")
    assert "hfp_module_unit(target.drive.bldc_pump product)" in module
    assert "bldc_board.c" in module
    assert "entry_baremetal.c" in module
    assert "board/board.c" not in module
    board = read(root, f"{TARGET}/board/bldc_board.c")
    assert "nd_cycle_counter_init()" in board
    assert "write_pwm" in board and "read_adc" in board
    resources = read(root, f"{TARGET}/board/board_resources.h")
    assert "BOARD_PWM_UPDATE_DMA" in resources
    assert "BOARD_ADC_SAMPLE_DMA" in resources
    build = read(root, f"{TARGET}/build/CMakeLists.txt")
    assert "--cmake bldc_pump" in build
    assert "hfp_visibility.cmake" in build
    assert "mcxn947.ld" in build
    assert "-mcpu=cortex-m33" in build
    entry = read(root, f"{TARGET}/app/entry_baremetal.c")
    app = read(root, f"{TARGET}/app/app_core.c")
    assert "nd_bldc_pump_step" in entry and "nd_bldc_pump_step" in app
    assert "nd_pwm_adc_sync_trip_zero" in app
