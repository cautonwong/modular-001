#ifndef HFP_STUB_RTEMS_H
#define HFP_STUB_RTEMS_H

/* Minimal RTEMS Classic API surface for the contract compile. */

#include <stdint.h>

typedef uint32_t rtems_id;
typedef uint32_t rtems_name;
typedef uint32_t rtems_option;
typedef uint32_t rtems_attribute;
typedef uint32_t rtems_mode;
typedef uint32_t rtems_status_code;
typedef uint32_t rtems_task_argument;
typedef void rtems_task;
typedef void (*rtems_task_entry)(rtems_task_argument);

#define RTEMS_NO_WAIT                   0u
#define RTEMS_SIMPLE_BINARY_SEMAPHORE   0x00000004u
#define RTEMS_DEFAULT_MODES             0u
#define RTEMS_DEFAULT_ATTRIBUTES        0u
#define RTEMS_MINIMUM_STACK_SIZE        2048u

#define rtems_build_name(c1, c2, c3, c4) \
    (((rtems_name)(c1) << 24) | ((rtems_name)(c2) << 16) \
     | ((rtems_name)(c3) << 8) | (rtems_name)(c4))

rtems_status_code rtems_semaphore_create(rtems_name name, uint32_t count,
                                         rtems_attribute attribute,
                                         uint32_t priority_ceiling,
                                         rtems_id *semaphore);
rtems_status_code rtems_semaphore_obtain(rtems_id semaphore,
                                         rtems_option option,
                                         uint32_t timeout);
rtems_status_code rtems_task_create(rtems_name name, uint32_t priority,
                                    uint32_t stack_size, rtems_mode modes,
                                    rtems_attribute attribute,
                                    rtems_id *task);
rtems_status_code rtems_task_start(rtems_id task, rtems_task_entry entry,
                                   rtems_task_argument argument);
rtems_status_code rtems_task_wake_after(uint32_t ticks);

#endif
