#include <cstdio>
#include <array>
#include "z80.h"
int main(){std::array<uint8_t,8192> m{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return m[a&8191];},[&](uint16_t a,uint8_t v){m[a&8191]=v;});int ok=0;for(int op=0;op<256;op++){z.reset();z.setReset(false);m.fill(0);m[0]=uint8_t(op);m[1]=0;m[2]=0;z.setSP(0x1000);z.setHL(0x0100);z.setBC(0x0200);z.setDE(0x0300);z.setIX(0x0400);z.setIY(0x0500);z.setF(0);z.setA(0x55);uint32_t c=z.run(64);if(c==0){printf("NOEXEC %02X\n",op);return 1;}ok++;}printf("PRIMARY_256_SMOKE_OK %d\n",ok);}
