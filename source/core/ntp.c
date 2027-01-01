#include "ntp.h"

#define NTP_TO_UNIX_S 2208988800LL /* 1900-01-01 to 1970-01-01 */
#define MIN_UTC_MS 1735689600000LL /* 2025-01-01 */
#define MAX_UTC_MS 4102444800000LL /* 2100-01-01 */

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }

/* NTP timestamp (32.32 seconds since 1900) to Unix ms. The era counter is not sent, so a value
 * with the top bit clear is read as 2036-2104 (RFC 4330 s3). */
static int64_t ts_ms(const uint8_t *p)
{
    int64_t sec = be32(p);
    if (!(sec & 0x80000000LL)) sec += 1LL << 32;
    return (sec - NTP_TO_UNIX_S) * 1000 + (int64_t)(((uint64_t)be32(p + 4) * 1000 + (1ULL << 31)) >> 32);
}

void ntp_request(uint8_t pkt[NTP_PKT_LEN], uint64_t nonce)
{
    for (int i = 0; i < NTP_PKT_LEN; i++) pkt[i] = 0;
    pkt[0] = 0x23; /* LI 0, VN 4, mode 3 (client) */
    for (int i = 0; i < 8; i++) pkt[40 + i] = (uint8_t)(nonce >> (56 - 8 * i));
}

bool ntp_plausible(int64_t utc_ms) { return utc_ms >= MIN_UTC_MS && utc_ms < MAX_UTC_MS; }

NtpStatus ntp_reply(const uint8_t *pkt, size_t len, uint64_t nonce, int64_t rtt_ms, NtpSample *out)
{
    if (len < NTP_PKT_LEN) return NTP_SHORT;
    unsigned li = pkt[0] >> 6, vn = (pkt[0] >> 3) & 7, mode = pkt[0] & 7;
    if (mode != 4 || (vn != 3 && vn != 4)) return NTP_MODE;
    if (pkt[1] == 0) return NTP_KOD;
    if (li == 3 || pkt[1] > 15) return NTP_UNSYNC;
    if (nonce == 0 || be64(pkt + 24) != nonce) return NTP_ORIGIN;
    if (be64(pkt + 32) == 0 || be64(pkt + 40) == 0) return NTP_TIME;

    int64_t t2 = ts_ms(pkt + 32), t3 = ts_ms(pkt + 40);
    if (t3 < t2 || !ntp_plausible(t3)) return NTP_TIME;
    if (rtt_ms < 0) return NTP_DELAY;
    int64_t delay = rtt_ms - (t3 - t2);
    if (delay < -50 || delay > NTP_MAX_DELAY_MS) return NTP_DELAY; /* a little negative is clock granularity */
    if (delay < 0) delay = 0;

    out->utc_ms = t3 + delay / 2;
    out->delay_ms = (int32_t)delay;
    out->stratum = pkt[1];
    out->at_ms = 0;
    return NTP_OK;
}

const NtpSample *ntp_agree(const NtpSample *s, size_t n)
{
    const NtpSample *best = NULL;
    size_t best_votes = 0;
    for (size_t i = 0; i < n; i++) {
        size_t votes = 0;
        for (size_t j = 0; j < n; j++) { /* compare "UTC minus local clock": it is the same for every sample of a true clock */
            int64_t d = (s[i].utc_ms - s[i].at_ms) - (s[j].utc_ms - s[j].at_ms);
            if ((d < 0 ? -d : d) > NTP_AGREE_MS) continue;
            bool dup = false; /* a second name for a server already counted adds nothing */
            for (size_t k = 0; k < j && !dup; k++) {
                int64_t e = (s[i].utc_ms - s[i].at_ms) - (s[k].utc_ms - s[k].at_ms);
                dup = (e < 0 ? -e : e) <= NTP_AGREE_MS && (s[k].peer == s[j].peer || !s[j].peer);
            }
            votes += !dup;
        }
        if (votes > best_votes || (votes == best_votes && best && s[i].delay_ms < best->delay_ms)) {
            best = &s[i];
            best_votes = votes;
        }
    }
    return best_votes >= 2 && best_votes * 2 > n ? best : NULL; /* a strict majority, so a 2-2 split trusts nobody */
}
