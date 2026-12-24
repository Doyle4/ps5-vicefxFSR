#!/bin/bash
# Host test of moving a player's VI-Patch file to another game build (native/one/vp_translate.h) and of the tool that
# makes its table (native/tools/vipatch_recipe.py). The two files here are made up. Needs gcc or clang, python3.
#   bash native/one/tests/run_vp_translate_test.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC=${CC:-cc}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
one() { # version, First's value, its second address, Second's value, Long's value
  printf '  <Metadata Title="Game" Name="First" Note="n &lt; 1" Author="me" AppVer="%s" AppElf="eboot.bin">\n    <PatchList>\n' "$1"
  printf '      <Line Type="bytes" Address="0x00500000" Value="%s" />\n      <Line Type="bytes" Address="%s" Value="9090" />\n' "$2" "$3"
  printf '    </PatchList>\n  </Metadata>\n  <Metadata Name="Second" AppVer="%s" Note="n &lt; 1" Author="me"><PatchList>' "$1"
  printf '<Line Type="bytes" Address="0x00600000" Value="%s"/></PatchList></Metadata>\n' "$4"
  printf '  <Metadata Name="Long" Note="n &lt; 1" Author="me" AppVer="%s"><PatchList>' "$1"
  printf '<Line Type="bytes" Address="0x00700000" Value="%s"/></PatchList></Metadata>\n' "$5"
}
long() { printf '%0600d' 0 | tr 0 "$1"; }
file() { printf '<?xml version="1.0"?>\n<Patch>\n  <TitleID>\n    <ID>PPSA38500</ID>\n  </TitleID>\n'; cat; printf '</Patch>\n'; }
{ one 01.002.001 488b0511223344 0x00500100 e95f7219039090aabb "$(long 1)"
  printf '  <!-- a word -->\n  <Metadata Name="Not known" AppVer="01.002.001"><PatchList>'
  printf '<Line Type="bytes" Address="0x00800000" Value="cc"/></PatchList></Metadata>\n'; } | file > "$B/in.xml"
{ one 01.003.001 488b0555667788 0x00400200 e911223344909090 "$(long 2)aabbccdd"; } | file > "$B/out.xml"
python3 "$HERE/../../tools/vipatch_recipe.py" "$B/in.xml" "$B/out.xml" "$B/table.h"
"$CC" -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -fsanitize=address,undefined \
  -DVT_HAVE_0103=1 -DVT_TABLE="\"$B/table.h\"" -o "$B/t" "$HERE/vp_translate_test.c"
"$B/t" "$B/in.xml" "$B/out.xml"
# without a table (a public tree) nothing is moved and nothing warns
printf '#include <strings.h>\n#include "xml_patches.h"\n#include "vp_translate.h"\nint main(void){size_t n;int m;return vt_file("<Metadata",9,"01.003.001",0,&n,&m)!=0;}\n' > "$B/n.c"
"$CC" -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -DVT_HAVE_0103=0 -I"$HERE/.." -o "$B/n" "$B/n.c"
"$B/n"
