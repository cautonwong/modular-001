# nd-proto-dlms: unit -> view is derived from the unit name prefix.
# Generated from the 77 component.yaml manifests in W6-02.
# Do not hand-edit without running check:modules.

hfp_module_unit(protocol.dlms protocol)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_axdr.h)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_cosem_port.h)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_dlms_apdu.h)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_dlms_assoc.h)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_dlms_security.h)
hfp_module_source(protocol.dlms components/protocol/dlms/include/nd_dlms_server.h)
hfp_module_source(protocol.dlms components/protocol/dlms/src/nd_axdr.c)
hfp_module_source(protocol.dlms components/protocol/dlms/src/nd_dlms_apdu.c)
hfp_module_source(protocol.dlms components/protocol/dlms/src/nd_dlms_assoc.c)
hfp_module_source(protocol.dlms components/protocol/dlms/src/nd_dlms_security.c)
hfp_module_source(protocol.dlms components/protocol/dlms/src/nd_dlms_server.c)
hfp_module_uses(protocol.dlms services.block_transfer)
hfp_module_uses(protocol.dlms domain.common)
