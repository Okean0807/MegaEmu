#include <cstdio>
#include <array>
#include "z80.h"
int main(){std::array<uint8_t,8192> m{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return m[a&0x1fff];},[&](uint16_t a,uint8_t v){m[a&0x1fff]=v;});
z.reset();z.setReset(false);z.setSP(0x100);z.setIff1(true);z.setIff2(true);z.requestNMI();if(z.run(11)!=11||z.pc()!=0x66||z.iff1()||!z.iff2())return 1;if(m[0xfe]!=0||m[0xff]!=0)return 2;
z.reset();z.setReset(false);z.setSP(0x100);m[0]=0x00;z.requestBus(true);if(z.busGranted())return 3;if(z.run(4)!=4||!z.busGranted())return 4;z.requestBus(false);if(z.busGranted())return 5;if(z.run(4)!=4)return 6;puts("NMI_BUS_OK");}
