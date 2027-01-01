#!/bin/sh
# Start the HomeTidy clock service on every boot: turn Luma3DS's autoboot on or off, over the console's FTP server.
#
#   ./scripts/autoboot.sh on  [clockd-boot.3dsx]   # needs the 3DSX from the release or `make -f Makefile.boot`
#   ./scripts/autoboot.sh off
#
# on:  keeps your current /boot.3dsx (the homebrew menu) as /3ds/HomeTidy/hbmenu.3dsx, puts the launcher in its
#      place, and sets autoboot_mode = 3ds in /luma/config.ini (the old file is kept as config.ini.hometidy.bak).
# off: sets autoboot_mode = off and puts your homebrew menu back.
# The FTP server is HOMETIDY_FTP (default 192.168.1.75:5000): open ftpd on the console first.
set -eu

ftp=${HOMETIDY_FTP:-192.168.1.75:5000}
url="ftp://$ftp"
mode=${1:-}
launcher=${2:-clockd-boot.3dsx}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

get() { curl -fsS --max-time 60 "$url$1" -o "$2"; }
put() { curl -fsS --max-time 120 -T "$1" "$url$2"; }
exists() { curl -fsS --max-time 20 -I "$url$1" >/dev/null 2>&1; }
setmode() { # rewrite autoboot_mode in /luma/config.ini
	get /luma/config.ini "$tmp/config.ini"
	grep -q '^autoboot_mode = ' "$tmp/config.ini" || { echo "no autoboot_mode line in /luma/config.ini, left alone" >&2; exit 1; }
	exists /luma/config.ini.hometidy.bak || put "$tmp/config.ini" /luma/config.ini.hometidy.bak
	sed "s/^autoboot_mode = .*/autoboot_mode = $1/" "$tmp/config.ini" > "$tmp/config.new"
	put "$tmp/config.new" /luma/config.ini
}

case "$mode" in
on)
	[ -f "$launcher" ] || { echo "$launcher not found" >&2; exit 1; }
	exists /luma/sysmodules/0004013000F7D402.cxi || { echo "install /luma/sysmodules/0004013000F7D402.cxi first" >&2; exit 1; }
	exists /boot.3dsx || { echo "no /boot.3dsx on the SD card" >&2; exit 1; }
	if ! exists /3ds/HomeTidy/hbmenu.3dsx; then # never overwrite the saved menu with the launcher
		get /boot.3dsx "$tmp/boot.3dsx"
		put "$tmp/boot.3dsx" /3ds/HomeTidy/hbmenu.3dsx
	fi
	put "$launcher" /boot.3dsx
	setmode 3ds
	echo "autoboot on: the service starts at every boot. Undo with: $0 off"
	;;
off)
	setmode off
	if exists /3ds/HomeTidy/hbmenu.3dsx; then
		get /3ds/HomeTidy/hbmenu.3dsx "$tmp/hbmenu.3dsx"
		put "$tmp/hbmenu.3dsx" /boot.3dsx
	fi
	echo "autoboot off, homebrew menu restored"
	;;
*)
	echo "usage: $0 on [clockd-boot.3dsx] | off" >&2
	exit 2
	;;
esac
