// Mbed OS 5 APIs used by the Remora-OS5 sources that Mbed CE (Mbed OS 6+) removed.
// Force-included by the Mbed CE build only, so the shared sources stay unchanged
// for the Mbed Studio build.
//
// In Mbed OS 5.15 with the bare-metal profile, wait()/wait_ms() were busy-waits
// built on wait_us(), so that is what these do too.
#pragma once
#ifdef __cplusplus
#include "mbed.h"

inline void wait(float seconds)
{
    // split into chunks so long waits can't overflow wait_us()'s int argument
    uint64_t us = (uint64_t)(seconds * 1000000.0f);
    while (us > 1000000) { wait_us(1000000); us -= 1000000; }
    wait_us((int)us);
}

inline void wait_ms(int ms)
{
    while (ms > 1000) { wait_us(1000000); ms -= 1000; }
    wait_us(ms * 1000);
}
#endif
