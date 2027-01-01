#!/usr/bin/env python3
"""Regenerate tests/tz_golden.h: the IANA offsets that source/core/tz.c must reproduce.

    python3 tests/gen_tz_golden.py > tests/tz_golden.h

For every 3DS country and candidate zone (same order as COUNTRIES in tz.c) it records the
UTC offset at START and at every transition up to END, read from the system tzdata.
"""
import datetime as dt
import os
import zoneinfo

START = int(dt.datetime(2026, 1, 1, tzinfo=dt.timezone.utc).timestamp())
END = int(dt.datetime(2037, 1, 1, tzinfo=dt.timezone.utc).timestamp())

# 3DS country code -> IANA zones, default first. Mirrors the order in source/core/tz.c.
US = ["America/New_York", "America/Chicago", "America/Denver", "America/Phoenix", "America/Los_Angeles",
      "America/Anchorage", "Pacific/Honolulu"]
MAP = {
    1: ["Asia/Tokyo"], 8: ["America/Anguilla"], 9: ["America/Antigua"], 10: ["America/Argentina/Buenos_Aires"],
    11: ["America/Aruba"], 12: ["America/Nassau"], 13: ["America/Barbados"], 14: ["America/Belize"],
    15: ["America/La_Paz"], 16: ["America/Sao_Paulo", "America/Manaus", "America/Rio_Branco", "America/Noronha"],
    17: ["America/Tortola"],
    18: ["America/Toronto", "America/Halifax", "America/St_Johns", "America/Winnipeg", "America/Regina",
         "America/Edmonton", "America/Vancouver"],
    19: ["America/Cayman"], 20: ["America/Santiago", "America/Punta_Arenas", "Pacific/Easter"],
    21: ["America/Bogota"], 22: ["America/Costa_Rica"], 23: ["America/Dominica"], 24: ["America/Santo_Domingo"],
    25: ["America/Guayaquil"], 26: ["America/El_Salvador"], 27: ["America/Cayenne"], 28: ["America/Grenada"],
    29: ["America/Guadeloupe"], 30: ["America/Guatemala"], 31: ["America/Guyana"], 32: ["America/Port-au-Prince"],
    33: ["America/Tegucigalpa"], 34: ["America/Jamaica"], 35: ["America/Martinique"],
    36: ["America/Mexico_City", "America/Cancun", "America/Hermosillo", "America/Tijuana"],
    37: ["America/Montserrat"], 38: ["America/Curacao"], 39: ["America/Managua"], 40: ["America/Panama"],
    41: ["America/Asuncion"], 42: ["America/Lima"], 43: ["America/St_Kitts"], 44: ["America/St_Lucia"],
    45: ["America/St_Vincent"], 46: ["America/Paramaribo"], 47: ["America/Port_of_Spain"],
    48: ["America/Grand_Turk"], 49: US, 50: ["America/Montevideo"], 51: ["America/St_Thomas"],
    52: ["America/Caracas"],
    64: ["Europe/Tirane"],
    65: ["Australia/Sydney", "Australia/Adelaide", "Australia/Brisbane", "Australia/Darwin", "Australia/Perth"],
    66: ["Europe/Vienna"], 67: ["Europe/Brussels"], 68: ["Europe/Sarajevo"], 69: ["Africa/Gaborone"],
    70: ["Europe/Sofia"], 71: ["Europe/Zagreb"], 72: ["Asia/Nicosia"], 73: ["Europe/Prague"],
    74: ["Europe/Copenhagen"], 75: ["Europe/Tallinn"], 76: ["Europe/Helsinki"], 77: ["Europe/Paris"],
    78: ["Europe/Berlin"], 79: ["Europe/Athens"], 80: ["Europe/Budapest"], 81: ["Atlantic/Reykjavik"],
    82: ["Europe/Dublin"], 83: ["Europe/Rome"], 84: ["Europe/Riga"], 85: ["Africa/Maseru"],
    86: ["Europe/Vaduz"], 87: ["Europe/Vilnius"], 88: ["Europe/Luxembourg"], 89: ["Europe/Skopje"],
    90: ["Europe/Malta"], 91: ["Europe/Podgorica"], 92: ["Africa/Maputo"], 93: ["Africa/Windhoek"],
    94: ["Europe/Amsterdam"], 95: ["Pacific/Auckland"], 96: ["Europe/Oslo"], 97: ["Europe/Warsaw"],
    98: ["Europe/Lisbon", "Atlantic/Azores"], 99: ["Europe/Bucharest"],
    100: ["Europe/Moscow", "Europe/Kaliningrad", "Europe/Samara", "Asia/Yekaterinburg", "Asia/Omsk",
          "Asia/Krasnoyarsk", "Asia/Irkutsk", "Asia/Yakutsk", "Asia/Vladivostok", "Asia/Magadan", "Asia/Kamchatka"],
    101: ["Europe/Belgrade"], 102: ["Europe/Bratislava"], 103: ["Europe/Ljubljana"], 104: ["Africa/Johannesburg"],
    105: ["Europe/Madrid", "Atlantic/Canary"], 106: ["Africa/Mbabane"], 107: ["Europe/Stockholm"],
    108: ["Europe/Zurich"], 109: ["Europe/Istanbul"], 110: ["Europe/London"], 111: ["Africa/Lusaka"],
    112: ["Africa/Harare"], 113: ["Asia/Baku"], 114: ["Africa/Nouakchott"], 115: ["Africa/Bamako"],
    116: ["Africa/Niamey"], 117: ["Africa/Ndjamena"], 118: ["Africa/Khartoum"], 119: ["Africa/Asmara"],
    120: ["Africa/Djibouti"], 121: ["Africa/Mogadishu"], 122: ["Europe/Andorra"], 123: ["Europe/Gibraltar"],
    124: ["Europe/Guernsey"], 125: ["Europe/Isle_of_Man"], 126: ["Europe/Jersey"], 127: ["Europe/Monaco"],
    128: ["Asia/Taipei"], 136: ["Asia/Seoul"], 144: ["Asia/Hong_Kong"], 145: ["Asia/Macau"],
    152: ["Asia/Jakarta", "Asia/Makassar", "Asia/Jayapura"], 153: ["Asia/Singapore"], 154: ["Asia/Bangkok"],
    155: ["Asia/Manila"], 156: ["Asia/Kuala_Lumpur"], 160: ["Asia/Shanghai"], 168: ["Asia/Dubai"],
    169: ["Asia/Kolkata"], 170: ["Africa/Cairo"], 171: ["Asia/Muscat"], 172: ["Asia/Qatar"], 173: ["Asia/Kuwait"],
    174: ["Asia/Riyadh"], 175: ["Asia/Damascus"], 176: ["Asia/Bahrain"], 177: ["Asia/Amman"],
    184: ["Europe/San_Marino"], 185: ["Europe/Vatican"], 186: ["Atlantic/Bermuda"],
}


def version() -> str:
    for p in zoneinfo.TZPATH:
        f = os.path.join(p, "tzdata.zi")
        if os.path.exists(f):
            return open(f).readline().strip("# \n")
    return "unknown"


def off(z: zoneinfo.ZoneInfo, t: int) -> int:
    d = dt.datetime.fromtimestamp(t, z).utcoffset()
    return int(d.total_seconds() // 60)


def transitions(name: str):
    z = zoneinfo.ZoneInfo(name)
    out = [(START, off(z, START))]
    prev = out[0][1]
    for t in range(START + 3600, END + 1, 3600):
        cur = off(z, t)
        if cur != prev:  # bisect the hour for the first second with the new offset
            lo, hi = t - 3600, t
            while hi - lo > 1:
                mid = (lo + hi) // 2
                lo, hi = (mid, hi) if off(z, mid) == prev else (lo, mid)
            out.append((hi, cur))
            prev = cur
    return out


cache = {}
print(f"/* Generated by tests/gen_tz_golden.py from tzdata {version()}. Do not edit. */")
print("#define GOLD_START %dLL\n#define GOLD_END %dLL" % (START, END))
print("typedef struct { unsigned country, cand; long long utc_s; int off_min; } GoldRow;")
print("static const GoldRow GOLD[] = {")
for cid, names in MAP.items():
    for i, n in enumerate(names):
        cache.setdefault(n, transitions(n))
        for t, o in cache[n]:
            print(f"    {{{cid}, {i}, {t}LL, {o}}},")
print("};")
