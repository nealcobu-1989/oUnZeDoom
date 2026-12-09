#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads the pinned UZDoom commit and OpenAL Soft release into work/.
set -e
source "$(dirname "$0")/common.sh"

if [ ! -d "$SRC/.git" ]; then
  echo "== UZDoom $UZDOOM_COMMIT"
  git init -q "$SRC"
  git -C "$SRC" remote add origin "$UZDOOM_URL"
  git -C "$SRC" fetch -q --depth 1 origin "$UZDOOM_COMMIT"
  git -C "$SRC" -c advice.detachedHead=false checkout -q FETCH_HEAD
fi
[ "$(git -C "$SRC" rev-parse HEAD)" = "$UZDOOM_COMMIT" ] || { echo "work/uzdoom is not at $UZDOOM_COMMIT"; exit 1; }

if [ ! -d "$OPENAL_SRC" ]; then
  echo "== OpenAL Soft $OPENAL_TAG"
  git clone -q --depth 1 --branch "$OPENAL_TAG" "$OPENAL_URL" "$OPENAL_SRC"
fi
echo "Sources ready in $WORK"
