#include <cstdio>
#include <array>
#include "z80.h"
int main(){
 std::array<unsigned char,8192> m{}; unsigned char in=0x81,out=0; unsigned short last=0;
 Z80 z; z.setMemoryCallbacks([&](uint16_t a){return m[a&0x1fff];},[&](uint16_t a,uint8_t v){m[a&0x1fff]=v;});
 z.setIOCallbacks([&](uint16_t p){last=p;return in;},[&](uint16_t p,uint8_t v){last=p;out=v;});
 z.reset();z.setReset(false);z.setBC(0x1234);z.setHL(0x0100);m[0]=0xED;m[1]=0xA2;
 if(z.run(16)!=16||m[0x100]!=in||z.bc()!=0x1134||z.hl()!=0x0101||last!=0x1134)return 1;
 z.reset();z.setReset(false);z.setBC(0x1200);z.setHL(0x0100);m[0]=0xED;m[1]=0xB2;m[0x100]=0x55;
 if(z.run(21)!=21||z.bc()!=0x1100||z.pc()!=0)return 2;
 z.reset();z.setReset(false);z.setBC(0x1200);z.setHL(0x0100);m[0]=0xED;m[1]=0xA3;m[0x100]=0xA5;
 if(z.run(16)!=16||out!=0xA5||last!=0x1200||z.bc()!=0x1100||z.hl()!=0x0101)return 3;
 puts("IO_BLOCK_OK");
}
