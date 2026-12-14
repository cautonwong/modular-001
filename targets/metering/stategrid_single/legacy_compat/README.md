# Legacy EEPROM compatibility corpus

Existing State Grid meters hold energy, tariff and control-block records
written by the legacy firmware. Upgrades must read and rewrite those bytes
without migration.

The binary files here are the frozen bytes of each persistent block:

- `legacy_energy.bin` — the 172 B energy slice read by
  `legacy_energy_restore`. Its field offsets are fixed by the generated
  `_Static_assert`s in
  `components/profiles/stategrid_single/object/generated/nd_persist_layout.h`
  (source: `modules/nd-profiles-stategrid/schemas/persistence.yaml`).

`tools/checks/check_legacy_compat.py` compares the corpus with both the schema
golden and the generated header on every CI run, with negative fixtures for a
changed byte, a short file, a missing file and a drifted generated table.

The C tests exercise the same bytes through the codec:
`test_legacy_energy_codec` encodes the golden snapshot and decodes the literal
golden, `test_legacy_energy_store` covers restore/write, and
`test_legacy_tariff_parser` plus `test_file_persistence` cover the tariff and
control-block blocks. `legacy_energy_layout.h` pins the energy slice at
offset 3 of the legacy persistent section.
