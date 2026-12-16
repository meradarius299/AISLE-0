#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ${1:-} == --batch ]]; then shift; fi
exec python3 tools/package_linux.py --compile "$@"
