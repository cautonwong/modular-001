# minimal_sensor_node (60-second minimal example)

This example is a `<32 KiB` profile kept outside `targets/` so it does not
change the 18-image ELF budget ledger.

## 60-second quick start

1. Read the recipe: `examples/minimal_sensor_node/product.toml`
   (`schema_version = 2`, `core.types` + `core.fifo`, ROM 24576 B,
   RAM 8192 B, `[[storage_wear]]` life check included).
2. Run the host compile + test check:

   ```sh
   python3 tools/checks/check_minimal_example.py
   ```

3. Inspect the auto-generated compatibility catalogs:

   ```sh
   python3 tools/generators/gen_catalog.py --check
   ```

4. Follow the 5-step hardware bring-up wizard:
   `docs/guides/hardware-bringup-wizard.md`.

The test is standalone C11: it needs no RTOS, no heap and no hardware.
