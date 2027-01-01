#include "netclock.h"

#include <3ds.h>
#include <arpa/inet.h>
#include <malloc.h>
#include <netdb.h>
#include <poll.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "clockd_launch.h"
#include "core/plan.h"
#include "core/tz.h"

#define CFG_PATH "sdmc:/3ds/HomeTidy/clock.cfg"
#define SOC_BUF_SIZE 0x20000
#define THREAD_STACK 0x8000
#define SYNC_OK_MS (60 * 60 * 1000LL)     /* next reading after a good one */
#define RETRY_MIN_MS (30 * 1000LL)        /* first retry after a failure, doubled up to RETRY_MAX_MS */
#define RETRY_MAX_MS (15 * 60 * 1000LL)
#define NO_WIFI_MS (15 * 1000LL)
#define CHECK_MS 2000LL                   /* how often the console clock is compared with network time */
#define SET_RETRY_MS (10 * 60 * 1000LL)   /* wait after a set the service refused, so it is not hammered */
#define SET_UNVERIFIED_MS (60 * 60 * 1000LL) /* wait after a set that was accepted but not seen: each set is a NAND write */
#define QUERY_TIMEOUT_MS 2500
#define CFG_POLL_MS (30 * 1000LL)         /* the service rereads the choices the app saved */
#define HEARTBEAT_MS (60 * 1000LL)        /* the service says it is alive; the app looks every ALIVE_POLL_MS */
#define ALIVE_POLL_MS (30 * 1000LL)
#define NTP_UNIX_MS_1900 2208988800000LL  /* osGetTime() counts from 1900 */
#define Y2K_UNIX_MS 946684800000LL        /* ptm times count from 2000 */

static const char *const HOSTS[] = {"0.pool.ntp.org", "1.pool.ntp.org", "2.pool.ntp.org",
                                    "3.pool.ntp.org", "time.cloudflare.com", "time.nist.gov"};
#define NHOSTS (sizeof HOSTS / sizeof *HOSTS)

static struct {
    LightLock lock;
    Thread thread;
    atomic_int quit, want_sync;
    /* below: guarded by lock */
    ClkState state;
    bool have;       /* anchor holds a network reading */
    PlanAnchor anchor;
    int32_t delay_ms;
    NtpStatus ntp_err;
    const TzCountry *country;
    unsigned zone_idx;
    bool confirmed, apply, set_done, set_unverified;
    uint32_t set_rc;
    int64_t diff_ms;
    atomic_int daemon_up; /* app only: the background service is running */
} G;

static int64_t mono_ms(void) { return (int64_t)(svcGetSystemTick() * 1000ULL / SYSCLOCK_ARM11); }
static int64_t console_ms(void) { return (int64_t)osGetTime() - NTP_UNIX_MS_1900; }

/* ---- saved choices --------------------------------------------------------------------- */

/* Read the saved choices. Called at start and, in the background service, again when the app saves. */
static void cfg_load(void)
{
    bool apply = true, has_zone = false;
    unsigned zone = 0;
    FILE *f = fopen(CFG_PATH, "r");
    if (f) {
        char line[96];
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (!strcmp(line, "apply=0")) apply = false;
            if (!strncmp(line, "zone=", 5) && G.country)
                for (unsigned i = 0; i < G.country->n; i++)
                    if (!strcmp(tz_zone(G.country, i)->name, line + 5)) { zone = i; has_zone = true; }
        }
        fclose(f);
    }
    LightLock_Lock(&G.lock);
    G.apply = apply;
    if (has_zone) {
        G.zone_idx = zone;
        G.confirmed = true;
    }
    LightLock_Unlock(&G.lock);
}

static void cfg_save(void)
{
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/HomeTidy", 0777);
    FILE *f = fopen(CFG_PATH, "w");
    if (!f) return;
    LightLock_Lock(&G.lock);
    if (G.country && G.confirmed) fprintf(f, "zone=%s\n", tz_zone(G.country, G.zone_idx)->name);
    fprintf(f, "apply=%d\n", G.apply ? 1 : 0);
    LightLock_Unlock(&G.lock);
    fclose(f);
}

/* ---- background service heartbeat ---------------------------------------------------- */

#ifdef HT_CLOCKD
/* What the app shows about the service. Written once a minute, on the SD card. */
static void status_write(void)
{
    LightLock_Lock(&G.lock);
    long long synced = G.have ? (long long)G.anchor.utc_ms : 0;
    int state = (int)G.state, set_rc = (int)G.set_rc;
    LightLock_Unlock(&G.lock);
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/HomeTidy", 0777);
    FILE *f = fopen(CLOCKD_STATUS_PATH, "w");
    if (!f) return;
    fprintf(f, "hb=%lld\nstate=%d\nsynced_utc=%lld\nset_rc=%08X\n", (long long)console_ms(), state, synced, (unsigned)set_rc);
    fclose(f);
}

#define LOG_PATH "sdmc:/3ds/HomeTidy/clockd.log"
#define LOG_MAX 0x4000 /* bytes per run; a new run starts the file over */

void clk_log(const char *fmt, ...)
{
    static LightLock lk = 1; /* 1 = unlocked */
    static bool fresh = true;
    static unsigned used;
    LightLock_Lock(&lk);
    if (used < LOG_MAX) {
        mkdir("sdmc:/3ds", 0777);
        mkdir("sdmc:/3ds/HomeTidy", 0777);
        FILE *f = fopen(LOG_PATH, fresh ? "w" : "a");
        if (f) {
            fresh = false;
            int64_t t = console_ms() / 1000;
            int n = fprintf(f, "%02d:%02d:%02d ", (int)(t / 3600 % 24), (int)(t / 60 % 60), (int)(t % 60));
            va_list ap;
            va_start(ap, fmt);
            n += vfprintf(f, fmt, ap);
            va_end(ap);
            fputc('\n', f);
            used += (unsigned)n + 1;
            if (used >= LOG_MAX) fputs("log full\n", f);
            fclose(f);
        }
    }
    LightLock_Unlock(&lk);
}
#endif

/* Zone from the console's state or province (CFG block 0x000B0002), -1 when it does not settle it. */
static int state_zone(const TzCountry *c)
{
    static uint8_t blk[0x800]; /* big buffers are static: the 3DS main thread stack is small */
    if (!c || R_FAILED(cfguInit())) return -1;
    Result rc = CFGU_GetConfigInfoBlk2(sizeof blk, 0x000B0002, blk);
    cfguExit();
    return R_SUCCEEDED(rc) ? tz_zone_of_state(c, blk, sizeof blk) : -1;
}

/* Country of the console (System Settings > Profile): CFG block 0x000B0000, byte 3. */
static const TzCountry *country_detect(void)
{
    uint8_t blk[4] = {0};
    if (R_FAILED(cfguInit())) return NULL;
    Result rc = CFGU_GetConfigInfoBlk2(sizeof blk, 0x000B0000, blk);
    cfguExit();
    return R_SUCCEEDED(rc) ? tz_country(blk[3]) : NULL;
}

/* ---- network --------------------------------------------------------------------------- */

static uint64_t make_nonce(void)
{
    uint64_t n = 0;
    if (R_FAILED(psInit())) n = 0;
    else {
        if (R_FAILED(PS_GenerateRandomBytes(&n, sizeof n))) n = 0;
        psExit();
    }
    if (!n) { /* no random service: mix the tick counter and the clock (splitmix64) */
        n = svcGetSystemTick() ^ ((uint64_t)osGetTime() << 22);
        n = (n ^ (n >> 30)) * 0xBF58476D1CE4E5B9ULL;
        n = (n ^ (n >> 27)) * 0x94D049BB133111EBULL;
        n ^= n >> 31;
    }
    return n | 1; /* never zero */
}

/* One request to one host. Only a reply from that address that echoes our nonce counts. */
static bool query_host(const char *host, NtpSample *out)
{
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM}, *res = NULL;
    if (getaddrinfo(host, "123", &hints, &res) != 0 || !res) return false;
    struct sockaddr_in to;
    memcpy(&to, res->ai_addr, sizeof to);
    freeaddrinfo(res);

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;
    uint8_t req[NTP_PKT_LEN], rep[NTP_PKT_LEN + 64];
    uint64_t nonce = make_nonce();
    ntp_request(req, nonce);

    bool ok = false;
    int64_t t1 = mono_ms();
    if (sendto(fd, req, sizeof req, 0, (struct sockaddr *)&to, sizeof to) == (ssize_t)sizeof req) {
        while (!atomic_load(&G.quit) && mono_ms() - t1 < QUERY_TIMEOUT_MS) {
            struct pollfd p = {.fd = fd, .events = POLLIN};
            int r = poll(&p, 1, 200);
            if (r < 0) break;
            if (r == 0) continue;
            struct sockaddr_in from;
            socklen_t fl = sizeof from;
            ssize_t n = recvfrom(fd, rep, sizeof rep, 0, (struct sockaddr *)&from, &fl);
            int64_t t4 = mono_ms();
            if (n < 0) break;
            if (from.sin_addr.s_addr != to.sin_addr.s_addr || from.sin_port != to.sin_port) continue; /* not the server */
            NtpStatus st = ntp_reply(rep, (size_t)n, nonce, t4 - t1, out);
            if (st == NTP_OK) {
                out->at_ms = t4;
                out->peer = to.sin_addr.s_addr;
                ok = true;
            } else {
                LightLock_Lock(&G.lock);
                G.ntp_err = st;
                LightLock_Unlock(&G.lock);
            }
            break;
        }
    }
    close(fd);
    return ok;
}

/* Ask servers one after another until two of them agree. */
static bool read_network_time(NtpSample *out)
{
    void *buf = memalign(0x1000, SOC_BUF_SIZE);
    if (!buf) {
        clk_log("ntp: no memory for the socket buffer");
        return false;
    }
    Result src = socInit(buf, SOC_BUF_SIZE);
    if (R_FAILED(src)) {
        clk_log("ntp: socInit failed %08X", (unsigned)src);
        free(buf);
        return false;
    }
    NtpSample got[NHOSTS];
    size_t n = 0;
    bool ok = false;
    for (size_t i = 0; i < NHOSTS && !ok && !atomic_load(&G.quit); i++) {
        if (!query_host(HOSTS[i], &got[n])) continue;
        n++;
        const NtpSample *best = ntp_agree(got, n);
        if (best) {
            *out = *best;
            ok = true;
        }
    }
    socExit();
    free(buf);
    if (!ok) clk_log("ntp: no two servers agreed (%zu answered, last refusal %d)", n, (int)G.ntp_err);
    return ok;
}

/* ---- console clock --------------------------------------------------------------------- */

/* Write @p local_ms (Unix-based, local) into the console: the same two calls Luma3DS's own NTP
 * menu makes. Returns the first error. */
static Result set_console_time(int64_t local_ms)
{
    Result rc = ptmSysmInit();
    if (R_FAILED(rc)) return rc;
    int64_t y2k = local_ms - Y2K_UNIX_MS;
    rc = PTMSYSM_SetUserTime(y2k);
    if (R_SUCCEEDED(rc) && R_SUCCEEDED(ptmSetsInit())) { /* best effort: HOME shows the user time either way */
        PTMSETS_SetSystemTime(y2k);
        ptmSetsExit();
    }
    ptmSysmExit();
    return rc;
}

/* Compare the console clock with network local time and fix it when it is off. */
static void reconcile(int64_t *next_set_ok, bool service_owns_clock)
{
    int64_t mono = mono_ms(), con = console_ms();
    LightLock_Lock(&G.lock);
    if (G.have && !plan_anchor_ok(&G.anchor, mono, con)) {
        G.have = false; /* distrusted: read the network again before touching the clock */
        atomic_store(&G.want_sync, 1);
    }
    Plan p = {0};
    if (G.have && G.country) {
        p = plan_console(&G.anchor, tz_zone(G.country, G.zone_idx), mono, con, G.confirmed && G.apply && !service_owns_clock);
        G.diff_ms = p.diff_ms;
    }
    LightLock_Unlock(&G.lock);
    if (!p.set || mono < *next_set_ok) return;

    Result rc = set_console_time(p.target_ms + (mono_ms() - mono));
    bool took = false;
    clk_log("set: console %+lld ms off, ptm rc %08X", (long long)p.diff_ms, (unsigned)rc);
    for (int i = 0; R_SUCCEEDED(rc) && i < 40 && !took; i++) { /* read it back: the shared page may lag a moment */
        svcSleepThread(100 * 1000000LL);
        int64_t m2 = mono_ms(), c2 = console_ms(), want = p.target_ms + (m2 - mono);
        took = c2 - want < PLAN_SET_MIN_DIFF_MS && want - c2 < PLAN_SET_MIN_DIFF_MS;
    }
    LightLock_Lock(&G.lock);
    G.set_done = took;
    G.set_unverified = !took && R_SUCCEEDED(rc); /* accepted, but the console clock has not shown it yet */
    G.set_rc = R_FAILED(rc) ? (uint32_t)rc : 0;
    clk_log("set: %s", took ? "read back right" : G.set_unverified ? "accepted, not seen yet" : "refused");
    if (took) { /* the console clock jumped: rebase the anchor on the new reading */
        int64_t m3 = mono_ms();
        G.anchor = (PlanAnchor){plan_utc(&G.anchor, m3), m3, console_ms()};
        G.diff_ms = 0;
    } else {
        *next_set_ok = mono + (G.set_unverified ? SET_UNVERIFIED_MS : SET_RETRY_MS);
    }
    LightLock_Unlock(&G.lock);
#ifdef HT_CLOCKD
    if (took) status_write(); /* the old beat now looks like the future: say we are alive on the new clock */
#endif
}

/* ---- thread ---------------------------------------------------------------------------- */

static void set_state(ClkState s)
{
    LightLock_Lock(&G.lock);
    bool changed = G.state != s;
    G.state = s;
    LightLock_Unlock(&G.lock);
    if (changed) clk_log("state %d", (int)s);
}

static void worker(void *arg)
{
    (void)arg;
    int64_t next_sync = 0, next_check = 0, next_set_ok = 0, backoff = RETRY_MIN_MS;
#ifdef HT_CLOCKD
    int64_t next_cfg = 0, next_beat = 0;
#else
    int64_t next_alive = 0;
#endif
    while (!atomic_load(&G.quit)) {
        int64_t now = mono_ms();
        if (atomic_exchange(&G.want_sync, 0)) {
            next_sync = 0;
            backoff = RETRY_MIN_MS;
        }
        if (now >= next_sync) {
            if (osGetWifiStrength() == 0) {
                set_state(CLK_NO_WIFI);
                next_sync = now + NO_WIFI_MS;
            } else {
                set_state(CLK_SYNCING);
                NtpSample s;
                if (read_network_time(&s)) {
                    int64_t m = mono_ms(), c = console_ms();
                    LightLock_Lock(&G.lock);
                    G.anchor = (PlanAnchor){s.utc_ms + (m - s.at_ms), m, c};
                    G.delay_ms = s.delay_ms;
                    G.have = true;
                    G.state = CLK_SYNCED;
                    LightLock_Unlock(&G.lock);
                    clk_log("ntp: synced, delay %d ms, utc %lld", (int)s.delay_ms, (long long)G.anchor.utc_ms);
                    next_sync = now + SYNC_OK_MS;
                    backoff = RETRY_MIN_MS;
                    next_check = 0;
                } else {
                    set_state(CLK_FAILED);
                    next_sync = now + backoff;
                    if (backoff < RETRY_MAX_MS) backoff *= 2;
                }
            }
        }
#ifdef HT_CLOCKD
        if (now >= next_cfg) {
            cfg_load();
            next_cfg = now + CFG_POLL_MS;
        }
        if (now >= next_beat) {
            status_write();
            next_beat = now + HEARTBEAT_MS;
        }
#else
        if (now >= next_alive) { /* the background service, when it runs, is the only one to set the clock */
            atomic_store(&G.daemon_up, clockd_alive());
            next_alive = now + ALIVE_POLL_MS;
        }
#endif
        if (now >= next_check) {
            reconcile(&next_set_ok, atomic_load(&G.daemon_up));
            next_check = now + CHECK_MS;
        }
        svcSleepThread(200 * 1000000LL);
    }
}

void clk_start(void)
{
    LightLock_Init(&G.lock);
    G.country = country_detect();
    cfg_load();
    if (G.country && G.country->n == 1) G.confirmed = true; /* nothing to choose */
    if (G.country && !G.confirmed) { /* a saved choice wins; otherwise the console's state may settle it */
        int z = state_zone(G.country);
        if (z >= 0) {
            G.zone_idx = (unsigned)z;
            G.confirmed = true;
        }
    }
    G.state = CLK_NO_WIFI;
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    G.thread = threadCreate(worker, NULL, THREAD_STACK, prio < 0x3F ? prio + 1 : prio, -2, false); /* a little below the UI thread */
    if (!G.thread) G.state = CLK_FAILED;
    clk_log("start: country %s, %u zone(s), confirmed %d, apply %d, thread %s", G.country ? G.country->iso : "?",
            G.country ? G.country->n : 0, (int)G.confirmed, (int)G.apply, G.thread ? "ok" : "FAILED");
}

void clk_stop(void)
{
    if (!G.thread) return;
    atomic_store(&G.quit, 1);
    if (R_SUCCEEDED(threadJoin(G.thread, 5ULL * 1000 * 1000 * 1000))) threadFree(G.thread);
    G.thread = NULL; /* a join that timed out leaves the thread to die with the process */
}

void clk_info(ClkInfo *o)
{
    memset(o, 0, sizeof *o);
    int64_t mono = mono_ms(), con = console_ms();
    LightLock_Lock(&G.lock);
    o->state = G.state;
    o->apply = G.apply;
    o->daemon = atomic_load(&G.daemon_up);
    o->zone_confirmed = G.confirmed;
    o->delay_ms = G.delay_ms;
    o->console_diff_ms = G.diff_ms;
    o->set_done = G.set_done;
    o->set_unverified = G.set_unverified;
    o->set_rc = G.set_rc;
    o->ntp_err = G.ntp_err;
    const TzZone *z = NULL;
    if (G.country) {
        o->iso[0] = G.country->iso[0];
        o->iso[1] = G.country->iso[1];
        o->zone_idx = G.zone_idx;
        o->zone_n = G.country->n;
        z = tz_zone(G.country, G.zone_idx);
        o->zone_name = z->name;
    }
    if (G.have && plan_anchor_ok(&G.anchor, mono, con)) {
        int64_t utc = plan_utc(&G.anchor, mono);
        o->have_time = true;
        o->utc_ms = utc;
        o->age_s = (mono - G.anchor.tick_ms) / 1000;
        if (z) {
            o->offset_min = tz_offset_min(z, utc / 1000, &o->dst);
            o->local_ms = utc + o->offset_min * 60000LL;
        }
    }
    LightLock_Unlock(&G.lock);
}

void clk_sync_now(void) { atomic_store(&G.want_sync, 1); }

void clk_next_zone(void)
{
    LightLock_Lock(&G.lock);
    if (G.country && G.country->n > 1) {
        G.zone_idx = G.confirmed ? (G.zone_idx + 1) % G.country->n : G.zone_idx;
        G.confirmed = true;
        G.set_done = false;
    }
    LightLock_Unlock(&G.lock);
    cfg_save();
}

void clk_toggle_apply(void)
{
    LightLock_Lock(&G.lock);
    G.apply = !G.apply;
    LightLock_Unlock(&G.lock);
    cfg_save();
}
