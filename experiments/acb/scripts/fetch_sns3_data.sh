#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA_DIR="$(cd "$SCRIPT_DIR/../ns-3/contrib/satellite" && pwd)/data"
DATA_REPOSITORY="https://github.com/sns3/sns3-data.git"
DATA_COMMIT="4200675"

if [[ -e "$DATA_DIR" ]]; then
    echo "Refusing to overwrite existing path: $DATA_DIR" >&2
    exit 1
fi

git clone "$DATA_REPOSITORY" "$DATA_DIR"
git -C "$DATA_DIR" checkout "$DATA_COMMIT"
echo "SNS3 data checked out at $DATA_DIR ($DATA_COMMIT)"

