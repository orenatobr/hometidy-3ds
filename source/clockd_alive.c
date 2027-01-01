#include <3ds.h>
#include <stdio.h>

#include "clockd_launch.h"
#include "core/plan.h"

bool clockd_alive(void)
{
    FILE *f = fopen(CLOCKD_STATUS_PATH, "r");
    if (!f) return false;
    long long hb = 0;
    char line[64];
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "hb=%lld", &hb) == 1) break;
    fclose(f);
    int64_t uptime_ms = (int64_t)(svcGetSystemTick() * 1000ULL / SYSCLOCK_ARM11);
    return plan_heartbeat_fresh(hb, (int64_t)osGetTime() - 2208988800000LL, uptime_ms); /* the service writes console time, from 1970 */
}
