#include <cstdio>
#include <array>
#include "z80.h"
int main(){std::array<uint8_t,8192> m{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return m[a&8191];},[&](uint16_t a,uint8_t v){m[a&8191]=v;});
z.reset();z.setReset(false);m[0]=0xDD;m[1]=0xFD;m[2]=0x21;m[3]=0x34;m[4]=0x12;if(z.run(18)!=18||z.iy()!=0x1234||z.ix()!=0||z.getR()!=3)return 1;
z.reset();z.setReset(false);m.fill(0);m[0]=0xDD;m[1]=0xCB;m[2]=1;m[3]=0x06;z.setIX(0x1000);m[0x1001]=0x81;if(z.run(23)!=23||m[0x1001]!=0x03||z.getR()!=3)return 2;
puts("PREFIX_REFRESH_OK");}
