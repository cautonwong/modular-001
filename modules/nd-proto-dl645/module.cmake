# nd-proto-dl645: unit -> view is derived from the unit name prefix.
# Generated from the 77 component.yaml manifests in W6-02.
# Do not hand-edit without running check:modules.

hfp_module_unit(protocol.dl645 protocol)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_command.c)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_command.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_engine.c)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_engine.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_frame.c)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_frame.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_report.c)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_report.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_request.c)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_request.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd645_types.h)
hfp_module_source(protocol.dl645 components/protocol/dl645/nd_dl645_object_port.h)
hfp_module_uses(protocol.dl645 core.ports)
hfp_module_uses(protocol.dl645 domain.metering)
hfp_module_uses(protocol.dl645 core.types)
hfp_module_uses(protocol.dl645 core.fifo)
hfp_module_uses(protocol.dl645 domain.telemetry.events)
