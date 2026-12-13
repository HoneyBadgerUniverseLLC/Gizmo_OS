#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh sdk/build-example.sh
for app in catalog hex nim notes forth editor pedit ttt frog rule90 paint tally bytevm netctl httpget httpsget gfxdemo gfxcheck netpref sound hwsmoke lifecheck hblink; do
    sh sdk/build-app.sh "apps/native/$app.s" "$app" 0.1.0
done
sh sdk/build-app.sh apps/native/tessera.s tessera 0.2.0
sh sdk/build-app.sh apps/native/tessera-gfx.s tessera-gfx 0.4.0
