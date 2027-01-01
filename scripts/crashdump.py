#!/usr/bin/env python3
"""Read a Luma3DS ARM11 crash dump (sd:/luma/dumps/arm11/crash_dump_*.dmp).

    scripts/crashdump.py DUMP [ELF]

Prints the process, the registers and, with the ELF the process was built from (clockd.elf for the
clock service), the function and source line of pc and lr. Needs arm-none-eabi-addr2line on PATH,
or docker with the devkitpro/devkitarm image.
"""
import os
import shutil
import struct
import subprocess
import sys

MAGIC = (0xDEADC0DE, 0xDEADCAFE)
HEADER = "<IIHHHHIIIIII"  # magic x2, version, processor, core, type, sizes
TYPES = {0: "FIQ", 1: "undefined instruction", 2: "prefetch abort", 3: "data abort"}


def symbolize(elf, addrs):
    """Return one 'function file:line' string per address, or None when no tool is available."""
    if not elf:
        return None
    tool = shutil.which("arm-none-eabi-addr2line")
    if tool:
        cmd = [tool, "-f", "-C", "-e", elf]
    elif shutil.which("docker"):
        d = os.path.dirname(os.path.abspath(elf))
        cmd = ["docker", "run", "--rm", "-v", d + ":/w", "-w", "/w", "devkitpro/devkitarm",
               "/opt/devkitpro/devkitARM/bin/arm-none-eabi-addr2line", "-f", "-C", "-e", os.path.basename(elf)]
    else:
        return None
    out = subprocess.run(cmd + ["0x%x" % a for a in addrs], capture_output=True, text=True, check=True).stdout.split("\n")
    return ["%s %s" % (out[2 * i], out[2 * i + 1]) for i in range(len(addrs))]


def parse(data):
    """Split a dump into its fields. Raises ValueError when it is not a Luma ARM11 dump."""
    fields = struct.unpack_from(HEADER, data, 0)
    if fields[:2] != MAGIC:
        raise ValueError("not a Luma crash dump (bad magic)")
    _, _, major, minor, proc, core, typ, total, _regsz, codesz, stacksz, addsz = fields
    regs = struct.unpack_from("<17I", data, struct.calcsize(HEADER))  # r0-r12, sp, lr, pc, cpsr
    extra = data[total - addsz:total]
    name = extra[:8].split(b"\0")[0].decode("ascii", "replace")
    title = struct.unpack_from("<Q", extra, 8)[0] if addsz >= 16 else 0
    return {"version": (major, minor), "processor": proc, "core": core, "type": typ, "total": total,
            "regs": regs, "name": name, "title": title, "stack_bytes": stacksz, "code_bytes": codesz}


def main(argv):
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    try:
        d = parse(open(argv[1], "rb").read())
    except (OSError, ValueError, struct.error) as e:
        print("%s: %s" % (argv[1], e), file=sys.stderr)
        return 1
    r = d["regs"]
    print("process : %s (title %016x), ARM%d core %d" % (d["name"], d["title"], d["processor"], d["core"]))
    print("type    : %d (%s)" % (d["type"], TYPES.get(d["type"], "unknown")))
    for i in range(0, 13, 4):
        print("  " + "  ".join("r%-2d %08x" % (j, r[j]) for j in range(i, min(i + 4, 13))))
    print("  sp  %08x  lr  %08x  pc  %08x  cpsr %08x" % (r[13], r[14], r[15], r[16]))
    sym = symbolize(argv[2] if len(argv) == 3 else None, [r[15], r[14]])
    if sym:
        print("pc      : %s" % sym[0])
        print("lr      : %s" % sym[1])
        if sym[0].startswith("svcBreak"):
            print("svcBreak: the process aborted itself; the reason is in the caller (lr)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
