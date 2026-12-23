#!/bin/sh
# Compatibility entry point for older SDK build instructions.
set -eu
case "${1:-}" in
    '') exec make manager ;;
    --probe) exec make manager probe ;;
    *) echo "Use make manager or make probe." >&2; exit 2 ;;
esac
