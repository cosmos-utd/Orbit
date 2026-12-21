#!/bin/sh
# Copyright 2026 The Orbit Authors
# SPDX-License-Identifier: BSD-3-Clause
#
# Build and run Orbit's Chromium-independent unit tests without a Chromium
# checkout. Inside a Chromium build these run as part of orbit_unittests.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
# Includes are written relative to Chromium's src/, where this repo is "orbit".
# (-Wno-nonportable-include-path: a checkout named "Orbit" on a case-insensitive
# disk resolves through the lowercase symlink; Chromium builds are unaffected.)
mkdir -p "$WORK/inc"
ln -s "$ROOT" "$WORK/inc/orbit"
# SANITIZE=address,undefined adds ASan (its runtime aborts at startup with
# Apple clang 16 on macOS 26, so it is off by default; CI on Linux enables it).
CXX=${CXX:-c++}
$CXX -std=c++20 -Wall -Wextra -Werror -Wno-unused-function -Wno-nonportable-include-path \
  -fsanitize=${SANITIZE:-undefined} -fno-sanitize-recover=all -g \
  -DORBIT_STANDALONE_TEST -I "$WORK/inc" \
  "$WORK/inc/orbit/browser/workspace/workspace_model.cc" \
  "$WORK/inc/orbit/browser/workspace/workspace_model_unittest.cc" \
  -o "$WORK/orbit_model_tests"
"$WORK/orbit_model_tests"
