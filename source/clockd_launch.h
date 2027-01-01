/** @file clockd_launch.h
 *  Start the background clock service (source/clockd) from the app.
 */
#ifndef HT_CLOCKD_LAUNCH_H
#define HT_CLOCKD_LAUNCH_H

#include <stdint.h>

#define CLOCKD_TITLE_ID 0x0004013000F7D402ULL
#define CLOCKD_CXI "sdmc:/luma/sysmodules/0004013000F7D402.cxi"

typedef enum {
    CLOCKD_NOT_INSTALLED, /* no .cxi in sdmc:/luma/sysmodules */
    CLOCKD_RUNNING,       /* a heartbeat is already on the SD card */
    CLOCKD_LAUNCHED,      /* launch accepted, the heartbeat follows within a minute */
    CLOCKD_FAILED,        /* the system refused both ways of launching it */
} ClockdState;

/** Launch the service unless it is already running. @p rc gets the system's answer on CLOCKD_FAILED. */
ClockdState clockd_start(uint32_t *rc);

#endif
