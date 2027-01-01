#include "clockd_launch.h"

#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "core/plan.h"

/* Luma3DS SVC 0xB0: op 0 hands back a copy of the client session of a service. */
static Result control_service(u32 op, Handle *out, const char *name)
{
    register u32 r0 __asm__("r0") = op;
    register Handle *r1 __asm__("r1") = out;
    register const char *r2 __asm__("r2") = name;
    __asm__ volatile("svc 0xB0" : "+r"(r0), "+r"(r1), "+r"(r2) : : "r3", "r12", "memory", "cc");
    return (Result)r0;
}

/* PM:app LaunchTitle on a session taken over from the system: pm:app allows so few sessions that
 * a plain pmAppInit fails. Same way Plug-n-play starts its module. */
static Result launch_by_pm(void)
{
    Handle pm = 0;
    Result rc = control_service(0, &pm, "pm:app");
    if (R_FAILED(rc)) return rc;
    FS_ProgramInfo info = {.programId = CLOCKD_TITLE_ID, .mediaType = MEDIATYPE_NAND};
    u32 *cmd = getThreadCommandBuffer();
    cmd[0] = IPC_MakeHeader(0x1, 5, 0);
    memcpy(&cmd[1], &info, sizeof info);
    cmd[5] = PMLAUNCHFLAG_LOAD_DEPENDENCIES;
    rc = svcSendSyncRequest(pm);
    if (R_SUCCEEDED(rc)) rc = (Result)cmd[1];
    svcCloseHandle(pm);
    return rc;
}

ClockdState clockd_start(uint32_t *rc)
{
    FILE *f = fopen(CLOCKD_CXI, "rb");
    if (!f) return CLOCKD_NOT_INSTALLED;
    fclose(f);
    if (clockd_alive()) return CLOCKD_RUNNING;

    Result r = nsInit();
    if (R_SUCCEEDED(r)) {
        u32 pid = 0;
        r = NS_LaunchTitle(CLOCKD_TITLE_ID, 0, &pid);
        nsExit();
    }
    if (R_FAILED(r)) r = launch_by_pm(); /* the system may refuse ns:s to an application */
    if (R_FAILED(r)) {
        *rc = (uint32_t)r;
        return CLOCKD_FAILED;
    }
    return CLOCKD_LAUNCHED;
}
