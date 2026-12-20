#!/usr/bin/env python3
"""Rewrite an APK, adding native libraries and assets.

    python tools/pack_apk.py in.apk out.apk 'entry=path' ...

The aapt2-produced entries (AndroidManifest.xml, resources.arsc) are copied
byte-for-byte with their original compression, because the platform memory-maps
resources.arsc and will refuse an APK whose copy differs. Extra entries are
added: .so files stored (uncompressed, so the loader can mmap them straight out
of the APK) and everything else deflated. zipalign has to run afterwards to put
the stored .so files on a page boundary.
"""
import sys
import zipfile


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    src, dst = sys.argv[1], sys.argv[2]
    with zipfile.ZipFile(src) as zin, zipfile.ZipFile(dst, "w") as zout:
        for item in zin.infolist():
            info = zipfile.ZipInfo(item.filename, date_time=item.date_time)
            info.compress_type = item.compress_type
            info.external_attr = item.external_attr
            info.create_system = item.create_system
            zout.writestr(info, zin.read(item.filename))
        for spec in sys.argv[3:]:
            name, path = spec.split("=", 1)
            info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_STORED if name.endswith(".so") \
                else zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            with open(path, "rb") as handle:
                zout.writestr(info, handle.read())
    return 0


if __name__ == "__main__":
    sys.exit(main())
