#!/usr/bin/env python3
"""Zero-center-change scaffolds for targets, domains, boards, drivers and protocols."""
from __future__ import annotations

import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
if str(TOOLS / "generators") not in sys.path:
    sys.path.insert(0, str(TOOLS / "generators"))
import modules
import new_module

ROOT = Path(__file__).resolve().parents[2]
SEGMENT = re.compile(r"^[a-z][a-z0-9_-]*$")
SOC = re.compile(r"^[a-z0-9_]+/[a-z0-9_]+$")
RTOS = ("baremetal", "freertos", "threadx", "zephyr", "ucos3", "rtthread")


class ScaffoldError(Exception):
    pass


def _ident(name: str) -> str:
    return re.sub(r"[^a-zA-Z0-9_]", "_", name)


def _upper(name: str) -> str:
    return _ident(name).upper()


def _write(path: Path, text: str, files: list[str], root: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    files.append(path.relative_to(root).as_posix())


def _split_pair(value: str, what: str) -> tuple[str, str]:
    parts = value.split("/")
    if len(parts) != 2 or not all(SEGMENT.match(part) for part in parts):
        raise ScaffoldError(f"{what} must be <a>/<b> with lowercase segments: {value!r}")
    return parts[0], parts[1]


def _module_shell(root: Path, name: str, descriptor: str, files: list[str]) -> None:
    code, message = new_module.generate(root, name)
    if code != 0:
        raise ScaffoldError(message)
    module_dir = root / "modules" / name
    (module_dir / "module.cmake").write_text(descriptor, encoding="utf-8")
    for relative in (f"modules/{name}/hfp-module.yml",
                     f"modules/{name}/module.cmake"):
        if relative not in files:
            files.append(relative)


def _register_test_owner(root: Path, owner: str, test_relative: str,
                         files: list[str]) -> None:
    registry = root / "tools" / "module_test_owners.txt"
    if not registry.is_file():
        return
    text = registry.read_text(encoding="utf-8")
    entry = f"{owner}|{test_relative}"
    if entry in text.splitlines():
        return
    if text and not text.endswith("\n"):
        text += "\n"
    text += entry + "\n"
    registry.write_text(text, encoding="utf-8")
    relative = registry.relative_to(root).as_posix()
    if relative not in files:
        files.append(relative)


def new_domain(root: Path, name: str) -> list[str]:
    root = Path(root).resolve()
    if not SEGMENT.match(name):
        raise ScaffoldError(f"domain name must match ^[a-z][a-z0-9_-]*$: {name!r}")
    target = root / "domains" / name
    if target.exists():
        raise ScaffoldError(f"domains/{name} already exists")
    cname = _ident(name)
    upper = _upper(name)
    files: list[str] = []
    header = f"""#ifndef ND_DOMAIN_{upper}_H
#define ND_DOMAIN_{upper}_H

#include <stdint.h>

#define ND_{upper}_STORAGE_BYTES 32u

typedef union {{
    uint64_t align;
    uint8_t bytes[ND_{upper}_STORAGE_BYTES];
}} nd_{cname}_storage_t;

typedef struct nd_{cname} nd_{cname}_t;

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage);
uint32_t nd_{cname}_step(nd_{cname}_t *self, uint32_t input);
uint32_t nd_{cname}_count(const nd_{cname}_t *self);

#endif
"""
    source = f"""#include "domains/{name}/{cname}.h"

#include <stddef.h>
#include <string.h>

struct nd_{cname} {{
    uint32_t count;
    uint32_t last;
}};

_Static_assert(sizeof(struct nd_{cname}) <= sizeof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is too small");
_Static_assert(_Alignof(struct nd_{cname}) <= _Alignof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is under-aligned");

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage)
{{
    struct nd_{cname} *self;

    if (storage == NULL) {{
        return NULL;
    }}
    memset(storage, 0, sizeof(*storage));
    self = (struct nd_{cname} *)(void *)storage;
    return self;
}}

uint32_t nd_{cname}_step(nd_{cname}_t *self, uint32_t input)
{{
    struct nd_{cname} *state = (struct nd_{cname} *)self;

    if (state == NULL) {{
        return 0u;
    }}
    state->last = input;
    state->count++;
    return state->count;
}}

uint32_t nd_{cname}_count(const nd_{cname}_t *self)
{{
    const struct nd_{cname} *state = (const struct nd_{cname} *)self;

    return state == NULL ? 0u : state->count;
}}
"""
    test = f"""#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "domains/{name}/{cname}.h"

int main(void)
{{
    nd_{cname}_storage_t storage;
    nd_{cname}_t *self = nd_{cname}_init(&storage);

    assert(self != NULL);
    assert(nd_{cname}_count(self) == 0u);
    assert(nd_{cname}_step(self, 7u) == 1u);
    assert(nd_{cname}_count(self) == 1u);
    return 0;
}}
"""
    _write(target / f"{cname}.h", header, files, root)
    _write(target / f"{cname}.c", source, files, root)
    _write(root / "tests" / "unit" / f"test_{name}.c", test, files, root)
    descriptor = (
        f"hfp_module_unit(domain.{cname} domain)\n"
        f"hfp_module_source(domain.{cname} domains/{name}/{cname}.h)\n"
        f"hfp_module_source(domain.{cname} domains/{name}/{cname}.c)\n")
    module_name = f"nd-domain-{name}".replace("_", "-")
    _module_shell(root, module_name, descriptor, files)
    _register_test_owner(root, module_name, f"tests/unit/test_{name}.c", files)
    return sorted(files)


def new_protocol(root: Path, name: str) -> list[str]:
    root = Path(root).resolve()
    if not SEGMENT.match(name):
        raise ScaffoldError(f"protocol name must match ^[a-z][a-z0-9_-]*$: {name!r}")
    target = root / "components" / "protocol" / name
    if target.exists():
        raise ScaffoldError(f"components/protocol/{name} already exists")
    cname = _ident(name)
    upper = _upper(name)
    files: list[str] = []
    header = f"""#ifndef ND_PROTOCOL_{upper}_H
#define ND_PROTOCOL_{upper}_H

#include <stdint.h>

#define ND_{upper}_MAX_FRAME 64u
#define ND_{upper}_STORAGE_BYTES 96u

typedef union {{
    uint64_t align;
    uint8_t bytes[ND_{upper}_STORAGE_BYTES];
}} nd_{cname}_storage_t;

typedef struct nd_{cname} nd_{cname}_t;

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage);
int nd_{cname}_feed(nd_{cname}_t *self, uint8_t byte);
int nd_{cname}_ready(const nd_{cname}_t *self);
uint8_t nd_{cname}_length(const nd_{cname}_t *self);
const uint8_t *nd_{cname}_payload(const nd_{cname}_t *self);

#endif
"""
    source = f"""#include "components/protocol/{name}/nd_{cname}.h"

#include <stddef.h>
#include <string.h>

struct nd_{cname} {{
    uint8_t state;
    uint8_t length;
    uint8_t index;
    uint8_t checksum;
    uint8_t payload[ND_{upper}_MAX_FRAME];
}};

_Static_assert(sizeof(struct nd_{cname}) <= sizeof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is too small");
_Static_assert(_Alignof(struct nd_{cname}) <= _Alignof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is under-aligned");

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage)
{{
    struct nd_{cname} *self;

    if (storage == NULL) {{
        return NULL;
    }}
    memset(storage, 0, sizeof(*storage));
    self = (struct nd_{cname} *)(void *)storage;
    return self;
}}

int nd_{cname}_feed(nd_{cname}_t *self, uint8_t byte)
{{
    struct nd_{cname} *parser = (struct nd_{cname} *)self;

    if (parser == NULL) {{
        return -1;
    }}
    if (parser->state == 0u) {{
        parser->state = byte == 0xAAu ? 1u : 0u;
        return 0;
    }}
    if (parser->state == 1u) {{
        if (byte == 0x55u) {{
            parser->state = 2u;
        }} else if (byte != 0xAAu) {{
            parser->state = 0u;
        }}
        return 0;
    }}
    if (parser->state == 2u) {{
        if (byte == 0u || byte > ND_{upper}_MAX_FRAME) {{
            parser->state = 0u;
            return -1;
        }}
        parser->length = byte;
        parser->index = 0u;
        parser->checksum = 0u;
        parser->state = 3u;
        return 0;
    }}
    if (parser->state == 3u) {{
        if (parser->index < parser->length) {{
            parser->payload[parser->index++] = byte;
            parser->checksum = (uint8_t)(parser->checksum ^ byte);
            return 0;
        }}
        parser->state = byte == parser->checksum ? 4u : 0u;
        return parser->state == 4u ? 1 : -1;
    }}
    return 0;
}}

int nd_{cname}_ready(const nd_{cname}_t *self)
{{
    const struct nd_{cname} *parser = (const struct nd_{cname} *)self;

    return parser != NULL && parser->state == 4u;
}}

uint8_t nd_{cname}_length(const nd_{cname}_t *self)
{{
    const struct nd_{cname} *parser = (const struct nd_{cname} *)self;

    return parser == NULL ? 0u : parser->length;
}}

const uint8_t *nd_{cname}_payload(const nd_{cname}_t *self)
{{
    const struct nd_{cname} *parser = (const struct nd_{cname} *)self;

    return parser == NULL ? NULL : parser->payload;
}}
"""
    test = f"""#include <assert.h>
#include <stddef.h>

#include "components/protocol/{name}/nd_{cname}.h"

int main(void)
{{
    nd_{cname}_storage_t storage;
    nd_{cname}_t *parser = nd_{cname}_init(&storage);

    assert(parser != NULL);
    assert(nd_{cname}_feed(parser, 0xAAu) == 0);
    assert(nd_{cname}_feed(parser, 0x55u) == 0);
    assert(nd_{cname}_feed(parser, 1u) == 0);
    assert(nd_{cname}_feed(parser, 0x42u) == 0);
    assert(nd_{cname}_feed(parser, 0x42u) == 1);
    assert(nd_{cname}_ready(parser) == 1);
    assert(nd_{cname}_length(parser) == 1u);
    assert(nd_{cname}_payload(parser)[0] == 0x42u);
    return 0;
}}
"""
    _write(target / f"nd_{cname}.h", header, files, root)
    _write(target / f"nd_{cname}.c", source, files, root)
    _write(root / "tests" / "unit" / f"test_{name}.c", test, files, root)
    descriptor = (
        f"hfp_module_unit(protocol.{cname} protocol)\n"
        f"hfp_module_source(protocol.{cname} "
        f"components/protocol/{name}/nd_{cname}.h)\n"
        f"hfp_module_source(protocol.{cname} "
        f"components/protocol/{name}/nd_{cname}.c)\n")
    module_name = f"nd-proto-{name}".replace("_", "-")
    _module_shell(root, module_name, descriptor, files)
    _register_test_owner(root, module_name, f"tests/unit/test_{name}.c", files)
    return sorted(files)


def new_driver(root: Path, spec: str) -> list[str]:
    root = Path(root).resolve()
    driver_class, chip = _split_pair(spec, "driver")
    target = root / "infra" / "drivers" / driver_class / chip
    if target.exists():
        raise ScaffoldError(f"infra/drivers/{driver_class}/{chip} already exists")
    cname = _ident(chip)
    upper = _upper(chip)
    files: list[str] = []
    header = f"""#ifndef ND_DRIVER_{upper}_H
#define ND_DRIVER_{upper}_H

#include <stdint.h>

typedef struct nd_{cname}_bus {{
    void *ctx;
    int (*transfer)(void *ctx, const uint8_t *tx, uint16_t tx_len,
                    uint8_t *rx, uint16_t rx_len);
}} nd_{cname}_bus_t;

typedef struct {{
    nd_{cname}_bus_t bus;
}} nd_{cname}_config_t;

typedef union {{
    uint64_t align;
    uint8_t bytes[32];
}} nd_{cname}_storage_t;

typedef union {{
    uint64_t align;
    uint8_t bytes[32];
}} nd_{cname}_async_storage_t;

typedef struct nd_{cname} nd_{cname}_t;
typedef struct nd_{cname}_async nd_{cname}_async_t;

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage,
                              const nd_{cname}_config_t *config);
nd_{cname}_async_t *nd_{cname}_start(nd_{cname}_t *dev,
                                     nd_{cname}_async_storage_t *storage,
                                     uint32_t now_us);
int nd_{cname}_step(nd_{cname}_t *dev, nd_{cname}_async_t *op,
                    uint32_t now_us);
int nd_{cname}_read(nd_{cname}_t *dev, uint32_t addr, uint8_t *buf,
                    uint16_t len);

#endif
"""
    source = f"""#include "infra/drivers/{driver_class}/{chip}/{chip}.h"

#include <stddef.h>
#include <string.h>

struct nd_{cname} {{
    nd_{cname}_config_t config;
}};

struct nd_{cname}_async {{
    uint8_t state;
}};

_Static_assert(sizeof(struct nd_{cname}) <= sizeof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is too small");
_Static_assert(_Alignof(struct nd_{cname}) <= _Alignof(nd_{cname}_storage_t),
               "nd_{cname}_storage_t is under-aligned");
_Static_assert(sizeof(struct nd_{cname}_async)
                   <= sizeof(nd_{cname}_async_storage_t),
               "nd_{cname}_async_storage_t is too small");
_Static_assert(_Alignof(struct nd_{cname}_async)
                   <= _Alignof(nd_{cname}_async_storage_t),
               "nd_{cname}_async_storage_t is under-aligned");

nd_{cname}_t *nd_{cname}_init(nd_{cname}_storage_t *storage,
                              const nd_{cname}_config_t *config)
{{
    struct nd_{cname} *dev;

    if (storage == NULL || config == NULL
        || config->bus.transfer == NULL) {{
        return NULL;
    }}
    memset(storage, 0, sizeof(*storage));
    dev = (struct nd_{cname} *)(void *)storage;
    dev->config = *config;
    return dev;
}}

nd_{cname}_async_t *nd_{cname}_start(nd_{cname}_t *dev,
                                     nd_{cname}_async_storage_t *storage,
                                     uint32_t now_us)
{{
    struct nd_{cname}_async *op;

    (void)now_us;
    if (dev == NULL || storage == NULL) {{
        return NULL;
    }}
    memset(storage, 0, sizeof(*storage));
    op = (struct nd_{cname}_async *)(void *)storage;
    op->state = 1u;
    return op;
}}

int nd_{cname}_step(nd_{cname}_t *dev, nd_{cname}_async_t *op,
                    uint32_t now_us)
{{
    struct nd_{cname}_async *state = (struct nd_{cname}_async *)op;

    (void)now_us;
    if (dev == NULL || state == NULL) {{
        return -1;
    }}
    if (state->state == 1u) {{
        state->state = 2u;
        return 1;
    }}
    return 0;
}}

int nd_{cname}_read(nd_{cname}_t *dev, uint32_t addr, uint8_t *buf,
                    uint16_t len)
{{
    (void)addr;
    if (dev == NULL || buf == NULL) {{
        return -1;
    }}
    return dev->config.bus.transfer(dev->config.bus.ctx, NULL, 0u, buf, len);
}}
"""
    test = f"""#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "infra/drivers/{driver_class}/{chip}/{chip}.h"

static int fake_transfer(void *ctx, const uint8_t *tx, uint16_t tx_len,
                         uint8_t *rx, uint16_t rx_len)
{{
    (void)ctx;
    (void)tx;
    (void)tx_len;
    memset(rx, 0, rx_len);
    return 0;
}}

int main(void)
{{
    nd_{cname}_storage_t storage;
    nd_{cname}_async_storage_t async_storage;
    nd_{cname}_config_t config;
    nd_{cname}_t *dev;
    nd_{cname}_async_t *op;

    memset(&config, 0, sizeof(config));
    config.bus.transfer = fake_transfer;
    dev = nd_{cname}_init(&storage, &config);
    assert(dev != NULL);
    op = nd_{cname}_start(dev, &async_storage, 0u);
    assert(op != NULL);
    assert(nd_{cname}_step(dev, op, 1u) == 1);
    return 0;
}}
"""
    _write(target / f"{chip}.h", header, files, root)
    _write(target / f"{chip}.c", source, files, root)
    _write(root / "tests" / "unit" / f"test_{chip}.c", test, files, root)
    module_name = f"nd-driver-{driver_class}-{chip}".replace("_", "-")
    unit = f"driver.{_ident(driver_class)}_{cname}"
    descriptor = (
        f"hfp_module_unit({unit} platform)\n"
        f"hfp_module_source({unit} "
        f"infra/drivers/{driver_class}/{chip}/{chip}.h)\n"
        f"hfp_module_source({unit} "
        f"infra/drivers/{driver_class}/{chip}/{chip}.c)\n")
    _module_shell(root, module_name, descriptor, files)
    _register_test_owner(root, module_name, f"tests/unit/test_{chip}.c", files)
    return sorted(files)


def new_target(root: Path, spec: str, soc: str, rtos: str = "baremetal",
               domain: str | None = None) -> list[str]:
    root = Path(root).resolve()
    line, product = _split_pair(spec, "target")
    if rtos not in RTOS:
        raise ScaffoldError(f"rtos must be one of {list(RTOS)}: {rtos!r}")
    if not SOC.match(soc):
        raise ScaffoldError(f"soc must be <vendor>/<soc>: {soc!r}")
    target = root / "targets" / line / product
    if target.exists():
        raise ScaffoldError(f"targets/{line}/{product} already exists")
    domain_unit = domain or "domain.common"
    if "." not in domain_unit:
        domain_unit = f"domain.{domain_unit}"
    cname = _ident(product)
    upper = _upper(product)
    files: list[str] = []
    product_toml = f"""# Generated by nd new target; edit budgets before hardware bring-up.
schema_version = 2
name = "{line}_{product}"
version = "0.1.0"
line = "{line}"
target = "{product}"

[platform]
soc = "{soc}"
runtimes = ["{rtos}"]

[selection]
domains = ["{domain_unit}"]
profiles = []
components = []

[budgets.{product}]
rom_bytes = 4096
ram_bytes = 4096
stack_bytes = 1024
wcet_us = 2000
"""
    module_cmake = f"""# targets/{line}/{product}: generated composition root.
hfp_module_unit(target.{line}.{product} product)
hfp_module_source(target.{line}.{product} targets/{line}/{product}/app/app_core.c)
hfp_module_source(target.{line}.{product} targets/{line}/{product}/app/app_core.h)
hfp_module_source(target.{line}.{product} targets/{line}/{product}/board/board_config.h)
"""
    app_header = f"""#ifndef ND_TARGET_{upper}_APP_CORE_H
#define ND_TARGET_{upper}_APP_CORE_H

#include <stdint.h>

typedef struct {{
    uint32_t ticks;
    uint8_t initialized;
}} app_core_t;

void app_core_init(app_core_t *core);
void app_core_tick(app_core_t *core);
uint32_t app_core_ticks(const app_core_t *core);

#endif
"""
    app_source = """#include "app/app_core.h"

#include <stddef.h>

void app_core_init(app_core_t *core)
{
    if (core == NULL) {
        return;
    }
    core->ticks = 0u;
    core->initialized = 1u;
}

void app_core_tick(app_core_t *core)
{
    if (core == NULL || core->initialized == 0u) {
        return;
    }
    core->ticks++;
}

uint32_t app_core_ticks(const app_core_t *core)
{
    return core == NULL ? 0u : core->ticks;
}
"""
    board_config = f"""#ifndef ND_TARGET_{upper}_BOARD_CONFIG_H
#define ND_TARGET_{upper}_BOARD_CONFIG_H

/* Board data only: pins, clocks, bus and DMA resources. No driver logic. */
#define ND_BOARD_{upper}_SOC "{soc}"
#define ND_BOARD_{upper}_UART0_TX_PIN 0u
#define ND_BOARD_{upper}_UART0_RX_PIN 0u
#define ND_BOARD_{upper}_EEPROM_PAGE_BYTES 128u

#endif
"""
    test = f"""#include <assert.h>

#include "app/app_core.h"

int main(void)
{{
    app_core_t core;

    app_core_init(&core);
    assert(app_core_ticks(&core) == 0u);
    app_core_tick(&core);
    app_core_tick(&core);
    assert(app_core_ticks(&core) == 2u);
    return 0;
}}
"""
    readme = f"""# targets/{line}/{product}

Generated by `nd new target`. Replace the board data, wire ports in `app/`,
and keep the host smoke test buildable with:

```sh
cc -std=c11 -Wall -Wextra -Werror -I. tests/unit/test_{product}_smoke.c app/app_core.c -o test_smoke
```
"""
    owners = f"# Owners for targets/{line}/{product}\n* @cautonwong\n"
    _write(target / "product.toml", product_toml, files, root)
    _write(target / "module.cmake", module_cmake, files, root)
    _write(target / "app" / "app_core.h", app_header, files, root)
    _write(target / "app" / "app_core.c", app_source, files, root)
    _write(target / "board" / "board_config.h", board_config, files, root)
    _write(target / "tests" / "unit" / f"test_{product}_smoke.c", test,
           files, root)
    _register_test_owner(
        root, f"product-{line}-{product}",
        f"targets/{line}/{product}/tests/unit/test_{product}_smoke.c", files)
    _write(target / "README.md", readme, files, root)
    _write(target / "OWNERS", owners, files, root)
    return sorted(files)


def new_board(root: Path, spec: str) -> list[str]:
    root = Path(root).resolve()
    line, product = _split_pair(spec, "target")
    target = root / "targets" / line / product
    module_cmake = target / "module.cmake"
    if not module_cmake.is_file():
        raise ScaffoldError(f"unknown target {spec!r}: module.cmake is missing")
    pins = target / "board" / "board_pins.h"
    resources = target / "board" / "board_resources.h"
    if pins.exists() or resources.exists():
        raise ScaffoldError(f"targets/{line}/{product}/board already has scaffolded tables")
    upper = _upper(product)
    files: list[str] = []
    pins_text = f"""#ifndef ND_TARGET_{upper}_BOARD_PINS_H
#define ND_TARGET_{upper}_BOARD_PINS_H

#include <stdint.h>

/* Data-only board pin table; never duplicate uart/spi/iic driver sources. */
typedef struct {{
    uint8_t uart_tx;
    uint8_t uart_rx;
    uint8_t iic_scl;
    uint8_t iic_sda;
}} board_pins_t;

static const board_pins_t nd_board_{_ident(product)}_pins = {{
    0u, 0u, 0u, 0u
}};

#endif
"""
    resources_text = f"""#ifndef ND_TARGET_{upper}_BOARD_RESOURCES_H
#define ND_TARGET_{upper}_BOARD_RESOURCES_H

#include <stdint.h>

/* Data-only board resource table (bus/DMA reservations checked at build). */
typedef struct {{
    uint8_t bus_id;
    uint8_t dma_tx;
    uint8_t dma_rx;
    uint32_t base_address;
}} board_resource_t;

static const board_resource_t nd_board_{_ident(product)}_resources[] = {{
    {{ 0u, 0u, 0u, 0u }}
}};

#endif
"""
    _write(pins, pins_text, files, root)
    _write(resources, resources_text, files, root)
    text = module_cmake.read_text(encoding="utf-8")
    match = re.search(r"^hfp_module_unit\((\S+) product\)\s*$", text, re.M)
    if match is None:
        raise ScaffoldError(f"targets/{line}/{product}/module.cmake has no product unit")
    unit = match.group(1)
    additions = []
    for relative in (f"board/board_pins.h", f"board/board_resources.h"):
        line_text = f"hfp_module_source({unit} targets/{line}/{product}/{relative})"
        if line_text not in text:
            additions.append(line_text)
    if additions:
        if not text.endswith("\n"):
            text += "\n"
        text += "\n".join(additions) + "\n"
        module_cmake.write_text(text, encoding="utf-8")
        files.append(module_cmake.relative_to(root).as_posix())
    return sorted(files)
