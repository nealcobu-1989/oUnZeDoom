#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Links through a response file: Windows rejects command lines this long.
cmd="$1"; shift
rsp=$(mktemp /tmp/uzlink.XXXXXX)
conv() {
  local a="$1"
  case "$a" in
    /*) cygpath -m "$a" ;;
    -L/*) echo "-L$(cygpath -m "${a#-L}")" ;;
    -I/*) echo "-I$(cygpath -m "${a#-I}")" ;;
    -specs=/*) echo "-specs=$(cygpath -m "${a#-specs=}")" ;;
    *) echo "$a" ;;
  esac
}
for a in "$@"; do
  c=$(conv "$a")
  c=${c//\\/\\\\}; c=${c//\"/\\\"}
  printf '"%s"\n' "$c"
done > "$rsp"
"$cmd" @"$(cygpath -m "$rsp")"; rc=$?
rm -f "$rsp"
exit $rc
