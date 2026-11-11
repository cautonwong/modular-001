#!/usr/bin/env python3
"""Generate event code -> domain record field descriptors from event_codes.csv."""
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "docs/idis/event_codes.csv"
OUT_C = ROOT / "targets/idis_ip_meter/cosem/nd_idis_event_desc.c"
OUT_H = ROOT / "targets/idis_ip_meter/cosem/nd_idis_event_desc.h"

# source ids are target constants; keep in sync with nd_idis_event_desc.h
SRC_SUPPLY = 1
SRC_COVER = 2
SRC_CLOCK = 3
SRC_BATTERY = 4
SRC_MEMORY = 5
SRC_LOAD = 6
SRC_NET = 7
SRC_MBUS = 8
SRC_SECURITY = 9
SRC_VOLTAGE = 10
SRC_OTHER = 0


def describe(code: int, name: str):
    text = name.lower()
    source = SRC_OTHER
    severity = 0
    kind = "ND_EVENT_GENERIC"

    if code == 1:
        kind, source, severity = "ND_EVENT_POWER_OFF", SRC_SUPPLY, 3
    elif code == 2:
        kind, source, severity = "ND_EVENT_POWER_UP", SRC_SUPPLY, 0
    elif 3 <= code <= 6:
        kind, source, severity = "ND_EVENT_CLOCK", SRC_CLOCK, 1
    elif "battery" in text or code in (102, 112, 122, 132):
        kind, source, severity = "ND_EVENT_BATTERY", SRC_BATTERY, 1
    elif "cover" in text or code in (40, 44):
        kind, source, severity = "ND_EVENT_COVER_OPEN", SRC_COVER, 2
    elif 12 <= code <= 16 or "error" in text or "failure" in text:
        kind, source, severity = "ND_EVENT_ERROR", SRC_MEMORY, 2
    elif "fraud" in text or "tamper" in text or code in (49, 50, 51, 103, 113, 123, 133):
        kind, source, severity = "ND_EVENT_FRAUD", SRC_SECURITY, 3
    elif code in (88, 89):
        kind, source, severity = "ND_EVENT_NEUTRAL_CURRENT", SRC_VOLTAGE, 1
    elif code == 91:
        kind, source, severity = "ND_EVENT_OVER_CURRENT", SRC_VOLTAGE, 1
    elif 76 <= code <= 94:
        kind, source, severity = "ND_EVENT_VOLTAGE", SRC_VOLTAGE, 1
    elif 60 <= code <= 69 or 95 <= code <= 96 or 160 <= code <= 196:
        kind, source, severity = "ND_EVENT_DISCONNECT", SRC_LOAD, 1
    elif 53 <= code <= 59 or 97 <= code <= 98 or 107 <= code <= 119:
        kind, source, severity = "ND_EVENT_LOAD_CONTROL", SRC_LOAD, 0
    elif 30 <= code <= 39 or 100 <= code <= 136 or 160 <= code <= 196:
        kind, source, severity = "ND_EVENT_MBUS", SRC_MBUS, 1
    elif 140 <= code <= 159 or code in (100, 101, 110, 111, 120, 121, 130, 131):
        kind, source, severity = "ND_EVENT_COMMUNICATION", SRC_NET, 1
    return kind, source, severity


rows = list(csv.DictReader(SRC.open(encoding="utf-8")))
items = []
for row in rows:
    code = int(row["code"])
    kind, source, severity = describe(code, row["name"])
    items.append((code, kind, source, severity, row["name"].replace("\n", " ")))

items.sort(key=lambda item: item[0])

with OUT_H.open("w", encoding="utf-8") as f:
    f.write("#ifndef ND_IDIS_EVENT_DESC_H\n#define ND_IDIS_EVENT_DESC_H\n\n")
    f.write('#include "domain/events/event_record.h"\n\n')
    f.write("typedef struct {\n")
    f.write("    uint16_t code;\n")
    f.write("    nd_event_kind_t kind;\n")
    f.write("    uint8_t source;\n")
    f.write("    uint8_t severity;\n")
    f.write("} nd_idis_event_descriptor_t;\n\n")
    f.write("const nd_idis_event_descriptor_t *nd_idis_event_describe(uint16_t code);\n\n")
    f.write("#endif\n")

with OUT_C.open("w", encoding="utf-8") as f:
    f.write('#include "targets/idis_ip_meter/cosem/nd_idis_event_desc.h"\n\n')
    f.write("static const nd_idis_event_descriptor_t descriptors[] = {\n")
    for code, kind, source, severity, name in items:
        f.write(f'    {{{code}, {kind}, {source}, {severity}}}, /* {name} */\n')
    f.write("};\n\n")
    f.write("const nd_idis_event_descriptor_t *nd_idis_event_describe(uint16_t code)\n{\n")
    f.write("    for (unsigned int index = 0; index < sizeof(descriptors) / sizeof(descriptors[0]); index++) {\n")
    f.write("        if (descriptors[index].code == code) {\n")
    f.write("            return &descriptors[index];\n")
    f.write("        }\n")
    f.write("    }\n")
    f.write("    return 0;\n")
    f.write("}\n")

print(f"{len(items)} event descriptors -> {OUT_C}")
