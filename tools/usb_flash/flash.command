#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")"
if ! command -v python3 >/dev/null 2>&1; then
  echo '请先安装带 venv 的 Python 3.9 或更新版本，然后重新打开终端。' >&2
  exit 1
fi
exec python3 -I flash.py "$@"
