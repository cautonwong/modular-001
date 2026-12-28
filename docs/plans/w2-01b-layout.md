# W2-01b four-plane layout decisions

Status: design record for the W2-01b convergence. The normative layout is
`ARCHITECTURE.md` section 1; this file records every path that moved, the
planner ruling that keeps `components/core` inside `components/`, the choices
the unit spec leaves implicit, and the guards that keep the old roots from
returning.

## 1. Planes and include visibility

| Plane | Root | May include | CMake library family |
| --- | --- | --- | --- |
| Domains | `domains/` | `domains/`, C11 headers | `hfp_domains_*` |
| Components | `components/` | `domains/`, `components/` (incl. core) | `hfp_comp_*` |
| Infrastructure | `infra/` | `infra/` only | `hfp_infra_*` |
| Product composition root | `targets/<line>/<product>/` | all planes plus its own target only | `hfp_target` |

`components/core` is the dependency-free foundation and stays inside the
components plane. Domains have zero includes of core and may not include any
component. Infra has zero includes of domains, components or targets; the two
SoC files that used `core.types` now use C11 headers and file-local helpers.

Enforcement is compiler visibility, not a regex: each CMake library compiles
against a generated include view that contains symlinks only to its allowed
plane roots. A forbidden include therefore fails with "No such file or
directory". `tools/checks/check_build_visibility.py` compiles negative fixtures
through the same views, with positive controls, and is wired into CI.

## 2. Path mapping

Every moved path keeps its history through `git mv`.

| Old path | New path |
| --- | --- |
| `domain/common/` | `domains/common/` |
| `domain/security/` | `domains/common/security/` |
| `domain/metering/` | `domains/metering/` |
| `domain/load_control/` | `domains/power_control/load_control/` |
| `domain/tariff/` | `domains/power_control/tariff/` |
| `domain/events/` | `domains/telemetry/events/` |
| `domain/freeze/` | `domains/telemetry/freeze/` |
| `components/core/types/` (headers) | unchanged, `core.types` |
| `components/core/types/{utils,bitarithm,list,rtc}` | `components/core/utils/`, `core.utils` |
| `components/core/{fifo,bus,buf,ports}/` | unchanged |
| `components/protocol/`, `components/profiles/`, `components/services/` | unchanged |
| `infra/storage/` | `components/storage/engine/` |
| `infra/memory/` | `components/storage/memory/` |
| `infra/security/esam/` | `components/security/esam/` (header-only capability; the dead adapter sources were removed) |
| `infra/security/crypto/` | 已删除 | 厂商 crypto 上游库无产品引用，整体移除 |
| `infra/soc/`, `infra/drivers/`, `infra/rtos/`, `infra/third_party/` | unchanged |
| `infra/boot/` | standalone boot image; links `infra/soc/v85xxp/v8500` directly and adds a boot-owned verification and rollback guard over the shared OTA verifier and Ed25519 sources |
| `products/<product>/product.yaml` | `targets/metering/<target>/product.toml` |
| `targets/stategrid_meter/` | `targets/metering/stategrid_single/` |
| `targets/idis_single/` | `targets/metering/idis_single/` |
| `targets/host/` | `tests/host/` |

Rationale for the implicit choices:

- The planner ruling (2026-12-04) keeps `components/core` inside
  `components/`: `ARCHITECTURE.md` section 1 forbids components -> infra and
  infra -> components, and protocol/profile code includes core. The earlier
  `infra/foundation` staging directory was removed and the SoC consumers were
  decoupled instead.
- `security` is a cross-context capability under `domains/common`; `events`
  and `freeze` are telemetry capture; `load_control` and `tariff` are
  power-control policy.
- `infra/memory` and `infra/storage` were pure engines that included domain
  headers, which violated the new orthogonality. They become components.
- The block port (`nd_block_ops_t`) stays component-owned in
  `components/storage/engine/block.h`. The infra block driver must not include
  it, so it exposes a layout-compatible `nd_driver_block_ops_t`; the target
  composition root converts the table. That keeps infra -> components at zero
  while the storage engine keeps its consumer-defined port.
- The vendor crypto tree had no product references; DEL-01 removed it and the
  tree keeps only self-owned crypto primitives.
- The five core ports stay under `components/core/ports`; consumers in
  protocol, profiles and services include them from the components plane.
- `core.types` is header-only. The utility implementations live in
  `core.utils` so a product that only needs type headers does not select a
  library of functions with no callers.

## 3. Component names

Names stay path-derived. The first plane keeps the `domain` prefix so
`domain.common` and `domain.metering` do not change.

| Old name | New name |
| --- | --- |
| `domain.events` | `domain.telemetry.events` |
| `domain.freeze` | `domain.telemetry.freeze` |
| `domain.load_control` | `domain.power_control.load_control` |
| `domain.tariff` | `domain.power_control.tariff` |
| `domain.security` | `domain.common.security` |
| `core.types` | `core.types` (headers) + `core.utils` (implementations) |
| `core.fifo`, `core.bus`, `core.buf`, `core.ports` | unchanged |
| `infra.storage` | `storage.engine` |
| `infra.memory` | `storage.memory` |
| `infra.security` | `security.esam` |
| target subcomponents | `target.<line>.<product>.<subdir>` |
| `platform.stategrid_board`, `platform.stategrid_upgrade` | unchanged special names |

## 4. `product.toml`

One file per firmware target: `targets/metering/stategrid_single/product.toml`
and `targets/metering/idis_single/product.toml`. The schema declares the
product line, SoC, runtimes, transports, selected domains/components/profiles,
the per-image ROM/RAM/stack/WCET budgets, and an optional `order` that fixes
the component link order. `tools/product_manifest.py` reads the TOML, resolves
the component closure, cross-checks the budgets against
`tools/elf_budgets.toml`, and emits per-component CMake source lists. There is
no `sources:` narrowing key; a component either contributes all of its owned
sources or the component is split. `products/` is deleted.

The IDIS build turns each selected component into one object library in
`order` and links the plane families in that order. That keeps the
translation-unit order deterministic, which the LTO code-size ceilings
depend on.

## 5. Modular wiring and mutable globals

IDIS splits its composition root into `wiring_metering.c`, `wiring_comm.c`,
`wiring_storage.c` and `wiring_power.c`, each owning an independent state
object; the `g_idis_app` aggregate is gone (815 C lines plus the 190-line
private state header). State Grid splits its initialization into the same four
focused composition-root files, 411 C lines total (plus a 92-line private
header). Both are below the
1,500-line budget.

The non-LTO `wiring_state.c` carries the four IDIS state objects so the linker
map attributes their `.bss` to a real target source; the logic stays in LTO
units to hold the ROM ceilings. State Grid's converted block table is a
target-owned static in `wiring_storage.c`.

`tools/mutable_globals_frozen.txt` and the mutable-globals baseline have zero
entries under `domains/` and `components/`. The dead `randomize_int` seed
global was removed with the unused function.

## 6. Guards

- CMake PRIVATE include views: forbidden plane/product include fails compile.
- `tools/checks/check_build_visibility.py`: negative fixtures for domains -> infra,
  domains -> components, infra -> components, infra -> domains,
  components -> infra and stategrid -> idis, plus positive controls for
  domains, components -> core, components -> domains, infra and own target.
- `tools/checks/check_component_standard.py`: bans the old roots `domain/`,
  `products/`, `infra/foundation`, `targets/stategrid_meter` and
  `targets/idis_single`; `components/core` is a valid component root.
- `tools/checks/check_layers.py` and `tools/checks/check_components.py`: four plane roots,
  core inside components, no infra -> components edge.
- `git grep` over code and build files has zero references to the old roots
  and zero `infra/foundation` or `domains/*/ports` references.

## 7. Infra include audit

After the correction, `git grep -n '#include "\(domains\|components\|targets\)/' infra`
returns no matches. The only former offenders were:

- `infra/soc/v85xxp/v8500/nd_v8500_irq.c` and `v8500_for_single.c`, which
  included `core.types`; they now include `<stdint.h>`/`<stddef.h>` and use
  two file-local helpers for the BCD byte conversion and memory compare.
- `infra/drivers/storage/block/block_ops.h`, whose storage-engine block type
  became the driver-local `nd_driver_block_ops_t`; the target converts it.
- `infra/security/esam`, whose protocol logic moved to
  `components/security/esam` and whose two dead adapter sources were removed.
