#!/bin/sh
# Checks that a shared libeplanner exports only the public API
# (architecture, section 8.2): no symbol of an internal namespace
# (eplanner::core, eplanner::del, eplanner::epddl, ...).
# Usage: check-exports.sh path/to/libeplanner.so
set -eu
lib="$1"
leaks=$(nm -DC --defined-only "$lib" | grep -E 'eplanner::[a-z_]+::' || true)
if [ -n "$leaks" ]; then
    echo "check-exports: internal symbols exported by $lib:"
    echo "$leaks"
    exit 1
fi
echo "check-exports: ok"
