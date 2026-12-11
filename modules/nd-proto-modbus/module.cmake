# nd-proto-modbus: unit -> view is derived from the unit name prefix.
# Generated from the 77 component.yaml manifests in W6-02.
# Do not hand-edit without running check:modules.

hfp_module_unit(protocol.modbus protocol)
hfp_module_source(protocol.modbus components/protocol/modbus/generated/bms_mb_mapping_gen.h)
hfp_module_source(protocol.modbus components/protocol/modbus/include/nd_modbus.h)
hfp_module_source(protocol.modbus components/protocol/modbus/src/modbus.c)
