#!/usr/bin/env python3
r"""Check "Project Simulation.dev" against the rest of the Windows build recipe.

Dev-C++ 5.11 lives at F:\Dev-Cpp with TDM-GCC 10.3.0, so the file can be built
by the IDE itself; the field meanings below are the ones it demonstrated when it
regenerated Makefile.win for this project.  This script checks that the declared
content stays self-consistent and consistent with Makefile.win and
Project_Simulation_private.h, and --build replays it into a working exe.

  python tools/check_dev_project.py          # static checks only
  python tools/check_dev_project.py --build  # plus replay: compile + link + size

Static checks (each one is a defect that has actually been in the file):

  * [Project] Libs= is the "directories when searching for libraries" box, so
    every entry comes out as -L"<entry>"; import libraries belong in Linker=,
    the "commands when linking" box, and Linker= must hold no object files -
    the units already contribute theirs, and the same .o twice is a hard
    "multiple definition" from ld.
  * Project_Simulation_private.rc may only be named by PrivateResource=.  As a
    unit too, the IDE makes the script #include itself and windres stops.
  * ObjectOutput=. means every object is flat in the project directory, so each
    BuildCmd must write <base>.o there - not beside its source.
  * [VersionInfo] must equal the VER_* defines in Project_Simulation_private.h.
    Dev-C++ regenerates private.h and the .rc from its own copy of the version,
    so a stale block silently resets the stamp tools/bump_build.py owns.
  * every unit must name a file that exists, and the derived link list must be
    exactly the set of BuildCmd outputs.
  * the C++ units must be the same set Makefile.win links.
"""
import io
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEV = os.environ.get("DEV_PROJECT") or os.path.join(ROOT, "Project Simulation.dev")
HDR = os.path.join(ROOT, "Project_Simulation_private.h")
MKA = os.path.join(ROOT, "Makefile.win")
GXX = os.environ.get("CXX", r"D:\MinGW64\bin\g++.exe")
WINDRES = os.environ.get("WINDRES", r"D:\MinGW64\bin\windres.exe")


def parse(path):
    """INI sections of a .dev file; section names carry digits ([Unit12])."""
    sections, key = {}, None
    text = io.open(path, "rb").read().decode("utf-8").replace("\r\n", "\n")
    for line in text.split("\n"):
        line = line.rstrip()
        m = re.match(r"^\[([A-Za-z]+[0-9]*)\]$", line)
        if m:
            key = m.group(1)
            sections[key] = {}
        elif key and "=" in line:
            k, v = line.split("=", 1)
            sections[key][k] = v
    return sections


def repo_path(rel):
    return os.path.join(ROOT, *rel.replace("\\", "/").split("/"))


def static_checks():
    problems = []
    add = problems.append
    sec = parse(DEV)
    if "Project" not in sec:
        return ["%s: no [Project] section" % DEV], None
    proj = sec["Project"]
    names = sorted((k for k in sec if k.startswith("Unit")), key=lambda k: int(k[4:]))
    units = [sec[k] for k in names]

    if len(units) != int(proj.get("UnitCount", -1)):
        add("UnitCount=%s but %d [UnitN] sections" % (proj.get("UnitCount"), len(units)))

    linkbox = proj["Linker"].replace("_@@_", " ").split()
    objects = [t for t in linkbox if t.endswith((".o", ".res"))]
    if objects:
        add("[Project] Linker= holds %s: Dev-C++ already links one object per unit "
            "with Link=1, so these appear a second time and ld stops with "
            "'multiple definition'" % " ".join(objects))

    rc_units = [u.get("FileName", "") for u in units
                if u.get("FileName", "").lower().endswith(".rc")]
    if rc_units:
        add("%s is listed as a unit *and* as PrivateResource=, so Dev-C++ writes "
            "`#include \"%s\"` into that very script: a recursive include, and "
            "windres fails (TODO 11/9-13 item 51). PrivateResource= alone compiles "
            "it." % (rc_units[0], rc_units[0]))

    objdir = (proj.get("ObjectOutput") or ".").rstrip("\\/") or "."
    if objdir != ".":
        add("ObjectOutput=%r: this script only replays the flat project-directory layout" % objdir)
    if proj.get("ExeOutput") != ".":
        add("ExeOutput=%r: expected '.' so the exe lands next to the objects" % proj["ExeOutput"])
    if proj.get("OverrideOutput") != "1" or not proj.get("OverrideOutputName"):
        add("the exe name is not overridden; Dev-C++ would build 'Project Simulation.exe'")

    # What each box means was read off the makefile Dev-C++ generated for this
    # project on 2026-11-09: LIBS = -static-libgcc -L"-lole32" ... and
    # CXXFLAGS = $(CXXINCS) -Wall -Wextra <CppCompiler=...>.
    flags = proj.get("CppCompiler", "").replace("_@@_", " ").split()
    for need in ("-std=c++20", "-Iinclude", "-I."):
        if need not in flags:
            add("CppCompiler= is missing %s (got: %s)" % (need, " ".join(flags)))
    for dup in ("-Wall", "-Wextra"):
        if dup in flags:
            add("CppCompiler= repeats %s; the IDE already injects it from "
                "CompilerSettings, so the makefile ends up with it twice" % dup)

    libdirs = [x for x in proj.get("Libs", "").split(";") if x]
    bad = [x for x in libdirs if x.startswith("-")]
    if bad:
        add("Libs= is the 'directories when searching for libraries' box: Dev-C++ "
            "wraps every entry as -L\"<entry>\", so %s never reach the linker as "
            "libraries and the link fails with undefined references. Move them to "
            "Linker=." % " ".join(bad))
    for need in ("-ld3d11", "-ldxgi", "-ld3dcompiler_47", "-lole32", "-ldwmapi",
                 "-lwindowscodecs", "-luser32", "-lgdi32", "-limm32", "-lwinmm",
                 "-lcomdlg32", "-loleaut32", "-mwindows"):
        if need not in linkbox:
            add("Linker= (commands when linking) is missing %s" % need)

    # version block vs the single source of truth
    hdr = io.open(HDR, "rb").read().decode("utf-8").replace("\r\n", "\n")
    ver = {}
    for k in ("MAJOR", "MINOR", "RELEASE", "BUILD"):
        m = re.search(r"^#define\s+VER_" + k + r"\s+(\d+)\s*$", hdr, re.M)
        if not m:
            add("%s: no #define VER_%s" % (os.path.basename(HDR), k))
            ver[k] = None
        else:
            ver[k] = m.group(1)
    vi = sec.get("VersionInfo", {})
    for k in ("Major", "Minor", "Release", "Build"):
        want = ver.get(k.upper())
        if want is not None and vi.get(k) != want:
            add("[VersionInfo] %s=%s but private.h VER_%s=%s; opening the project in "
                "Dev-C++ would restamp private.h/.rc to the wrong number"
                % (k, vi.get(k), k.upper(), want))
    dot = ".".join([ver.get("MAJOR", ""), ver.get("MINOR", ""), ver.get("RELEASE", ""),
                    ver.get("BUILD", "")])
    for k in ("FileVersion", "ProductVersion"):
        if vi.get(k) != dot:
            add("[VersionInfo] %s=%s but private.h says %s" % (k, vi.get(k), dot))
    if vi.get("SyncProduct") != "1":
        add("[VersionInfo] SyncProduct=0: ProductVersion would not follow FileVersion")
    if proj.get("IncludeVersionInfo") != "1":
        add("IncludeVersionInfo=0: the exe carries no version resource")

    # units: files exist, and the derived link list equals the BuildCmd outputs
    derived, written, cpp_units = [], [], []
    for u in units:
        src = u.get("FileName", "")
        if not src or not os.path.isfile(repo_path(src)):
            add("unit file missing from the repo: %r" % src)
            continue
        base = os.path.splitext(os.path.basename(src))[0]
        if u.get("Compile") != "1":
            continue
        ext = os.path.splitext(src)[1].lower()
        obj = base + (".res" if ext == ".rc" else ".o")
        if u.get("Link") == "1":
            derived.append(obj)
        if ext == ".cpp":
            cpp_units.append(src.replace("\\", "/"))
        cmd = u.get("BuildCmd", "")
        if u.get("OverrideBuildCmd") != "1" or not cmd:
            add("%s: OverrideBuildCmd=0 leaves the object path to Dev-C++'s own "
                "derivation, which this check cannot verify" % src)
            continue
        m = re.search(r"-o\s+(\S+)", cmd)
        if not m:
            add("%s: BuildCmd has no -o target: %s" % (src, cmd))
            continue
        out = m.group(1).replace("\\", "/")
        if out.split("/")[-1] != obj:
            add("%s: BuildCmd writes %s but the link line needs %s" % (src, out, obj))
        if objdir == ".":
            written.append(out.split("/")[-1])

    # PrivateResource= is compiled by a rule the IDE writes for itself, so its
    # .res is on the link line without belonging to any unit.
    priv_res = ""
    if proj.get("PrivateResource"):
        priv_res = os.path.splitext(os.path.basename(proj["PrivateResource"]))[0] + ".res"
        if not os.path.isfile(repo_path(proj["PrivateResource"])):
            add("PrivateResource=%s is missing from the repo" % proj["PrivateResource"])
        derived.append(priv_res)

    if sorted(derived) != sorted(written + ([priv_res] if priv_res else [])):
        add("derived link objects and BuildCmd outputs differ:\n      only derived: %s\n"
            "      only written: %s" % (sorted(set(derived) - set(written)),
                                        sorted(set(written) - set(derived))))

    # the other hand-maintained Windows recipe must link the same TUs
    if os.path.isfile(MKA):
        mk = io.open(MKA, "rb").read().decode("utf-8", "replace").replace("\r\n", "\n")

        def var(name):
            m = re.search("^" + name + r"\s*=\s*(.*)$", mk, re.M)
            return m.group(1).split() if m else []

        objs = [o for o in var("OBJ") if o != "$(RES)"] + var("RES")
        if objs:
            mk_bases = sorted(os.path.basename(o) for o in objs
                              if o.endswith((".o", ".res")))
            dev_bases = sorted(derived)
            if mk_bases != dev_bases:
                add("Makefile.win links %s but the .dev links %s" % (mk_bases, dev_bases))
    else:
        add("Makefile.win not found; cannot cross-check the Windows TU set")

    for src in cpp_units:
        if src in ("main.cpp",) or src.startswith(("imgui", "src/i18n/", "src/platform/backend_win32",
                                                  "backends/imgui_impl_")):
            continue
        add("unexpected C++ unit for the Windows target: %s" % src)

    return problems, (proj, cpp_units, derived)


def replay(parsed, workdir):
    proj, cpp_units, derived = parsed
    flags = [f for f in proj["CppCompiler"].replace("_@@_", " ").split() if f]
    # Dev-C++ emits Libs= as one -L"<entry>" per non-empty token and appends
    # Linker= to the link line verbatim, so the replay has to do both.
    libdirs = ["-L" + x for x in proj["Libs"].split(";") if x]
    linkbox = proj["Linker"].replace("_@@_", " ").split()
    if os.path.isdir(workdir):
        shutil.rmtree(workdir)
    os.makedirs(workdir)

    # copy every header the tree exposes, then the unit sources
    skip = {"android", "tools", "__pycache__", "node_modules"}
    for dirpath, dirnames, filenames in os.walk(ROOT):
        dirnames[:] = [d for d in dirnames
                       if d not in skip and not d.startswith(("build", "cmake-build", "legacy"))]
        for f in filenames:
            if f.endswith((".h", ".hpp")) and os.path.getsize(os.path.join(dirpath, f)) < 8 << 20:
                rel = os.path.relpath(os.path.join(dirpath, f), ROOT).replace("\\", "/")
                dst = os.path.join(workdir, *rel.split("/"))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copyfile(os.path.join(dirpath, f), dst)

    units = [sec for key, sec in sorted(
        ((k, v) for k, v in parse(DEV).items() if k.startswith("Unit")),
        key=lambda kv: int(kv[0][4:]))]
    failures = 0
    for u in units:
        if u.get("Compile") != "1":
            continue
        src = u["FileName"]
        rel = src.replace("\\", "/")
        dst = os.path.join(workdir, *rel.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(repo_path(src), dst)
        cmd = (u["BuildCmd"].replace("$(CPP)", GXX).replace("$(WINDRES)", WINDRES)
               .replace("$(CXXFLAGS)", " ".join(flags))).split()
        r = subprocess.run(cmd, cwd=workdir, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        print("%s %s" % ("OK  " if r.returncode == 0 else "FAIL", " ".join(cmd[1:])))
        if r.returncode:
            failures += 1
            print(r.stdout.decode("utf-8", "replace")[-2000:])

    if failures:
        print("RESULT build FAILED (%d unit(s))" % failures)
        return 1

    exe = proj["OverrideOutputName"]
    if proj.get("PrivateResource"):
        rc = proj["PrivateResource"]
        shutil.copyfile(repo_path(rc), os.path.join(workdir, rc))
        hdr = os.path.join(workdir, "Project_Simulation_private.h")
        if os.path.isfile(hdr):
            shutil.copyfile(repo_path("Project_Simulation_private.h"), hdr)
        cmd = [WINDRES, "-i", rc, "--input-format=rc", "-o", os.path.basename(rc)[:-3] + ".res",
               "-O", "coff"]
        r = subprocess.run(cmd, cwd=workdir, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        print("%s %s" % ("OK  " if r.returncode == 0 else "FAIL", " ".join(cmd)))
        if r.returncode:
            print(r.stdout.decode("utf-8", "replace")[-2000:])
            print("RESULT resource FAILED (TODO 11/9-13 item 51)")
            return 1

    link = [GXX] + derived + ["-o", exe] + libdirs + linkbox
    r = subprocess.run(link, cwd=workdir, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print("\n" + " ".join(link))
    print(r.stdout.decode("utf-8", "replace")[-3000:])
    if r.returncode:
        print("RESULT link FAILED")
        return 1
    size = os.path.getsize(os.path.join(workdir, exe))
    release = os.path.join(ROOT, exe)
    same = " same size as the repo build" if os.path.isfile(release) and \
        os.path.getsize(release) == size else ""
    print("RESULT ok: %s = %d bytes%s" % (exe, size, same))
    print("scratch tree kept at %s" % workdir)
    return 0


def main():
    problems, parsed = static_checks()
    if problems:
        for p in problems:
            print("FAIL " + p)
        print("\nRESULT %d problem(s) in Project Simulation.dev" % len(problems))
        return 1
    print("OK Project Simulation.dev is self-consistent and agrees with "
          "Makefile.win + Project_Simulation_private.h")
    if "--build" in sys.argv:
        work = os.path.join(os.environ.get("TEMP", "/tmp"), "devcheck", "tree")
        return replay(parsed, work)
    print("   (add --build to replay the compile and link in a scratch directory)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
