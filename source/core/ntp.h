/** @file ntp.h
 *  SNTP client messages (RFC 4330): build the request, check the reply, pick a trustworthy sample.
 *
 *  Pure functions on byte buffers, so they run in host tests. The sockets live in clock.c.
 *  The reply comes from the network, so nothing in it is trusted until it passes ntp_reply().
 */
#ifndef HT_NTP_H
#define HT_NTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NTP_PKT_LEN 48
#define NTP_MAX_DELAY_MS 3000 /* a longer round trip says nothing useful about the clock */
#define NTP_AGREE_MS 1000     /* two servers that differ by more than this are not confirming each other */

typedef struct {
    int64_t utc_ms;   /* Unix time (UTC) when the reply arrived */
    int64_t at_ms;    /* local monotonic clock when the reply arrived, to compare samples taken apart */
    int32_t delay_ms; /* network round trip, server processing time taken out */
    uint8_t stratum;
    uint32_t peer;    /* server IPv4 address: one vote per address, however many names lead to it */
} NtpSample;

typedef enum {
    NTP_OK = 0,
    NTP_SHORT,   /* fewer than 48 bytes */
    NTP_MODE,    /* not a server reply, or an unknown protocol version */
    NTP_KOD,     /* stratum 0: the server asks clients to back off */
    NTP_UNSYNC,  /* server has no time itself (leap alarm or stratum > 15) */
    NTP_ORIGIN,  /* does not echo our request: stale or forged */
    NTP_TIME,    /* missing, reversed or implausible timestamps */
    NTP_DELAY,   /* round trip too long or impossible */
} NtpStatus;

/** Write a client request. @p nonce goes in the transmit field and must come back in the
 *  reply's origin field (RFC 5905 s8); use a fresh random non-zero value per request. */
void ntp_request(uint8_t pkt[NTP_PKT_LEN], uint64_t nonce);

/** Check a reply to the request made with @p nonce. @p rtt_ms is the local time between send
 *  and receive. On NTP_OK, @p out holds the time (utc_ms, delay_ms, stratum; at_ms is left for
 *  the caller). */
NtpStatus ntp_reply(const uint8_t *pkt, size_t len, uint64_t nonce, int64_t rtt_ms, NtpSample *out);

/** Unix ms inside [2025-01-01, 2100-01-01): anything else is a broken or hostile source. */
bool ntp_plausible(int64_t utc_ms);

/** The sample to trust among @p n: the lowest delay of the largest group of samples that agree
 *  within NTP_AGREE_MS, provided a majority agree and at least two different servers (peer != 0).
 *  NULL otherwise. */
const NtpSample *ntp_agree(const NtpSample *s, size_t n);

#endif
