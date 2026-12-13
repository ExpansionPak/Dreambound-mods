#!/bin/sh
set -eu
cd "$(dirname "$0")"
flags="-I../sdk -std=c++20 -O2 -Wall -Wextra -Werror -shared"
${CXX:-c++} $flags ${LINUX_LDFLAGS:-} -fPIC -fvisibility=hidden -o dreamkit.so src/*.cpp
mingw=${MINGW_BIN:-$(ls -d ../../../.tools/llvm-mingw-*/bin 2>/dev/null | head -1)}
if [ -n "$mingw" ]; then
  "$mingw/x86_64-w64-mingw32-clang++" $flags -static -o dreamkit.dll src/*.cpp
fi
