/* HomeTidy boot launcher: a tiny 3DSX that starts the clock service and then closes, leaving HOME.
 *
 * Installed as sdmc:/boot.3dsx with Luma's autoboot_mode = 3ds, it runs once per boot (HOME starts
 * it, autoboot_3ds_use_ns = 0). 0.6.1 left at once and one console stayed on a black screen, so it
 * now draws a line of text and stays for SHOW_S seconds before leaving.
 *
 * Why a plain exit looped (0.6.4, 0.6.5) and why 0.6.6 left the launcher suspended: Luma's 3DSX
 * loader sets RUNFLAG_APTCHAINLOAD on every 3DSX, and libctru then arms "chainload to self" at
 * start up, so an app that just returns is started again by the system. The launcher calls
 * aptClearChainloader before it returns, and aptExit closes it for real: HOME comes up clean with
 * nothing suspended behind it. Holding L, or running it by hand from the homebrew menu (uptime
 * past BOOT_PHASE_S), opens the homebrew menu it replaced, kept at sdmc:/3ds/HomeTidy/hbmenu.3dsx,
 * instead. If it cannot hand over it waits for START, visibly. What it did is in
 * sdmc:/3ds/HomeTidy/boot.log, with uptimes.
 */
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "../clockd_launch.h"

#define HBMENU_PATH "/3ds/HomeTidy/hbmenu.3dsx"
#define HBMENU_ARG0 "sdmc:/3ds/HomeTidy/hbmenu.3dsx"
#define LOG_PATH "sdmc:/3ds/HomeTidy/boot.log"
#define SHOW_S 4         /* at power on, show the text for this long before leaving for HOME */
#define BOOT_PHASE_S 120 /* under this uptime the launch is taken as the autoboot one */

/* Luma3DS's hb:ldr (what hbmenu uses): name the 3DSX the next launch of this title loads. It is a
 * kernel port, reached with svcConnectToPort like hbmenu does. srvGetServiceHandle would wait for
 * the service manager to register it, which never happens: the first 0.6.2 launcher hung there. */
static Result set_next_3dsx(const char *path, const char *arg0)
{
    Handle h = 0;
    Result rc = svcConnectToPort(&h, "hb:ldr");
    if (R_FAILED(rc)) return rc;

    static char argv[0x400]; /* u32 argc, then the argv strings, zero padded */
    memset(argv, 0, sizeof argv);
    argv[0] = 1;
    strncpy(argv + 4, arg0, sizeof argv - 5);

    u32 *cmd = getThreadCommandBuffer();
    cmd[0] = IPC_MakeHeader(2, 0, 2); /* SetTarget */
    cmd[1] = IPC_Desc_StaticBuffer((u32)strlen(path) + 1, 0);
    cmd[2] = (u32)path;
    rc = svcSendSyncRequest(h);
    if (R_SUCCEEDED(rc)) rc = (Result)cmd[1];
    if (R_SUCCEEDED(rc)) {
        cmd = getThreadCommandBuffer();
        cmd[0] = IPC_MakeHeader(3, 0, 2); /* SetArgv */
        cmd[1] = IPC_Desc_StaticBuffer((u32)sizeof argv, 1);
        cmd[2] = (u32)argv;
        rc = svcSendSyncRequest(h);
        if (R_SUCCEEDED(rc)) rc = (Result)cmd[1];
    }
    svcCloseHandle(h);
    return rc;
}

static void show_for(int frames)
{
    for (int i = 0; i < frames && aptMainLoop(); i++) {
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
}

static unsigned uptime_s(void) { return (unsigned)(svcGetSystemTick() / SYSCLOCK_ARM11); }

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/HomeTidy", 0777);
    FILE *lg = fopen(LOG_PATH, "w");
#define LOG(...) do { if (lg) { fprintf(lg, "%3us ", uptime_s()); fprintf(lg, __VA_ARGS__); fputc('\n', lg); fflush(lg); } } while (0)

    printf("HomeTidy clock service\n\n");
    LOG("launcher: up");
    uint32_t rc = 0;
    ClockdState st = clockd_start(&rc); /* does nothing when it is already running or not installed */
    static const char *const WHAT[] = {"not installed", "already running", "started", "did not start"};
    printf("Service: %s", WHAT[st]);
    if (st == CLOCKD_FAILED) printf(" (%08lX)", (unsigned long)rc);
    printf("\n");
    LOG("launcher: service %s rc %08X", WHAT[st], (unsigned)rc);

    /* at power on go to HOME; by hand, or with L held, open the homebrew menu */
    bool to_menu = uptime_s() >= BOOT_PHASE_S;
    if (!to_menu) {
        printf("\nOpening HOME. Hold L now for the homebrew menu.\n");
        unsigned t0 = uptime_s();
        while (aptMainLoop() && uptime_s() < t0 + SHOW_S) {
            hidScanInput();
            if (hidKeysHeld() & KEY_L) {
                to_menu = true;
                break;
            }
            show_for(1);
        }
    }

    bool chained = false;
    if (to_menu) {
        FILE *f = fopen("sdmc:" HBMENU_PATH, "rb");
        if (f) {
            fclose(f);
            Result r = set_next_3dsx(HBMENU_PATH, HBMENU_ARG0);
            LOG("launcher: hand over to the homebrew menu rc %08X", (unsigned)r);
            if (R_SUCCEEDED(r)) {
                aptSetChainloaderToSelf();
                chained = true;
            }
        } else {
            LOG("launcher: no %s", HBMENU_PATH);
        }
        if (chained) {
            printf("\nOpening the homebrew menu...\n");
            show_for(90); /* about a second and a half, long enough to read */
        } else {
            printf("\nCould not open the homebrew menu.\nPress START to exit.\n");
            while (aptMainLoop()) {
                hidScanInput();
                if (hidKeysDown() & KEY_START) break;
                show_for(1);
            }
        }
    }
    /* not chained to anything: close for real (libctru would chainload to self otherwise) */
    if (!chained) aptClearChainloader();
    LOG("launcher: leaving%s", chained ? " for the homebrew menu" : " to HOME");
    if (lg) fclose(lg);
    gfxExit();
    return 0;
}
