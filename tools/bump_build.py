#!/usr/bin/env python3
"""Item 28: auto-increment the build number.

Project_Simulation_private.h is the single source of truth: VER_BUILD holds the
counter and VER_MAJOR/MINOR/RELEASE hold the marketing version. Every stamp in
the .h, the .rc and the [VersionInfo] block of "Project Simulation.dev" is
rewritten from those four numbers, so nothing has to be edited by hand and the
three files cannot drift apart.

  python tools/bump_build.py          # +1, rewrite all three
  python tools/bump_build.py --check  # verify every stamp agrees, write nothing

The .dev block matters because Dev-C++ regenerates private.h and the .rc from
its own copy of the version: a stale block there silently resets the counter.
The Dev-C++ headers in both files say "DO NOT EDIT"; this script is the sanctioned
editor. If the IDE regenerates them the counter restarts from whatever it wrote.
"""
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, "Project_Simulation_private.h")
RC = os.path.join(ROOT, "Project_Simulation_private.rc")
DEV = os.path.join(ROOT, "Project Simulation.dev")
hdr_name = os.path.basename(HDR)
rc_name = os.path.basename(RC)
dev_name = os.path.basename(DEV)


def read(path):
    raw = io.open(path, "rb").read().decode("utf-8")
    crlf = raw.count("\r\n") == raw.count("\n") and "\n" in raw
    return raw.replace("\r\n", "\n"), crlf


def write(path, text, crlf):
    if crlf:
        text = text.replace("\n", "\r\n")
    io.open(path, "wb").write(text.encode("utf-8"))


def stamps(hdr):
    def num(name):
        m = re.search(r"^#define\s+" + name + r"\s+(\d+)\s*$", hdr, re.M)
        if not m:
            sys.exit("FAIL %s: no #define %s" % (os.path.basename(HDR), name))
        return int(m.group(1))
    return num("VER_MAJOR"), num("VER_MINOR"), num("VER_RELEASE"), num("VER_BUILD")


def main():
    check = "--check" in sys.argv[1:]
    hdr, hdr_crlf = read(HDR)
    rc, rc_crlf = read(RC)
    dev, dev_crlf = read(DEV)
    major, minor, release, build = stamps(hdr)
    new = build if check else build + 1

    old_dot = "%d.%d.%d.%d" % (major, minor, release, build)
    new_dot = "%d.%d.%d.%d" % (major, minor, release, new)
    old_comma = "%d,%d,%d,%d" % (major, minor, release, build)
    new_comma = "%d,%d,%d,%d" % (major, minor, release, new)

    problems = []
    if hdr.count('"%s"' % old_dot) != 3:
        problems.append("%s: expected 3 dotted stamps, found %d"
                        % (os.path.basename(HDR), hdr.count('"%s"' % old_dot)))
    if rc.count('"%s"' % old_dot) != 2:
        problems.append("%s: expected 2 dotted stamps, found %d"
                        % (os.path.basename(RC), rc.count('"%s"' % old_dot)))
    for keyword in ("FILEVERSION", "PRODUCTVERSION"):
        if len(re.findall(r"^" + keyword + r"\s+" + re.escape(old_comma) + r"\s*$", rc, re.M)) != 1:
            problems.append("%s: expected one %s %s" % (rc_name, old_comma))
    for key, want in (("Major", major), ("Minor", minor), ("Release", release),
                      ("Build", str(build))):
        m = re.search(r"(?m)^%s=(\d+)$" % key, dev)
        if not m:
            problems.append("%s: no %s= in [VersionInfo]" % (dev_name, key))
        elif m.group(1) != str(want):
            problems.append("%s: %s=%s but private.h says %s" % (dev_name, key, m.group(1), want))
    # The .dev writes its version strings unquoted: FileVersion=1.2.0.1072
    for key in ("FileVersion", "ProductVersion"):
        m = re.search(r"(?m)^%s=(.*)$" % key, dev)
        if not m or m.group(1).strip() != old_dot:
            problems.append("%s: %s=%s but private.h says %s"
                            % (dev_name, key, m.group(1).strip() if m else "(absent)", old_dot))
    if problems:
        for p in problems:
            print("FAIL " + p)
        return 1
    if check:
        print("OK build %s: all 11 stamps agree" % old_dot)
        return 0

    hdr = re.sub(r"^(#define\s+VER_BUILD\s+)\d+", lambda m: m.group(1) + str(new), hdr, flags=re.M)
    hdr = hdr.replace('"%s"' % old_dot, '"%s"' % new_dot)
    rc = re.sub(r"^(FILEVERSION\s+)" + re.escape(old_comma), lambda m: m.group(1) + new_comma, rc, flags=re.M)
    rc = re.sub(r"^(PRODUCTVERSION\s+)" + re.escape(old_comma), lambda m: m.group(1) + new_comma, rc, flags=re.M)
    rc = rc.replace('"%s"' % old_dot, '"%s"' % new_dot)
    dev = re.sub(r"(?m)^Build=\d+$", "Build=%d" % new, dev)
    dev = dev.replace(old_dot, new_dot)

    write(HDR, hdr, hdr_crlf)
    write(RC, rc, rc_crlf)
    write(DEV, dev, dev_crlf)
    print("build %d -> %d (%s)" % (build, new, new_dot))
    return 0


if __name__ == "__main__":
    sys.exit(main())