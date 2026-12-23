#!/bin/sh
# =============================================================================
#  DatePip website — build.sh
#  Revision: 1.1
#  Copyright (C) 2026 Sean Reigle
#  SPDX-License-Identifier: GPL-3.0-or-later
#
#  Copies the current firmware, case files and manual from the repository into
#  the site so the downloads and the browser installer always match the code.
#
#  Run by "npm run build", "npm run dev", "npm run check" and "npm run deploy"
#  (see wrangler.jsonc).
#
#  Revision history (most recent first)
#    1.1  2026-12-21  FIX: the browser installer erased saved settings on every
#                     update; it now writes four pieces around them. Version
#                     read from Config.h (a file-name sort put 4.3.9 above
#                     4.3.10). Adds .update.bin downloads.
#    1.0  2026-12-20  Initial version.
# =============================================================================
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)

# The version comes from the source, so a missing image stops the build.
ver=$(sed -n 's/^#define DS_FW_VERSION "\([0-9.]*\)".*/\1/p' "$root/DatePip/Config.h")
[ -n "$ver" ] || { echo "DS_FW_VERSION not found in Config.h" >&2; exit 1; }

for b in fnk0104b cyd; do
  for k in factory update; do
    [ -f "$root/firmware/datepip-$b-$ver.$k.bin" ] ||
      { echo "Missing firmware/datepip-$b-$ver.$k.bin" >&2; exit 1; }
  done
done

rm -f "$here"/dl/*.bin "$here"/dl/*.stl "$here"/firmware/*.bin
for b in fnk0104b cyd; do
  f="$root/firmware/datepip-$b-$ver.factory.bin"
  cp "$f" "$root/firmware/datepip-$b-$ver.update.bin" "$here/dl/"
  # The factory image is blank over 0x9000-0xDFFF, where saved settings live.
  # The browser installer gets the pieces around that gap, so an update that
  # doesn't erase the device keeps Wi-Fi, printer and settings.
  dd if="$f" of="$here/firmware/datepip-$b-boot.bin"  bs=4096 skip=0  count=8 2>/dev/null
  dd if="$f" of="$here/firmware/datepip-$b-parts.bin" bs=4096 skip=8  count=1 2>/dev/null
  dd if="$f" of="$here/firmware/datepip-$b-ota.bin"   bs=4096 skip=14 count=2 2>/dev/null
  dd if="$f" of="$here/firmware/datepip-$b-app.bin"   bs=4096 skip=16         2>/dev/null
done
cp "$root"/case/datepip_*.stl "$here/dl/"
cp "$root/DatePip User Manual.html" "$here/manual/index.html"

parts() {  # flash offsets 0x0, 0x8000, 0xE000, 0x10000
  cat <<EOF
[
        { "path": "datepip-$1-boot.bin",  "offset": 0 },
        { "path": "datepip-$1-parts.bin", "offset": 32768 },
        { "path": "datepip-$1-ota.bin",   "offset": 57344 },
        { "path": "datepip-$1-app.bin",   "offset": 65536 }
      ]
EOF
}
cat > "$here/firmware/manifest.json" <<EOF
{
  "name": "DatePip",
  "version": "$ver",
  "new_install_prompt_erase": true,
  "builds": [
    { "chipFamily": "ESP32-S3", "parts": $(parts fnk0104b) },
    { "chipFamily": "ESP32", "parts": $(parts cyd) }
  ]
}
EOF

# Version and file names on the home page
sed -i -E "s/data-fw-version>[^<]*</data-fw-version>$ver</g; s/datepip-(fnk0104b|cyd)-[0-9.]+\.(factory|update)\.bin/datepip-\1-$ver.\2.bin/g" "$here/index.html"
echo "DatePip site built for firmware $ver"
