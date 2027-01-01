/* HomeTidy boot launcher: a tiny 3DSX that starts the clock service and gets out of the way.
 *
 * Installed as sdmc:/boot.3dsx with Luma's autoboot_mode = 3ds, it runs once per boot: Luma opens
 * HOME, HOME launches this, it starts the service and exits back to HOME. Run by hand later (from
 * the homebrew title, say), or with L held, it hands over to the homebrew menu it replaced, kept
 * at sdmc:/3ds/HomeTidy/hbmenu.3dsx, so boot.3dsx still opens hbmenu.
 */
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "../clockd_launch.h"

#define HBMENU_PATH "/3ds/HomeTidy/hbmenu.3dsx"
#define HBMENU_ARG0 "sdmc:/3ds/HomeTidy/hbmenu.3dsx"
#define BOOT_PHASE_S 120 /* uptime under which this launch is taken as the autoboot one */

/* Luma3DS's hb:ldr (what hbmenu uses): name the 3DSX the next launch of this title loads. */
static Result set_next_3dsx(const char *path, const char *arg0)
{
    Handle h = 0;
    Result rc = srvGetServiceHandle(&h, "hb:ldr");
    if (R_FAILED(rc)) return rc;

    static char argv[0x400]; /* u32 argc, then the argv strings, zero padded */
    memset(argv, 0, sizeof argv);
    argv[0] = 1;
    strncpy(argv + 4, arg0, sizeof argv - 5);

    u32 *cmd = getThreadCommandBuffer();
    cmd[0] = IPC_MakeHeader(2, 0, 2); /* SetTarget */
    cmd[1] = ((u32)strlen(path) + 1) << 14 | 2;
    cmd[2] = (u32)path;
    rc = svcSendSyncRequest(h);
    if (R_SUCCEEDED(rc)) rc = (Result)cmd[1];
    if (R_SUCCEEDED(rc)) {
        cmd = getThreadCommandBuffer();
        cmd[0] = IPC_MakeHeader(3, 0, 2); /* SetArgv */
        cmd[1] = (u32)sizeof argv << 14 | 2 | (1 << 10);
        cmd[2] = (u32)argv;
        rc = svcSendSyncRequest(h);
        if (R_SUCCEEDED(rc)) rc = (Result)cmd[1];
    }
    svcCloseHandle(h);
    return rc;
}

int main(void)
{
    hidScanInput();
    bool held = hidKeysHeld() & KEY_L;

    uint32_t rc = 0;
    clockd_start(&rc); /* does nothing when it is already running or not installed */

    bool autoboot = svcGetSystemTick() / SYSCLOCK_ARM11 < BOOT_PHASE_S;
    FILE *f = fopen("sdmc:" HBMENU_PATH, "rb");
    bool have_hbmenu = f != NULL;
    if (f) fclose(f);
    if (have_hbmenu && (!autoboot || held) && R_SUCCEEDED(set_next_3dsx(HBMENU_PATH, HBMENU_ARG0)))
        aptSetChainloaderToSelf();
    return 0;
}
