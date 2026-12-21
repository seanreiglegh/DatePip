#!/bin/sh
# =============================================================================
#  DatePip website — build.sh
#  Revision: 1.0
#  Copyright (C) 2026 Sean Reigle
#  SPDX-License-Identifier: GPL-3.0-or-later
#
#  Copies the current firmware, case files and manual from the repository into
#  the site so the downloads and the browser flasher always match the code.
#
#  Cloudflare Pages:  build command  "sh site/build.sh"
#                     output folder  "site"
#  Direct upload:     run it once, then upload the "site" folder.
#
#  Revision history (most recent first)
#    1.0  2026-12-20  Initial version.
# =============================================================================
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)

fnk=$(ls "$root"/firmware/datepip-fnk0104b-*.factory.bin | sort | tail -n 1)
cyd=$(ls "$root"/firmware/datepip-cyd-*.factory.bin | sort | tail -n 1)
ver=$(basename "$fnk" | sed -E 's/datepip-fnk0104b-(.*)\.factory\.bin/\1/')

rm -f "$here"/dl/*.bin "$here"/dl/*.stl "$here"/firmware/*.bin
cp "$fnk" "$cyd" "$here/dl/"
cp "$fnk" "$here/firmware/datepip-fnk0104b.bin"
cp "$cyd" "$here/firmware/datepip-cyd.bin"
cp "$root"/case/datepip_*.stl "$here/dl/"
cp "$root/DatePip User Manual.html" "$here/manual/index.html"

cat > "$here/firmware/manifest.json" <<EOF
{
  "name": "DatePip",
  "version": "$ver",
  "new_install_prompt_erase": true,
  "builds": [
    { "chipFamily": "ESP32-S3", "parts": [ { "path": "datepip-fnk0104b.bin", "offset": 0 } ] },
    { "chipFamily": "ESP32",    "parts": [ { "path": "datepip-cyd.bin",      "offset": 0 } ] }
  ]
}
EOF

# Version and file names on the home page
sed -i -E "s/data-fw-version>[^<]*</data-fw-version>$ver</g; s/datepip-(fnk0104b|cyd)-[0-9.]+\.factory\.bin/datepip-\1-$ver.factory.bin/g" "$here/index.html"
echo "DatePip site built for firmware $ver"
