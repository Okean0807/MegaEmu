#include <cstdio>
#include <array>
#include "z80.h"
int main(){std::array<unsigned char,8192> mem{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return mem[a&0x1fff];},[&](uint16_t a,uint8_t v){mem[a&0x1fff]=v;});
auto init=[&](){mem.fill(0);z.reset();z.setReset(false);};
init(); z.setIX(0x1000); mem[0]=0xDD;mem[1]=0x36;mem[2]=0xFE;mem[3]=0xA5;if(z.run(19)!=19||mem[0x0FFE]!=0xA5)return 1;
init();z.setIX(0x1000);mem[0]=0xDD;mem[1]=0x7E;mem[2]=0xFE;mem[0x0FFE]=0x5A;if(z.run(19)!=19||z.a()!=0x5A)return 2;
init();z.setIX(0x1000);z.setA(0x11);mem[0]=0xDD;mem[1]=0x77;mem[2]=0x02;if(z.run(19)!=19||mem[0x1002]!=0x11)return 3;
init();z.setIX(0x1234);mem[0]=0xDD;mem[1]=0xE9;if(z.run(8)!=8||z.pc()!=0x1234)return 4;
init();z.setIX(0x1234);mem[0]=0xDD;mem[1]=0x09;z.setBC(0x0102);z.setF(0xFF);if(z.run(15)!=15||z.ix()!=0x1336)return 5;
init();z.setIX(0x1100);mem[0]=0xDD;mem[1]=0xCB;mem[2]=0x01;mem[3]=0x00;mem[0x1101]=0x81;unsigned rr=z.run(23); if(rr!=23||mem[0x1101]!=0x03||z.bc()!=0x0300){printf("run=%u r=%u mem=%02X bc=%04X f=%02X pc=%04X\n",z.lastInstructionCycles(),z.lastInstructionCycles(),mem[0x1101],z.bc(),z.f(),z.pc());return 6;}
puts("INDEXED_OK");}
