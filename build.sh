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
uv pip install --python "$PY" -r requirements-lock.txt
out=$(mktemp -d "$PWD/build/output.XXXXXX")
"$PY" -I -B tools/package.py "$out"
"$PY" -I -B tools/monitorbuild.py "$out"
for app in "LSX Deck" "LSX Monitor"; do
    codesign --verify --deep --strict "$out/$app.app"
done
printf '\nBuilt LSX Deck and LSX Monitor in %s\n' "$out"
printf 'Configure your speaker with  build/airenv/bin/python -I -B tools/configure.py\n'
