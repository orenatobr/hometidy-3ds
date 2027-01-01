/* HomeTidy clock service: the network clock of the app, as a system process that keeps running
 * after the app is closed, until the console is shut down.
 *
 * Luma3DS loads it from sdmc:/luma/sysmodules/0004013000F7D402.cxi when a program with that
 * title id is launched (needs "Enable loading external FIRMs and modules" and "Enable game
 * patching"). HomeTidy launches it on start. No screen, no APT: only what netclock.c needs.
 */
#include <3ds.h>
#include <stdlib.h>

#include "../clockd_launch.h"
#include "../netclock.h"

#define SRV_NOTIFY_TERMINATE 0x100

/* A system process has no application memory to split, so take a fixed, small heap.
 * No linear heap: nothing here needs one (the socket buffer is plain heap), and on the console
 * the kernel refused a 4 KB linear block, which made the old code svcBreak at every boot
 * (Luma crash dump 2027-01-01, pc in svcBreak, lr in this function). */
void __system_allocateHeaps(void)
{
    extern char *fake_heap_start, *fake_heap_end;
    extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size;
    u32 tmp = 0;

    __ctru_heap_size = 0x100000; /* the NTP socket buffer alone is 128 KB */
    __ctru_linear_heap = 0;
    __ctru_linear_heap_size = 0;
    __ctru_heap = 0x08000000;
    if (R_FAILED(svcControlMemory(&tmp, __ctru_heap, 0, __ctru_heap_size, MEMOP_ALLOC, MEMPERM_READ | MEMPERM_WRITE)))
        svcBreak(USERBREAK_PANIC);
    fake_heap_start = (char *)__ctru_heap;
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}

void __appInit(void)
{
    srvInit();
    fsInit();
    archiveMountSdmc();
}

void __appExit(void)
{
    archiveUnmountAll();
    fsExit();
    srvExit();
}

int main(void)
{
    if (clockd_alive()) return 0; /* another copy is already running */

    Handle notify = 0;
    Result nrc = srvEnableNotification(&notify);
    if (R_FAILED(nrc)) notify = 0;
    if (notify) srvSubscribe(SRV_NOTIFY_TERMINATE);
    clk_log("main: up, notifications %08X", (unsigned)nrc);

    clk_start();
    for (;;) {
        if (notify && R_SUCCEEDED(svcWaitSynchronization(notify, 5ULL * 1000 * 1000 * 1000))) {
            u32 id = 0;
            if (R_SUCCEEDED(srvReceiveNotification(&id)) && id == SRV_NOTIFY_TERMINATE) break;
        } else if (!notify) {
            svcSleepThread(5ULL * 1000 * 1000 * 1000);
        }
    }
    clk_log("main: stopping");
    clk_stop();
    return 0;
}
