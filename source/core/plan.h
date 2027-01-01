/** @file plan.h
 *  When to trust a network reading and when to set the console clock. Pure functions: the
 *  thread in netclock.c feeds them the clocks and acts on the answer.
 *
 *  Three clocks are involved. UTC comes from the network. The "tick" clock is a monotonic
 *  counter that runs while the app runs. The console clock shows local time and is the one to fix.
 *  All are in Unix-style milliseconds.
 */
#ifndef HT_PLAN_H
#define HT_PLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "tz.h"

#define PLAN_SET_MIN_DIFF_MS 2000LL  /* closer than this is within what the RTC can hold; do not rewrite it */
#define PLAN_ANCHOR_MAX_MS (12 * 60 * 60 * 1000LL) /* ponytail: tick drift (tens of ppm) stays under a few s in 12 h; read again sooner */
#define PLAN_ANCHOR_SLACK_MS 3000LL  /* tick and console clock may disagree this much before the reading is distrusted */

/** One instant seen on all three clocks. */
typedef struct {
    int64_t utc_ms, tick_ms, console_ms;
} PlanAnchor;

/** UTC now according to the anchor. */
int64_t plan_utc(const PlanAnchor *a, int64_t tick_ms);

/** True while the tick and the console clock have advanced together since the anchor and it is not too old.
 *  A mismatch means sleep mode, or the clock was changed by hand: read the network again. */
bool plan_anchor_ok(const PlanAnchor *a, int64_t tick_ms, int64_t console_ms);

typedef struct {
    int64_t target_ms; /* local time the console should show now */
    int64_t diff_ms;   /* console clock minus target */
    bool set;          /* write the target into the console clock */
} Plan;

/** Compare the console clock with network local time in zone @p z. @p allowed is false when the
 *  user turned auto-set off or has not chosen a zone: the diff is still reported, never a set. */
Plan plan_console(const PlanAnchor *a, const TzZone *z, int64_t tick_ms, int64_t console_ms, bool allowed);

/** The background service writes its console time every minute. A heartbeat newer than this, and
 *  not from the future, means it is running. */
#define PLAN_HEARTBEAT_MAX_MS (150 * 1000LL)
bool plan_heartbeat_fresh(int64_t heartbeat_ms, int64_t console_ms, int64_t uptime_ms);

#endif
