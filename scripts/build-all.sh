#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Everything after setup-devkitpro.sh, in order. TARGET=switch1 builds the original Switch version.
set -e
D=$(dirname "$0")
bash "$D/fetch-sources.sh"
bash "$D/build-host-tools.sh"
bash "$D/build-openal.sh"
bash "$D/build.sh" "$@"
