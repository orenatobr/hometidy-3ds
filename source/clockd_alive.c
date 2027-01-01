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
    return plan_heartbeat_fresh(hb, (int64_t)osGetTime() - 2208988800000LL); /* the service writes console time, from 1970 */
}
