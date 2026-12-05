#!/bin/sh
# Checks that every tracked file uses only characters typed on a keyboard:
# ASCII plus lower-case French accented letters. No emoji, arrows,
# typographic quotes or dashes, ligatures or capital accented letters.
#
# Third-party data kept byte for byte (examples/e-ipc26) is exempt.
# Usage: scripts/check-characters.sh   (from anywhere in the repository)
set -eu
cd "$(git rev-parse --show-toplevel)"
export LC_ALL=C.UTF-8

bad=$(git ls-files -z -- . ':!examples/e-ipc26' ':!LICENSE' \
      | xargs -0 grep -nP '[^\x00-\x7F\x{e0}\x{e2}\x{e7}\x{e8}\x{e9}\x{ea}\x{eb}\x{ee}\x{ef}\x{f4}\x{f9}\x{fb}\x{fc}]' \
      || true)
if [ -n "$bad" ]; then
    echo "Characters that cannot be typed on a keyboard:" >&2
    echo "$bad" >&2
    exit 1
fi
echo "check-characters: ok"
