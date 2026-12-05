#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh sdk/build-app.sh sdk/examples/hello.s hello 0.1.0
