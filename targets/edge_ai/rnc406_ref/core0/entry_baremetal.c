#include "app_core.h"
#include "board/board.h"

int main(void)
{
    if (app_init() != 0) {
        for (;;) {
        }
    }
    for (;;) {
        app_tick();
        (void)app_poll_once();
        __asm volatile("wfi" ::: "memory");
    }
}
