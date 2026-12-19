// SPDX-License-Identifier: MIT
#include <new>
#include <cstdio>
#include <cstdlib>
#include "Kyoto/Animation/TSegIdMap.hpp"
static void Check(bool ok,const char* what) {
  if(!ok){std::fprintf(stderr,"segment map: %s\n",what);std::abort();}
}
int main() {
  TSegIdMap<unsigned char> map(static_cast<uchar>(2));
  map.insert(CSegId(0),11);map.insert(CSegId(4),22);
  Check(map.ContainsDataFor(CSegId(0)),"root remains present");
  Check(map.ContainsDataFor(CSegId(4)),"sparse bone remains present");
  Check(map[CSegId(4)]==22,"bone mapping remains intact");
  Check(!map.ContainsDataFor(CSegId(3)),"unmapped bone absent");
  Check(!map.ContainsDataFor(CSegId::Null()),"null bone absent");
  Check(!map.ContainsDataFor(CSegId::Character()),"character sentinel absent");
  Check(!map.ContainsDataFor(CSegId(100)),"first index past table absent");
  Check(!map.ContainsDataFor(CSegId::Invalid()),"failed name lookup safely absent");
}
