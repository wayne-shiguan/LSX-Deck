#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
command -v uv >/dev/null || { echo "Install uv first. See README." >&2; exit 1; }
test "$(uname -s)" = Darwin && test "$(uname -m)" = arm64 || { echo "Requires an Apple Silicon Mac." >&2; exit 1; }
mkdir -p build
if ! test -x build/airenv/bin/python; then
    uv venv --managed-python --no-project --python 3.12 build/airenv
fi
PY=build/airenv/bin/python
"$PY" -I -B -c 'import sys; assert sys.version_info[:2] == (3,12), "Use a uv-managed Python 3.12"'
uv pip install --python "$PY" -r requirements-lock.txt
"$PY" -I -B tools/distribute.py
printf 'Configure your speaker with  build/airenv/bin/python -I -B tools/configure.py\n'
