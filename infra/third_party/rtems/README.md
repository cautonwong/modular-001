# infra/third_party/rtems

RTEMS upstream kernel, not committed and not installed in this container.
W3-01 verifies `tests/platform/rtos/rtems/entry_rtems.c` against the minimal Classic
API stub contract. A live RTEMS build and the per-task static-stack
`CONFIGURE_TASK_STACK_ALLOCATOR` belong to a product target and are
CI-only / pending fetch.
