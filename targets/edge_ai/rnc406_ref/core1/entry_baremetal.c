#include "protection.h"

int main(void)
{
    if (core1_run() != 0) {
        for (;;) {
        }
    }
    return 0;
}
