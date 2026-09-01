#include <cstdio>
#include <array>
#include "z80.h"
int main(){std::array<uint8_t,8192> m{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return m[a&0x1fff];},[&](uint16_t a,uint8_t v){m[a&0x1fff]=v;});z.reset();z.setReset(false);m[0]=0x3C;m[1]=0xC3;m[2]=0;m[3]=0;z.setA(0);for(int i=0;i<50000;i++){if(z.run(4)!=4)return 1;if(z.run(10)!=10)return 2;}if(z.a()!=uint8_t(50000&255)||z.totalCycles()!=700000)return 3;puts("100000_INSTRUCTIONS_OK");}
