#include "plan.h"

#include "ntp.h"

int64_t plan_utc(const PlanAnchor *a, int64_t tick_ms) { return a->utc_ms + (tick_ms - a->tick_ms); }

bool plan_anchor_ok(const PlanAnchor *a, int64_t tick_ms, int64_t console_ms)
{
    int64_t dt = tick_ms - a->tick_ms, dc = console_ms - a->console_ms, d = dt - dc;
    return dt >= 0 && dt < PLAN_ANCHOR_MAX_MS && d > -PLAN_ANCHOR_SLACK_MS && d < PLAN_ANCHOR_SLACK_MS;
}

Plan plan_console(const PlanAnchor *a, const TzZone *z, int64_t tick_ms, int64_t console_ms, bool allowed)
{
    Plan p = {0};
    int64_t utc = plan_utc(a, tick_ms);
    p.target_ms = utc + tz_offset_min(z, utc / 1000, NULL) * 60000LL;
    p.diff_ms = console_ms - p.target_ms;
    p.set = allowed && ntp_plausible(utc) && plan_anchor_ok(a, tick_ms, console_ms) &&
            (p.diff_ms >= PLAN_SET_MIN_DIFF_MS || p.diff_ms <= -PLAN_SET_MIN_DIFF_MS);
    return p;
}

bool plan_heartbeat_fresh(int64_t heartbeat_ms, int64_t console_ms, int64_t uptime_ms)
{
    int64_t age = console_ms - heartbeat_ms;
    return heartbeat_ms > 0 && age > -PLAN_ANCHOR_SLACK_MS && age < PLAN_HEARTBEAT_MAX_MS &&
           age < uptime_ms + PLAN_ANCHOR_SLACK_MS; /* written since this boot: an older one is the last boot's service */
}
