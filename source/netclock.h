/** @file netclock.h
 *  Network clock: a background thread that asks NTP servers for the time while HomeTidy is open,
 *  works out local time from the console's country (with daylight saving), and keeps the
 *  console's own clock right.
 *
 *  ponytail: this is a thread of the app, not a system daemon. It runs while HomeTidy runs (a CIA
 *  app is suspended on HOME and ends on exit). Keeping time when the app is closed needs a
 *  Luma sysmodule, which is a separate project.
 */
#ifndef HT_NETCLOCK_H
#define HT_NETCLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "core/ntp.h"

typedef enum { CLK_NO_WIFI, CLK_SYNCING, CLK_SYNCED, CLK_FAILED } ClkState;

typedef struct {
    ClkState state;
    bool have_time;          /* an NTP reading is in hand, so local_ms is network time */
    int64_t utc_ms;          /* Unix ms of UTC now (valid with have_time) */
    int64_t local_ms;        /* Unix ms of local time now (valid with have_time and zone_name) */
    int offset_min;          /* local minus UTC */
    bool dst;
    char iso[3];             /* console country, empty when the code is unknown */
    const char *zone_name;   /* NULL when the country is unknown */
    unsigned zone_idx, zone_n;
    bool zone_confirmed;     /* false: the country spans zones and the user has not chosen one yet */
    bool apply;              /* keep the console clock set from network time */
    bool daemon;             /* the background service is running and owns the clock */
    int64_t age_s;           /* seconds since the last good reading */
    int32_t delay_ms;        /* round trip of that reading */
    int64_t console_diff_ms; /* console clock minus network local time, at the last check */
    bool set_done;           /* the console clock was set by HomeTidy and read back right */
    bool set_unverified;     /* the set was accepted but the console clock has not shown it yet */
    uint32_t set_rc;         /* result of the last failed set, 0 when none */
    NtpStatus ntp_err;       /* why the last reply was refused */
} ClkInfo;

#ifdef HT_CLOCKD
/** The background service only: add a line to sdmc:/3ds/HomeTidy/clockd.log (kept small), so a failure on the
 *  console can be read from a computer. */
void clk_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#else
#define clk_log(...) ((void)0)
#endif

/** Read the country and saved choices, then start the thread. Safe to call once. */
void clk_start(void);
/** Stop the thread and free its resources. */
void clk_stop(void);
/** Snapshot of the state for the UI. Cheap enough to call every frame. */
void clk_info(ClkInfo *out);
/** Ask for a reading now instead of waiting for the next one. */
void clk_sync_now(void);
/** Choose the next zone of the country (also confirms it) and save the choice. */
void clk_next_zone(void);
/** Switch "keep the console clock set" on or off and save the choice. */
void clk_toggle_apply(void);

#endif
