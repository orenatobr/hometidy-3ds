# HomeTidy

A 3DS app that does three chores, on the console itself:

1. **Sort the HOME Menu.** Titles go in alphabetical order, folders go last, and the titles inside each folder are packed and sorted too.
2. **Put a green check on a game.** Pick a game and a green badge is drawn on its HOME icon, handy for marking what you finished. Pick it again to bring the original icon back.
3. **Network clock.** While the app is open, a background thread reads the time from NTP servers and sets the console clock from it, following the country set on the console and its daylight saving.

The first two replace the usual routine of dumping `Launcher.dat` and `SaveData.dat` over FTP, sorting them on a computer and writing them back.

## Requirements

- A 3DS or 2DS with [Luma3DS](https://github.com/LumaTeam/Luma3DS). The CIA asks the system for file system rights that only a custom firmware grants.
- Any console region (JPN, USA, EUR/AUS, CHN, KOR, TWN). The app detects the region by itself, but the CIA's exheader can name only one extdata and one system save, so there is one CIA per region. Pick the one for your console.
- [FBI](https://github.com/nh-server/FBI-NH) or any other CIA installer.

## Install

1. Download `hometidy-<region>.cia` for your console from the [latest release](../../releases/latest). Australian consoles use EUR.
2. Copy it to the SD card and install it with FBI. All regions share one title id, so installing the right build replaces a wrong one.
3. Open **HomeTidy** from the HOME Menu.

## Use

### Sort HOME Menu

The app reads the layout, works out the new order and lists it on the top screen. Rows marked with an orange dot change position. **A** applies it.

Before writing anything it:

1. saves the current `Launcher.dat` and `SaveData.dat` to `sdmc:/3ds/HomeTidy/backup/<date-time>/`;
2. writes only the bytes that change;
3. reads both files back and compares them with what it meant to write;
4. puts the original bytes back if any step fails.

HOME keeps its own copy of the layout in memory and writes it over yours when it gets control back. So after a write the app disables the HOME button and offers **Reboot now**, which asks the system to reboot. If you would rather do it by hand, hold power and pick Reboot in the Luma menu.

**Y** restores the most recent backup (after taking a fresh backup of the current layout).

The order is:

1. system apps and the DS launcher, by title id;
2. titles whose name is unknown, by title id;
3. named titles, A to Z, ignoring case, punctuation, tags in `()` and `[]`, and a leading "The" or trailing ", The". Numbers sort by value, so "Zero 2" comes before "Zero 10". A few Nintendo 64 series (Banjo, Castlevania, Zelda, Pokemon, Turok) are filed under the series name and ordered by release date inside it, so Zelda goes Ocarina of Time then Majora's Mask, and Turok goes Dinosaur Hunter, Turok 2, Rage Wars, Turok 3. The list is the `N64_SERIES` table in `source/core/sortkey.c`; titles not in it sort by plain name;
4. folders, A to Z.

Empty cells are closed: the top level is packed from the first cell with no gaps between titles and folders, the same way titles inside a folder are packed. The cell of the game card (the one HOME keeps free for it) is never used. The layout works with any grid size, and running the app twice gives the same result.

### Green check

Pick a game on the bottom screen. The top screen shows the icon now next to the icon with the check. **A** toggles it. Games already marked show a small check on the list.

The list shows titles that sit inside a HOME folder, on the assumption that games live in folders and apps at the top level. A game left loose at the top is hidden by that rule: press **X** to show every title (the header says which view you are in). System apps never show.

Unmarking puts the original icon back. It uses the copy HomeTidy saved to `sdmc:/3ds/HomeTidy/icons/<title id>.bin` when it marked the game, and otherwise reads the icon from the title itself, so checks drawn by other tools can be undone too. Reboot afterwards to see the change.

### Network clock

From the moment HomeTidy starts, a background thread asks NTP servers (`pool.ntp.org`, Cloudflare, NIST) for the time over Wi-Fi, and repeats every hour. It needs the console to be online; with no Wi-Fi it waits and tries again.

The 3DS clock has no time zone: it stores the local time. So HomeTidy works out local time itself:

- The **country** is the one set in System Settings (Profile). It maps to a time zone, with daylight saving handled automatically: European, US and Canadian, Australian, New Zealand, Chilean and Egyptian rules, and no change where a country has none (Japan, Brazil, Mexico and others).
- A country can span several zones (US, Canada, Brazil, Mexico, Russia, Australia, Indonesia, Chile, Spain, Portugal). The **state or province** set on the console settles it where it can: California is Pacific, Queensland is Brisbane time, and for Spain, Portugal, Brazil, Mexico and Chile any state outside the island or border regions is the main zone. Where it cannot (Texas, Florida and other states split by a zone line, Russia, Indonesia, or a name the app does not know), the clock screen shows the time but leaves the console clock alone until you choose. Open **Network clock** and press **X**: the first press accepts the suggested zone, more presses go through the others. The choice is saved and wins over the state.
- The console clock is set when it is off by 2 seconds or more, and again when daylight saving starts or ends, as long as the app is running. **Y** turns this off; the screen still shows the difference.
- Choices are kept in `sdmc:/3ds/HomeTidy/clock.cfg`.

What it will not do: set the clock from one server alone (two different servers must agree within a second, and two names that lead to the same address count once), accept a reply that does not echo its request, or accept a year outside 2025-2099. Plain NTP is not authenticated, so someone who controls your network can still lie to it; the checks keep mistakes and blind forgeries out, not a man in the middle. If the console clock and HomeTidy's own timer disagree (sleep mode, or you changed the time by hand), it drops the reading and asks the network again before touching anything.

With only the CIA, "background" means a thread of the app: it runs while HomeTidy is open. A CIA app is suspended when you press HOME and ends when you leave it. To keep the clock with the app closed, install the clock service below.

The exheader now asks for the `soc:U` (network), `ptm:sets` (clock) and `ps:ps` (random numbers) services, so install the new CIA over the old one.

#### Keeping the clock with the app closed (background service)

A thread of the app stops when you press HOME, put the console to sleep or leave. For the clock to keep being checked then, HomeTidy has a second program, the **clock service** (`0004013000F7D402.cxi`): a small system process, like the ones Luma3DS and Plug-n-play run. It does what the thread does (the same code), with no screen, and keeps running until you shut the console down.

Requirements: Luma3DS 12 or later, with **Enable loading external FIRMs and modules** and **Enable game patching** on (Luma's `START` menu at boot; both are `1` in `sd:/luma/config.ini`).

1. Copy `0004013000F7D402.cxi` from the release to `sd:/luma/sysmodules/`.
2. Open HomeTidy. On start it launches the service. The **Network clock** screen says "Background service on" once the service is running.
3. Optional: start it at every boot (next section).

Things to know:

- **Nothing starts at boot by itself.** Luma3DS loads the service only when something launches it: HomeTidy, or the boot launcher below. Without either, open HomeTidy once after each boot.
- While the service runs it is the only one that sets the clock; the app keeps showing the status and saving your choices (time zone, auto-set), which the service rereads every 30 seconds.
- Sleep mode pauses it, as it does every process; after waking it notices the clock moved and reads the network again before touching anything.
- Only one copy runs: a second start sees the heartbeat and leaves.
- Uninstall: turn autoboot off (below), delete `sd:/luma/sysmodules/0004013000F7D402.cxi` and reboot. The service is only loaded when something launches it, so a missing or broken file cannot stop the console from booting.

**Files on the SD card** (all under `sdmc:/3ds/HomeTidy/` unless noted):

| File | What it is |
|---|---|
| `sd:/luma/sysmodules/0004013000F7D402.cxi` | the service, as Luma loads it |
| `clock.cfg` | your choices: `zone=` and `apply=` |
| `clockd.status` | heartbeat, written every minute: `hb` (console time, ms since 1970), `state` (0 no Wi-Fi, 1 reading, 2 synced, 3 failed), `synced_utc`, `set_rc` (last failed clock set, 0 if none). The app calls the service alive when `hb` is under 150 s old. |
| `clockd.log` | what the service did: start, notification result, each NTP read, each clock set. At most 16 KB per run, started over at each launch. |
| `clockd-boot.3dsx`, `boot.log`, `hbmenu.3dsx` | the boot launcher, what it did, and your saved homebrew menu (next section) |
| `sd:/luma/dumps/arm11/crash_dump_*.dmp` | Luma's crash dumps, if the service or the launcher ever crashes |

**Reading `clockd.log`.** A healthy start, as seen on a real console (EUR, Luma 13.5):

```
main: up, notifications 00000000
start: country PT, 2 zone(s), confirmed 1, apply 1, thread ok
ntp: synced, delay 13 ms, utc 1798826766181
set: console +33224 ms off, ptm rc 00000000
set: read back right
main: stopping
```

The clock was 33 s fast, was set, and read back right; `main: stopping` is the clean stop when the console shuts down. No `set` line means the clock was already right (within 2 s). Other lines: `ntp: socInit failed <code>` (the network service refused), `ntp: no two servers agreed (...)` (no Wi-Fi, a blocked port 123, or bad replies), `set: refused` or `accepted, not seen yet` (the clock service answered but did not change it).

**If it crashes**, Luma leaves a dump and `python3 scripts/crashdump.py <dump> clockd.elf` names the process, the registers and the function and line of `pc` and `lr` (the ELF must come from the same build as the `.cxi`; it needs `arm-none-eabi-addr2line` or Docker with `devkitpro/devkitarm`).

**What has been seen on a real console** (an EUR New or Old 3DS with Luma 13.5; other setups are untested):

- The service starts when launched, finds the country, syncs NTP, sets the clock, reads it back and stops cleanly. 0.6.0 did not get that far: it asked for a linear heap the kernel refused and stopped itself at every launch (fixed in 0.6.1).
- 0.6.1's boot launcher, with autoboot on, left the console on a black screen at power on while the service was already running fine. 0.6.2's launcher lit the screen but hung on "Service: ...": it reached Luma's `hb:ldr` with `srvGetServiceHandle`, which waits for a registration that never comes, because `hb:ldr` is a kernel port (hbmenu uses `svcConnectToPort`). The same boot also showed the service was not started: a reboot 90 s after shutdown left a heartbeat that looked fresh. Both are fixed in 0.6.3 (the heartbeat must now be newer than the current boot). 0.6.7's launcher was seen working on a console (EUR, Luma 13.5, country PT): power on, `boot.log` shows `up`, `service started` and `leaving to HOME` 16 s after power on, HOME opens clean with nothing suspended and no loop, and the service syncs NTP (20 ms) in the background. Not seen yet: opening a game from HOME right after boot.

#### Starting it at every boot (optional)

No Luma3DS setting starts a custom system module by itself (Plug-n-play and HorizonM have the same limit), but Luma can autoboot a homebrew title, and that gives a hook. `clockd-boot.3dsx` is a tiny launcher: with `autoboot_mode = 3ds` Luma has HOME run `sd:/boot.3dsx` at power on (`autoboot_3ds_use_ns = 0`). The launcher starts the service, shows what it did for 4 seconds and closes, so HOME comes up clean with nothing suspended behind it. Hold **L** during those seconds to open the homebrew menu instead. Run by hand from the homebrew menu (when the console has been up for over 2 minutes) it opens the menu again, so you can test it. If it cannot open the menu it waits for **START** instead of leaving. Why closing took three tries: Luma's 3DSX loader marks every 3DSX to be chained to itself when it ends, and libctru obeys by default, so a launcher that simply ended was started again by the system, over and over (0.6.4 and 0.6.5). 0.6.6 avoided that by jumping to HOME like the HOME button does, which left the launcher suspended behind it. Since 0.6.7 it calls `aptClearChainloader()` before it returns, so the system really closes it. The 4 seconds are short on purpose, because HOME is already up when it starts the launcher (about 12 s after power on). An earlier launcher that drew nothing and left at once left one console on a black screen.

Do it in this order, so a problem shows up while you can still see it:

1. Install the service and open HomeTidy: the Network clock screen says "Background service on".
2. Copy `clockd-boot.3dsx` to `sd:/3ds/HomeTidy/` and run it once from the homebrew menu. You should see its text ("Service: already running"), then the menu again.
3. Only then, with the console's ftpd open:

```sh
./scripts/autoboot.sh on clockd-boot.3dsx     # HOMETIDY_FTP=ip:port if it is not 192.168.1.75:5000
./scripts/autoboot.sh off                     # undo
```

What `on` changes on the SD card: your current `/boot.3dsx` (the homebrew menu) is copied to `/3ds/HomeTidy/hbmenu.3dsx` (an existing copy is never overwritten), the launcher takes its place, and `autoboot_mode` becomes `3ds` in `/luma/config.ini` (original kept as `config.ini.hometidy.bak`). `off` puts the menu and the setting back. Each launch of the launcher writes `boot.log`, each line with the console uptime in seconds:

```
  9s launcher: up
  9s launcher: service started rc 00000000
 16s launcher: leaving to HOME
```

**If the console misbehaves at boot** (black screen, or stuck):

1. Hold **Select** while powering on to open Luma's boot menu, set **Hbmenu autoboot** to Off and boot.
2. If even that does not appear, power off, take the SD card out and power on without it. If HOME opens, the problem is on the card.
3. With the card in a computer: copy `3ds/HomeTidy/hbmenu.3dsx` over `boot.3dsx`, and `luma/config.ini.hometidy.bak` over `luma/config.ini` (or set `autoboot_mode = off`). Then read `3ds/HomeTidy/boot.log` and `clockd.log`.

Know the limits: this is Luma's autoboot feature and it has its own known problems (for example, [a forced shutdown with the power button can leave NS in a bad state on the next boot](https://github.com/LumaTeam/Luma3DS/issues/1882)). Shut down from the power menu, not by holding the button.

### Names

Titles are named from the HOME icon cache (`Cache.dat` and `CacheD.dat`), the same names HOME shows, including homebrew and injects. Every name seen is also kept in `sdmc:/3ds/HomeTidy/names.txt` (`<title id><TAB><name>`), which fills the gaps if part of the cache can't be read on a later run. You can edit that file to rename a title for sorting. If a title has no name from either source the sort is switched off rather than guess.

## Build

You need [devkitPro](https://devkitpro.org) with `devkitARM`, `libctru` and `citro2d`, or just Docker:

```sh
docker run --rm -v "$PWD":/work -w /work devkitpro/devkitarm make
```

That produces `hometidy.3dsx` and `hometidy.elf`. For the CIA, put `makerom` and `bannertool` on your `PATH` and run:

```sh
./scripts/build-cia.sh        # writes out/hometidy-<region>.cia for every region (or name some: EUR USA)
```

The clock service is a separate program with its own ELF and exheader (`meta/clockd.rsf`):

```sh
docker run --rm -v "$PWD":/work -w /work devkitpro/devkitarm make -f Makefile.clockd
./scripts/build-clockd.sh     # writes out/0004013000F7D402.cxi
docker run --rm -v "$PWD":/work -w /work devkitpro/devkitarm make -f Makefile.boot   # writes clockd-boot.3dsx
```

### Releasing

The CIA is built by hand, not in CI, because `makerom` and `bannertool` aren't packaged for the CI image. The version lives in one place, the `VERSION` file (`MAJOR.MINOR.MICRO`): it is shown in the app header and written into the CIA's title version, which is what FBI lists. Bump it before you build.

1. Build the ELF with the Docker command above.
2. Get `makerom` ([3DSGuy/Project_CTR](https://github.com/3DSGuy/Project_CTR), tag `makerom-v0.18.4`) and `bannertool` ([carstene1ns/3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool)) and put them on your `PATH`.
3. Run `./scripts/build-cia.sh`, then `shasum -a 256 out/hometidy-*.cia > out/SHA256SUMS.txt`.
4. Build the clock service as above and sum it too (`shasum -a 256 out/*.cia out/*.cxi > out/SHA256SUMS.txt`).
5. Upload `out/hometidy-*.cia`, `out/0004013000F7D402.cxi`, `clockd-boot.3dsx` and the sums to a GitHub release.

Tests for the portable core (sorting, layout, icons, safe writes with injected failures, NTP replies, time zones and daylight saving) run on the host with a normal C compiler:

```sh
make -C tests test
```

The time zone test compares every country and zone with the IANA database for 2026-2036 (`tests/tz_golden.h`). When a country changes its daylight saving, regenerate it with `python3 tests/gen_tz_golden.py > tests/tz_golden.h` on a machine with current tzdata, then fix `source/core/tz.c` until the test passes.

See [docs/FORMAT.md](docs/FORMAT.md) for the file layouts the code relies on.

## Limits

- The network clock changes the console's date and time. Games that use the clock (Play Coins, daily events) will see the new time. Turn auto-set off with **Y** if you want to keep a different time.
- The time zone rules are code, not a database. A country that changes its rules needs a new release.
- One CIA per region (see above). If you install the wrong region's build, the app says which one your console needs.
- The layout offsets come from HomeMenuEditor3DS and are checked by file size. I have only run this against an EUR console's files, so the other regions are untested.
- If HOME has changed its files since the app started (for example after you moved an icon without leaving the app), re-open the app before applying.
- This writes to system files. The backup and read-back checks are there for a reason, but you use it at your own risk.

## License

MIT. See [LICENSE](LICENSE).
