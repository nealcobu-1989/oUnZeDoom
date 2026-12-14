#!/bin/bash
# Host test of ounze-isolate.py and the dlopen shim (Linux, gcc): two C modules and two C++ modules with clashing
# names, linked into one program. Usage: tools/test-isolate.sh   (prints ALL OK)
set -e
HERE=$(cd "$(dirname "$0")" && pwd); LIB=$HERE/..; T=$(mktemp -d)
cd "$T"
for v in 1 2; do
  gcc -c -O1 -fno-common -DVARIANT=$v "$HERE/isolate-test/mod_c.c" -o c$v.o; ar rc libc$v.a c$v.o
  g++ -c -O0 -DVARIANT=$v "$HERE/isolate-test/mod_cpp.cpp" -o p$v.o; ar rc libp$v.a p$v.o
done
python3 -I "$HERE/ounze-isolate.py" --name baseq2/game --out game.o --table game_t.c --export GetValue --export GetName --resettable libc1.a
python3 -I "$HERE/ounze-isolate.py" --name xatrix/game --out xatrix.o --table xatrix_t.c --export GetValue --export GetName --resettable libc2.a
python3 -I "$HERE/ounze-isolate.py" --name hl --out hl.o --table hl_t.c --export-unmangled libp1.a
python3 -I "$HERE/ounze-isolate.py" --name opfor --out opfor.o --table opfor_t.c --export-unmangled libp2.a
gcc -O1 -I"$LIB/include" -DOUNZE_DL_HOST_TEST -c "$LIB/src/dl.c" -o dl.o
for t in game xatrix hl opfor; do gcc -O1 -I"$LIB/include" -c ${t}_t.c -o ${t}_t.o; done
gcc -O1 -I"$LIB/include" -c "$HERE/isolate-test/main.c" -o main.o
g++ -o test main.o dl.o game.o game_t.o xatrix.o xatrix_t.o hl.o hl_t.o opfor.o opfor_t.o
./test
