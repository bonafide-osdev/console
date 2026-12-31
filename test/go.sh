#!/bin/sh
# SPDX-FileCopyrightText: 2026 Scott Parlane
# SPDX-License-Identifier: GPL-3.0-only
# go.sh INCLUDE WORK [SEED [TIMES]]: build the test, and run it. It's for Linux. INCLUDE is lib's include directory, and WORK is where
# to put it all
set -eu
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$2/include/sys"
cp "$here/types.h" "$2/include/sys/"
gcc -std=gnu99 -O1 -g -Wall -Wextra -Wshadow -Wvla -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	-I"$2/include" -I"$here/.." -idirafter "$1" -o "$2/test" "$here/test.c" "$here/../vc_io.c" "$here/../size.c"
"$2/test" "${3:-1}" "${4:-500}"
