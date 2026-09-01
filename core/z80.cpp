#include "z80.h"
#include <algorithm>

Z80::Z80(){
    read_=[this](uint16_t a){return ram_[a&0x1FFF];};
    write_=[this](uint16_t a,uint8_t v){ram_[a&0x1FFF]=v;};
    ioRead_=[this](uint16_t){return uint8_t(0xFF);};
    ioWrite_=[this](uint16_t,uint8_t){};
    reset();
}
void Z80::reset(){
    a_=f_=b_=c_=d_=e_=h_=l_=i_=r_=0;
    a2_=f2_=b2_=c2_=d2_=e2_=h2_=l2_=0;
    pc_=0;sp_=0xFFFF;ix_=iy_=0;
    iff1_=iff2_=false;halted_=false;nmiPending_=false;
    busRequested_=busGranted_=false;resetAsserted_=true;
    lastInstructionCycles_=0; totalCycles_=0;
    ram_.fill(0);
}
void Z80::setMemoryCallbacks(Read r,Write w){read_=std::move(r);write_=std::move(w);}
void Z80::setIOCallbacks(IORead r,IOWrite w){ioRead_=std::move(r);ioWrite_=std::move(w);}
void Z80::requestBus(bool request){busRequested_=request;if(!request)busGranted_=false;}
void Z80::setReset(bool asserted){
    if(asserted && !resetAsserted_){
        a_=f_=b_=c_=d_=e_=h_=l_=0; a2_=f2_=b2_=c2_=d2_=e2_=h2_=l2_=0;
        pc_=0; sp_=0xFFFF; ix_=iy_=0; i_=r_=0;
        iff1_=iff2_=false; halted_=false; irqPending_=false; nmiPending_=false; im_=0; eiDelay_=0;
        busGranted_=false; totalCycles_=0; lastInstructionCycles_=0;
    }
    resetAsserted_=asserted;
}
uint8_t Z80::rd(uint16_t a) const{
    if(!read_) return 0xFF;
    return read_(a);
}

void Z80::wr(uint16_t a,uint8_t v){
    if(write_) write_(a,v);
}

uint8_t Z80::fetch8(){uint16_t a=pc_++;uint8_t v=rd(a);if(fetchTrace_ && a==0){}
return v;}
uint16_t Z80::fetch16(){uint8_t lo=fetch8(),hi=fetch8();return uint16_t(lo)|(uint16_t(hi)<<8);}
uint32_t Z80::execute(uint8_t op){
    auto BC=[&](){return uint16_t(b_<<8|c_);};
    auto DE=[&](){return uint16_t(d_<<8|e_);};
    auto HL=[&](){return uint16_t(h_<<8|l_);};
    auto setBC=[&](uint16_t v){b_=uint8_t(v>>8);c_=uint8_t(v);};
    auto setDE=[&](uint16_t v){d_=uint8_t(v>>8);e_=uint8_t(v);};
    auto setHL=[&](uint16_t v){h_=uint8_t(v>>8);l_=uint8_t(v);};
    auto aluAdd=[&](uint8_t n,bool carry){
        const uint8_t cin=uint8_t(carry && ((f_&1)!=0));
        const uint16_t x=uint16_t(a_)+uint16_t(n)+cin; const uint8_t r=uint8_t(x);
        uint8_t nf=uint8_t((x&0x100)?1:0);
        if(r&0x80) nf|=0x80;
        if(r==0) nf|=0x40;
        if((((a_&0x0F)+(n&0x0F)+cin)&0x10)!=0) nf|=0x10;
        if(((~(a_^n))&(a_^r)&0x80)!=0) nf|=4;
        nf|=(r&0x28); a_=r; f_=nf; return r;
    };
    auto aluSub=[&](uint8_t n,bool carry){
        const uint8_t cin=uint8_t(carry && ((f_&1)!=0)); const int x=int(a_)-int(n)-int(cin); const uint8_t r=uint8_t(x);
        uint8_t nf=2;if(r&0x80)nf|=0x80;if(r==0)nf|=0x40;if((a_^n^r)&0x10)nf|=0x10;
        if(((a_^n)&(a_^r)&0x80)!=0) nf|=4;
        if(x<0) nf|=1;
        nf|=(r&0x28); a_=r; f_=nf; return r;
    };
    auto cp8=[&](uint8_t n){
        uint8_t old=a_;int x=int(old)-int(n);uint8_t r=uint8_t(x);
        uint8_t nf=0x02;if(r&0x80)nf|=0x80;if(!r)nf|=0x40;
        if((old^n^r)&0x10)nf|=0x10;
        if(((old^n)&(old^r)&0x80)!=0)nf|=0x04;
        if(x<0)nf|=1;
        nf|=uint8_t(n&0x28);f_=nf;
    };
    auto inc8=[&](uint8_t v){uint8_t r=uint8_t(v+1),nf=f_&1;if(r&0x80)nf|=0x80;if(r==0)nf|=0x40;if((v&15)==15)nf|=16;if(v==0x7F)nf|=4;nf|=(r&0x28);f_=nf;return r;};
    auto dec8=[&](uint8_t v){uint8_t r=uint8_t(v-1),nf=(f_&1)|2;if(r&0x80)nf|=0x80;if(r==0)nf|=0x40;if((v&15)==0)nf|=16;if(v==0x80)nf|=4;nf|=(r&0x28);f_=nf;return r;};
    auto parity=[&](uint8_t v){ v ^= uint8_t(v>>4); v ^= uint8_t(v>>2); v ^= uint8_t(v>>1); return uint8_t(((~v)&1)?0x04:0x00); };
    auto logical=[&](uint8_t v,uint8_t op){
        uint8_t nf=uint8_t((v&0x80)|(v?0:0x40)|(v&0x28)|parity(v));
        if(op==0xA0) nf|=0x10; // AND sets H
        f_=nf;
    };
    auto regRead=[&](uint8_t q)->uint8_t{switch(q&7){case 0:return b_;case 1:return c_;case 2:return d_;case 3:return e_;case 4:return h_;case 5:return l_;case 6:return rd(HL());default:return a_;}};
    auto regWrite=[&](uint8_t q,uint8_t v){switch(q&7){case 0:b_=v;break;case 1:c_=v;break;case 2:d_=v;break;case 3:e_=v;break;case 4:h_=v;break;case 5:l_=v;break;case 6:wr(HL(),v);break;default:a_=v;break;}};
    auto cond=[&](uint8_t cc)->bool{switch(cc&7){case 0:return (f_&0x40)==0;case 1:return (f_&0x40)!=0;case 2:return (f_&1)==0;case 3:return (f_&1)!=0;case 4:return (f_&4)==0;case 5:return (f_&4)!=0;case 6:return (f_&0x80)==0;default:return (f_&0x80)!=0;}};
    auto addHL=[&](uint16_t rhs){
        uint16_t lhs=HL();uint32_t x=uint32_t(lhs)+rhs;uint16_t r=uint16_t(x);
        uint8_t nf=uint8_t(f_&0xC4);
        nf|=uint8_t(r&0x28);
        if(((lhs^rhs^r)&0x1000)!=0)nf|=0x10;
        if(x&0x10000)nf|=1;
        f_=nf;setHL(r);
    };
    auto cb=[&](uint8_t q)->uint32_t{
        uint8_t group=q>>6, y=(q>>3)&7, z=q&7;
        uint8_t vals[8]={b_,c_,d_,e_,h_,l_,rd(HL()),a_};
        uint8_t v=vals[z], r=v;
        if(group==0){
            switch(y){
                case 0:r=uint8_t((v<<1)|(v>>7));break;
                case 1:r=uint8_t((v>>1)|(v<<7));break;
                case 2:r=uint8_t((v<<1)|(f_&1));break;
                case 3:r=uint8_t((v>>1)|((f_&1)<<7));break;
                case 4:r=uint8_t(v<<1);break;
                case 5:r=uint8_t((v>>1)|(v&0x80));break;
                case 6:r=uint8_t((v<<1)|1);break;
                case 7:r=uint8_t((v>>1));break;
            }
            f_=uint8_t((r&0x80)|(r?0:0x40)|(r&0x28)|parity(r)|((v&1)?1:0));
            if(z==0)b_=r;else if(z==1)c_=r;else if(z==2)d_=r;else if(z==3)e_=r;else if(z==4)h_=r;else if(z==5)l_=r;else if(z==6)wr(HL(),r);else a_=r;
            return z==6?15:8;
        }
        uint8_t mask=uint8_t(1u<<y);
        if(group==1){
            f_=uint8_t((f_&1)|0x10|((v&mask)?0:0x44)|((y==7&& (v&0x80))?0x80:0)|(v&0x28));
            return z==6?12:8;
        }
        if(group==2)r=uint8_t(v&~mask); else r=uint8_t(v|mask);
        if(z==0)b_=r;else if(z==1)c_=r;else if(z==2)d_=r;else if(z==3)e_=r;else if(z==4)h_=r;else if(z==5)l_=r;else if(z==6)wr(HL(),r);else a_=r;
        return z==6?15:8;
    };

    // Generic documented primary-opcode families not covered by the compact
    // switch below.  These are deliberately expressed by opcode fields so
    // the full 8-bit register matrix is covered rather than a handful of cases.
    if((op&0xC7)==0x04){ // INC r
        uint8_t q=(op>>3)&7;
        if(q==6){uint16_t a=HL();uint8_t v=rd(a);uint8_t r=inc8(v);wr(a,r);return 11;}
        regWrite(q,inc8(regRead(q)));return 4;
    }
    if((op&0xC7)==0x05){ // DEC r
        uint8_t q=(op>>3)&7;
        if(q==6){uint16_t a=HL();uint8_t v=rd(a);uint8_t r=dec8(v);wr(a,r);return 11;}
        regWrite(q,dec8(regRead(q)));return 4;
    }
    if((op&0xC7)==0x06){ // LD r,n
        uint8_t q=(op>>3)&7;uint8_t n=fetch8();
        if(q==6){wr(HL(),n);return 10;} regWrite(q,n);return 7;
    }
    if((op&0xC0)==0x80){ // ADD/ADC/SUB/SBC/AND/XOR/OR/CP A,r
        uint8_t q=(op>>3)&7,v=regRead(op&7);
        switch(q){
            case 0: aluAdd(v,false); break;
            case 1: aluAdd(v,true); break;
            case 2: aluSub(v,false); break;
            case 3: aluSub(v,true); break;
            case 4: a_&=v; logical(a_,0xA0); break;
            case 5: a_^=v; logical(a_,0xA8); break;
            case 6: a_|=v; logical(a_,0xB0); break;
            case 7: cp8(v); break;
        }
        return (op&7)==6?7:4;
    }
    if((op&0xC7)==0xC6){ // immediate ALU
        uint8_t q=(op>>3)&7,v=fetch8();
        switch(q){
            case 0: aluAdd(v,false); break;
            case 1: aluAdd(v,true); break;
            case 2: aluSub(v,false); break;
            case 3: aluSub(v,true); break;
            case 4: a_&=v; logical(a_,0xA0); break;
            case 5: a_^=v; logical(a_,0xA8); break;
            case 6: a_|=v; logical(a_,0xB0); break;
            case 7: cp8(v); break;
        }
        return 7;
    }
    if((op&0xC7)==0xC0){ // RET cc
        uint8_t cc=(op>>3)&7;
        if(cond(cc)){pc_=pop16();return 11;} return 5;
    }
    if((op&0xC7)==0xC4){ // CALL cc,nn
        uint8_t cc=(op>>3)&7;uint16_t t=fetch16();
        if(cond(cc)){push16(pc_);pc_=t;return 17;} return 10;
    }
    if((op&0xC7)==0xC2){ // JP cc,nn
        uint8_t cc=(op>>3)&7;uint16_t t=fetch16();
        if(cond(cc)) pc_=t;
        return 10;
    }
    if((op&0xC7)==0x20){ // JR cc,e
        uint8_t cc=(op>>3)&3;int8_t d=int8_t(fetch8());
        bool take=false;
        switch(cc){case 0:take=(f_&0x40)==0;break;case 1:take=(f_&0x40)!=0;break;
                   case 2:take=(f_&1)==0;break;default:take=(f_&1)!=0;break;}
        if(take){pc_=uint16_t(pc_+d);return 12;}return 7;
    }
    if(op==0x10){int8_t d=int8_t(fetch8());--b_;if(b_){pc_=uint16_t(pc_+d);return 13;}return 8;}
    if(op==0x18){int8_t d=int8_t(fetch8());pc_=uint16_t(pc_+d);return 12;}
    if(op==0xC3){pc_=fetch16();return 10;}
    if(op==0xCD){uint16_t t=fetch16();push16(pc_);pc_=t;return 17;}
    if(op==0xC9){pc_=pop16();return 10;}
    if(op==0xE9){pc_=HL();return 4;}
    if(op==0xE3){uint16_t v=uint16_t(rd(sp_))|(uint16_t(rd(uint16_t(sp_+1)))<<8);
        wr(sp_,l_);wr(uint16_t(sp_+1),h_);h_=uint8_t(v>>8);l_=uint8_t(v);return 19;}
    if(op==0xEB){std::swap(d_,h_);std::swap(e_,l_);return 4;}
    if(op==0xF9){sp_=HL();return 6;}
    if(op==0x33){++sp_;return 6;}
    if(op==0x3B){--sp_;return 6;}
    if(op==0x08){std::swap(a_,a2_);std::swap(f_,f2_);return 4;}
    if(op==0xD9){std::swap(b_,b2_);std::swap(c_,c2_);std::swap(d_,d2_);std::swap(e_,e2_);std::swap(h_,h2_);std::swap(l_,l2_);return 4;}
    if(op==0x31){sp_=fetch16();return 10;}
    if(op==0x21){setHL(fetch16());return 10;}
    if(op==0x01){setBC(fetch16());return 10;}
    if(op==0x11){setDE(fetch16());return 10;}
    if(op==0x03){setBC(BC()+1);return 6;} if(op==0x13){setDE(DE()+1);return 6;}
    if(op==0x23){setHL(HL()+1);return 6;} if(op==0x0B){setBC(BC()-1);return 6;}
    if(op==0x1B){setDE(DE()-1);return 6;} if(op==0x2B){setHL(HL()-1);return 6;}
    if(op==0x09){addHL(BC());return 11;} if(op==0x19){addHL(DE());return 11;}
    if(op==0x29){addHL(HL());return 11;} if(op==0x39){addHL(sp_);return 11;}
    if(op==0xC5){push16(BC());return 11;} if(op==0xD5){push16(DE());return 11;}
    if(op==0xE5){push16(HL());return 11;} if(op==0xF5){push16(uint16_t(a_<<8|f_));return 11;}
    if(op==0xC1){setBC(pop16());return 10;} if(op==0xD1){setDE(pop16());return 10;}
    if(op==0xE1){setHL(pop16());return 10;} if(op==0xF1){uint16_t v=pop16();a_=uint8_t(v>>8);f_=uint8_t(v);return 10;}
    if(op==0x22){uint16_t a=fetch16();uint16_t v=HL();wr(a,uint8_t(v));wr(uint16_t(a+1),uint8_t(v>>8));return 16;}
    if(op==0x2A){uint16_t a=fetch16();uint16_t v=uint16_t(rd(a))|(uint16_t(rd(uint16_t(a+1)))<<8);setHL(v);return 16;}
    if(op==0x32){uint16_t a=fetch16();wr(a,a_);return 13;}
    if(op==0x3A){uint16_t a=fetch16();a_=rd(a);return 13;}
    if(op==0x12){wr(DE(),a_);return 7;} if(op==0x1A){a_=rd(DE());return 7;}
    if(op==0x02){wr(BC(),a_);return 7;} if(op==0x0A){a_=rd(BC());return 7;}
    if(op==0x34){uint16_t a=HL();uint8_t r=inc8(rd(a));wr(a,r);return 11;}
    if(op==0x35){uint16_t a=HL();uint8_t r=dec8(rd(a));wr(a,r);return 11;}
    if((op&0xC7)==0xC7){push16(pc_);pc_=uint16_t(op&0x38);return 11;}
    switch(op){
case 0x02:wr(BC(),a_);return 7;
        case 0x0A:a_=rd(BC());return 7;
        case 0x12:wr(DE(),a_);return 7;
        case 0x1A:a_=rd(DE());return 7;
        case 0x07:{uint8_t c=a_>>7;a_=uint8_t((a_<<1)|c);f_=uint8_t((f_&0xC4)|c|(a_&0x80));return 4;}
        case 0x0F:{uint8_t c=a_&1;a_=uint8_t((a_>>1)|(c<<7));f_=uint8_t((f_&0xC4)|c|(a_&0x80));return 4;}
        case 0x17:{uint8_t c=f_&1,n=a_>>7;a_=uint8_t((a_<<1)|c);f_=uint8_t((f_&0xC4)|n|(a_&0x80));return 4;}
        case 0x1F:{uint8_t c=f_&1,n=a_&1;a_=uint8_t((a_>>1)|(c<<7));f_=uint8_t((f_&0xC4)|n|(a_&0x80));return 4;}
        case 0x30:{int8_t d=int8_t(fetch8());if(!(f_&1)){pc_=uint16_t(pc_+d);return 12;}return 7;}
        case 0x38:{int8_t d=int8_t(fetch8());if(f_&1){pc_=uint16_t(pc_+d);return 12;}return 7;}
        case 0xC2:{uint16_t t=fetch16();if(!(f_&0x40))pc_=t;return 10;}
        case 0xCA:{uint16_t t=fetch16();if(f_&0x40)pc_=t;return 10;}
        case 0xD2:{uint16_t t=fetch16();if(!(f_&1))pc_=t;return 10;}
        case 0xDA:{uint16_t t=fetch16();if(f_&1)pc_=t;return 10;}
        case 0xF2:{uint16_t t=fetch16();if(!(f_&0x80))pc_=t;return 10;}
        case 0xFA:{uint16_t t=fetch16();if(f_&0x80)pc_=t;return 10;}
        case 0xD0:if(!(f_&1)){pc_=pop16();return 11;}return 5;
        case 0xD8:if(f_&1){pc_=pop16();return 11;}return 5;
        case 0xE0:if(!(f_&0x04)){pc_=pop16();return 11;}return 5;
        case 0xF0:if(!(f_&0x80)){pc_=pop16();return 11;}return 5;
        case 0xD4:{uint16_t t=fetch16();if(!(f_&1)){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xDC:{uint16_t t=fetch16();if(f_&1){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xE4:{uint16_t t=fetch16();if(!(f_&0x40)){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xEC:{uint16_t t=fetch16();if(f_&0x40){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xF4:{uint16_t t=fetch16();if(!(f_&0x80)){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xFC:{uint16_t t=fetch16();if(f_&0x80){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xE3:{uint16_t v=uint16_t(rd(sp_))|(uint16_t(rd(uint16_t(sp_+1)))<<8);wr(sp_,l_);wr(uint16_t(sp_+1),h_);h_=uint8_t(v>>8);l_=uint8_t(v);return 19;}
        case 0x00:return 4;
        case 0x76:halted_=true;return 4;
        case 0x3E:a_=fetch8();return 7;
        case 0x06:b_=fetch8();return 7; case 0x0E:c_=fetch8();return 7;
        case 0x16:d_=fetch8();return 7; case 0x1E:e_=fetch8();return 7;
        case 0x26:h_=fetch8();return 7; case 0x2E:l_=fetch8();return 7;
        case 0x36:{uint8_t n=fetch8();wr(HL(),n);return 10;}
        case 0x3C:a_=inc8(a_);return 4; case 0x3D:a_=dec8(a_);return 4;
        case 0x04:b_=inc8(b_);return 4; case 0x05:b_=dec8(b_);return 4;
        case 0x0C:c_=inc8(c_);return 4; case 0x0D:c_=dec8(c_);return 4;
        case 0x14:d_=inc8(d_);return 4; case 0x15:d_=dec8(d_);return 4;
        case 0x1C:e_=inc8(e_);return 4; case 0x1D:e_=dec8(e_);return 4;
        case 0x24:h_=inc8(h_);return 4; case 0x25:h_=dec8(h_);return 4;
        case 0x2C:l_=inc8(l_);return 4; case 0x2D:l_=dec8(l_);return 4;
        case 0x34:{uint16_t a=HL();wr(a,inc8(rd(a)));return 11;}
        case 0x35:{uint16_t a=HL();wr(a,dec8(rd(a)));return 11;}
        case 0xAF:a_=0;f_=0x44;return 4;
        case 0xA7:{uint8_t v=a_;f_=uint8_t((v&0x80)|(v?0:0x40)|0x10|((__builtin_parity((unsigned)v)==0)?0x04:0));return 4;}
        case 0xA8:a_^=b_;logical(a_,0xA8);return 4; case 0xA9:a_^=c_;logical(a_,0xA8);return 4;
        case 0xAA:a_^=d_;logical(a_,0xA8);return 4; case 0xAB:a_^=e_;logical(a_,0xA8);return 4;
        case 0xAE:a_^=rd(HL());logical(a_,0xA8);return 7;
        case 0xB0:a_|=b_;logical(a_,0xB0);return 4; case 0xB1:a_|=c_;logical(a_,0xB0);return 4;
        case 0xB2:a_|=d_;logical(a_,0xB0);return 4; case 0xB3:a_|=e_;logical(a_,0xB0);return 4;
        case 0xB6:a_|=rd(HL());logical(a_,0xB0);return 7;
        case 0xF6:a_|=fetch8();logical(a_,0xB0);return 7;
        case 0xEE:a_^=fetch8();logical(a_,0xA8);return 7;
        case 0xE6:a_&=fetch8();logical(a_,0xA0);return 7;
        case 0xC6:aluAdd(fetch8(),false);return 7;
        case 0xCE:aluAdd(fetch8(),true);return 7;
        case 0xD6:aluSub(fetch8(),false);return 7;
        case 0xDE:aluSub(fetch8(),true);return 7;
        case 0x80:aluAdd(b_,false);return 4; case 0x81:aluAdd(c_,false);return 4;
        case 0x82:aluAdd(d_,false);return 4; case 0x83:aluAdd(e_,false);return 4;
        case 0x87:aluAdd(a_,false);return 4; case 0x88:aluAdd(b_,true);return 4;
        case 0x89:aluAdd(c_,true);return 4; case 0x90:aluSub(b_,false);return 4;
        case 0x91:aluSub(c_,false);return 4; case 0x97:aluSub(a_,false);return 4;
        case 0x98:aluSub(b_,true);return 4; case 0x99:aluSub(c_,true);return 4;
        case 0xFE:{uint8_t n=fetch8();cp8(n);return 7;}
        case 0xB8: cp8(b_);return 4;
        case 0xB9: cp8(c_);return 4;
        case 0xBA: cp8(d_);return 4;
        case 0xBB: cp8(e_);return 4;
        case 0xBE: cp8(rd(HL()));return 7;
        case 0x40:b_=b_;return 4; case 0x41:b_=c_;return 4; case 0x42:b_=d_;return 4; case 0x43:b_=e_;return 4;
        case 0x44:b_=h_;return 4; case 0x45:b_=l_;return 4; case 0x46:b_=rd(HL());return 7;
        case 0x47:b_=a_;return 4; case 0x48:c_=b_;return 4; case 0x49:c_=c_;return 4;
        case 0x4A:c_=d_;return 4; case 0x4B:c_=e_;return 4; case 0x4C:c_=h_;return 4; case 0x4D:c_=l_;return 4;
        case 0x4E:c_=rd(HL());return 7; case 0x4F:c_=a_;return 4;
        case 0x50:d_=b_;return 4; case 0x51:d_=c_;return 4; case 0x52:d_=d_;return 4; case 0x53:d_=e_;return 4;
        case 0x54:d_=h_;return 4; case 0x55:d_=l_;return 4; case 0x56:d_=rd(HL());return 7; case 0x57:d_=a_;return 4;
        case 0x58:e_=b_;return 4; case 0x59:e_=c_;return 4; case 0x5A:e_=d_;return 4; case 0x5B:e_=e_;return 4;
        case 0x5C:e_=h_;return 4; case 0x5D:e_=l_;return 4; case 0x5E:e_=rd(HL());return 7; case 0x5F:e_=a_;return 4;
        case 0x60:h_=b_;return 4; case 0x61:h_=c_;return 4; case 0x62:h_=d_;return 4; case 0x63:h_=e_;return 4;
        case 0x64:h_=h_;return 4; case 0x65:h_=l_;return 4; case 0x66:h_=rd(HL());return 7; case 0x67:h_=a_;return 4;
        case 0x68:l_=b_;return 4; case 0x69:l_=c_;return 4; case 0x6A:l_=d_;return 4; case 0x6B:l_=e_;return 4;
        case 0x6C:l_=h_;return 4; case 0x6D:l_=l_;return 4; case 0x6E:l_=rd(HL());return 7; case 0x6F:l_=a_;return 4;
        case 0x70:wr(HL(),b_);return 7; case 0x71:wr(HL(),c_);return 7; case 0x72:wr(HL(),d_);return 7;
        case 0x73:wr(HL(),e_);return 7; case 0x74:wr(HL(),h_);return 7; case 0x75:wr(HL(),l_);return 7; case 0x7E:a_=rd(HL());return 7; case 0x7F:a_=a_;return 4;
        case 0xC3:pc_=fetch16();return 10;
        case 0x18:{int8_t d=int8_t(fetch8());pc_=uint16_t(pc_+d);return 12;}
        case 0x20:{int8_t d=int8_t(fetch8());if(!(f_&0x40)){pc_=uint16_t(pc_+d);return 12;}return 7;}
        case 0x28:{int8_t d=int8_t(fetch8());if(f_&0x40){pc_=uint16_t(pc_+d);return 12;}return 7;}
        case 0x10:{int8_t d=int8_t(fetch8());b_=uint8_t(b_-1);if(b_){pc_=uint16_t(pc_+d);return 13;}return 8;}
        case 0xCD:{uint16_t t=fetch16();push16(pc_);pc_=t;return 17;}
        case 0xC9:pc_=pop16();return 10;
        case 0xC4:{uint16_t t=fetch16();if(!(f_&0x40)){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xCC:{uint16_t t=fetch16();if(f_&0x40){push16(pc_);pc_=t;return 17;}return 10;}
        case 0xC0:if(!(f_&0x40)){pc_=pop16();return 11;}return 5;
        case 0xC8:if(f_&0x40){pc_=pop16();return 11;}return 5;
        case 0x32:{uint16_t a=fetch16();wr(a,a_);return 13;}
        case 0x3A:{uint16_t a=fetch16();a_=rd(a);return 13;}
        case 0x77:wr(HL(),a_);return 7; case 0x22:{uint16_t a=fetch16();wr(a,l_);wr(uint16_t(a+1),h_);return 16;}
        case 0x2A:{uint16_t a=fetch16();l_=rd(a);h_=rd(uint16_t(a+1));return 16;}
        case 0x21:setHL(fetch16());return 10; case 0x01:setBC(fetch16());return 10; case 0x11:setDE(fetch16());return 10;
        case 0x31:sp_=fetch16();return 10;
        case 0x03:setBC(BC()+1);return 6; case 0x13:setDE(DE()+1);return 6; case 0x23:setHL(HL()+1);return 6;
        case 0x0B:setBC(BC()-1);return 6; case 0x1B:setDE(DE()-1);return 6; case 0x2B:setHL(HL()-1);return 6;
        case 0x09:addHL(BC());return 11; case 0x19:addHL(DE());return 11; case 0x29:addHL(HL());return 11;
        case 0x39:addHL(sp_);return 11;
        case 0xC5:push16(BC());return 11; case 0xD5:push16(DE());return 11; case 0xE5:push16(HL());return 11; case 0xF5:push16(uint16_t(a_<<8|f_));return 11;
        case 0xC1:setBC(pop16());return 10; case 0xD1:setDE(pop16());return 10; case 0xE1:setHL(pop16());return 10; case 0xF1:{uint16_t v=pop16();a_=uint8_t(v>>8);f_=uint8_t(v);return 10;}
        case 0xEB:{uint8_t td=d_;d_=h_;h_=td;td=e_;e_=l_;l_=td;return 4;}
        case 0x08:{std::swap(a_,a2_);std::swap(f_,f2_);return 4;} case 0xD9:{std::swap(b_,b2_);std::swap(c_,c2_);std::swap(d_,d2_);std::swap(e_,e2_);std::swap(h_,h2_);std::swap(l_,l2_);return 4;}
        case 0xF3:iff1_=iff2_=false;eiDelay_=0;return 4;
        case 0xFB:eiDelay_=2;return 4;
        case 0xCB:return cb(fetchOpcode());
        case 0xDD:
        case 0xFD:{
            const bool iy=(op==0xFD);
            uint16_t &ixy=iy?iy_:ix_;
            uint8_t q=fetchOpcode();
            if(q==0xDD||q==0xFD) return execute(q)+4;

            auto ir=[&](uint8_t r)->uint8_t{
                switch(r&7){case 0:return b_;case 1:return c_;case 2:return d_;case 3:return e_;
                    case 4:return uint8_t(ixy>>8);case 5:return uint8_t(ixy);default:return a_;}
            };
            auto iw=[&](uint8_t r,uint8_t v){
                switch(r&7){case 0:b_=v;break;case 1:c_=v;break;case 2:d_=v;break;case 3:e_=v;break;
                    case 4:ixy=uint16_t((ixy&0xFF)|uint16_t(v)<<8);break;
                    case 5:ixy=uint16_t((ixy&0xFF00)|v);break;default:a_=v;break;}
            };
            auto addr=[&](){return uint16_t(ixy+int8_t(fetch8()));};

            if(q==0xCB){
                int8_t d=int8_t(fetch8());uint8_t x=fetchOpcode(),v=rd(uint16_t(ixy+d));
                uint8_t g=x>>6,y=(x>>3)&7,z=x&7,r=v;
                if(g==0){
                    uint8_t c=f_&1;
                    switch(y){case 0:r=uint8_t((v<<1)|(v>>7));break;case 1:r=uint8_t((v>>1)|(v<<7));break;
                    case 2:r=uint8_t((v<<1)|c);break;case 3:r=uint8_t((v>>1)|(c<<7));break;
                    case 4:r=uint8_t(v<<1);break;case 5:r=uint8_t((v>>1)|(v&0x80));break;
                    case 6:r=uint8_t((v<<1)|1);break;default:r=uint8_t(v>>1);break;}
                    f_=uint8_t((r&0x80)|(r?0:0x40)|(r&0x28)|parity(r));
                    f_|=(y==0||y==2||y==4||y==6)?uint8_t(v>>7):uint8_t(v&1);
                    wr(uint16_t(ixy+d),r);
                    if(z!=6){switch(z){case 0:b_=r;break;case 1:c_=r;break;case 2:d_=r;break;case 3:e_=r;break;case 4:h_=r;break;case 5:l_=r;break;default:a_=r;break;}}
                    return 23;
                }
                if(g==1){
                    uint8_t mask=uint8_t(1u<<y);
                    f_=uint8_t((f_&1)|0x10|((v&mask)?0:0x44));
                    if(y==7&&(v&0x80))f_|=0x80;
                    f_|=uint8_t((uint16_t(ixy+d)>>8)&0x28);
                    return 20;
                }
                r=(g==2)?uint8_t(v&~(1u<<y)):uint8_t(v|(1u<<y));
                wr(uint16_t(ixy+d),r);
                if(z!=6){switch(z){case 0:b_=r;break;case 1:c_=r;break;case 2:d_=r;break;case 3:e_=r;break;case 4:h_=r;break;case 5:l_=r;break;default:a_=r;break;}}
                return 23;
            }

            if(q==0x21){ixy=fetch16();return 14;}
            if(q==0x22){uint16_t a=fetch16();wr(a,uint8_t(ixy));wr(uint16_t(a+1),uint8_t(ixy>>8));return 20;}
            if(q==0x2A){uint16_t a=fetch16();ixy=uint16_t(rd(a))|(uint16_t(rd(uint16_t(a+1)))<<8);return 20;}
            if(q==0x23){++ixy;return 10;} if(q==0x2B){--ixy;return 10;}
            if(q==0x09||q==0x19||q==0x29||q==0x39){
                uint16_t rhs=(q==0x09)?BC():(q==0x19)?DE():(q==0x29)?ixy:sp_;
                uint16_t lhs=ixy;uint32_t x=uint32_t(lhs)+rhs;uint16_t r=uint16_t(x);
                uint8_t nf=uint8_t(f_&0xC4)|(r&0x28);
                if(((lhs^rhs^r)&0x1000)!=0) nf|=0x10;
                if(x&0x10000) nf|=1;
                f_=nf;ixy=r;return 15;
            }
            if(q==0xE1){ixy=pop16();return 14;} if(q==0xE5){push16(ixy);return 15;}
            if(q==0xE3){uint16_t v=uint16_t(rd(sp_))|(uint16_t(rd(uint16_t(sp_+1)))<<8);
                wr(sp_,uint8_t(ixy));wr(uint16_t(sp_+1),uint8_t(ixy>>8));ixy=v;return 23;}
            if(q==0xE9){pc_=ixy;return 8;} if(q==0xF9){sp_=ixy;return 10;}

            if((q&0xC7)==0x04){
                uint8_t r=(q>>3)&7;
                if(r==6){uint16_t a=addr();uint8_t v=inc8(rd(a));wr(a,v);return 23;}
                iw(r,inc8(ir(r)));return 8;
            }
            if((q&0xC7)==0x05){
                uint8_t r=(q>>3)&7;
                if(r==6){uint16_t a=addr();uint8_t v=dec8(rd(a));wr(a,v);return 23;}
                iw(r,dec8(ir(r)));return 8;
            }
            if((q&0xC7)==0x06){
                uint8_t r=(q>>3)&7;
                if(r==6){uint16_t a=addr();wr(a,fetch8());return 19;}
                iw(r,fetch8());return 11;
            }
            if((q&0xC0)==0x40&&q!=0x76){
                uint8_t d=(q>>3)&7,sr=q&7;
                if(sr==6){uint16_t a=addr();uint8_t v=rd(a);if(d==6)return 19;iw(d,v);return 19;}
                if(d==6){uint8_t v=ir(sr);wr(addr(),v);return 19;}
                iw(d,ir(sr));return 8;
            }
            if((q&0xC0)==0x80){
                uint8_t sr=q&7,v=(sr==6)?rd(addr()):ir(sr);
                switch((q>>3)&7){case 0:aluAdd(v,false);break;case 1:aluAdd(v,true);break;case 2:aluSub(v,false);break;case 3:aluSub(v,true);break;
                case 4:a_&=v;logical(a_,0xA0);break;case 5:a_^=v;logical(a_,0xA8);break;case 6:a_|=v;logical(a_,0xB0);break;
                default:cp8(v);break;}
                return sr==6?19:8;
            }
            return 4;
        }
        case 0xED:{
            uint8_t q=fetchOpcode();
            auto setHL16=[&](uint16_t v){h_=uint8_t(v>>8);l_=uint8_t(v);};
            auto rr=[&](uint8_t n)->uint16_t{switch(n&3){case 0:return BC();case 1:return DE();case 2:return HL();default:return sp_;}};
            auto setRR=[&](uint8_t n,uint16_t v){switch(n&3){case 0:setBC(v);break;case 1:setDE(v);break;case 2:setHL16(v);break;default:sp_=v;break;}};

            if((q&0xCF)==0x43){
                uint16_t a=fetch16();uint16_t v=rr(q>>4);
                wr(a,uint8_t(v));wr(uint16_t(a+1),uint8_t(v>>8));return 20;
            }
            if((q&0xCF)==0x4B){
                uint16_t a=fetch16();uint16_t v=uint16_t(rd(a))|(uint16_t(rd(uint16_t(a+1)))<<8);
                setRR(q>>4,v);return 20;
            }

            if(q==0x6F || q==0x67){
                uint16_t a=HL();uint8_t m=rd(a),oldA=a_;
                if(q==0x6F){
                    uint8_t nm=uint8_t((m<<4)|(oldA&0x0F));
                    a_=uint8_t((oldA&0xF0)|(m>>4));wr(a,nm);
                }else{
                    uint8_t nm=uint8_t((oldA<<4)|(m>>4));
                    a_=uint8_t((oldA&0xF0)|(m&0x0F));wr(a,nm);
                }
                f_=uint8_t((f_&1)|(a_&0x80)|(a_?0:0x40)|(a_&0x28)|parity(a_));
                return 18;
            }

            if((q&0xC7)==0x4A){ // ADC HL,rr
                uint16_t lhs=HL(),rhs=rr(q>>4);uint32_t x=uint32_t(lhs)+rhs+(f_&1);
                uint16_t r=uint16_t(x);uint8_t nf=0;
                if(r&0x8000) nf|=0x80;
                if(!r) nf|=0x40;
                if(((lhs^rhs^r)&0x1000)!=0)nf|=0x10;
                if((~(lhs^rhs)&(lhs^r)&0x8000)!=0)nf|=0x04;
                if(x&0x10000) nf|=1;
                f_=nf; setHL16(r); return 15;
            }
            if((q&0xC7)==0x42){ // SBC HL,rr
                uint16_t lhs=HL(),rhs=rr(q>>4);uint32_t x=uint32_t(lhs)-rhs-(f_&1);
                uint16_t r=uint16_t(x);uint8_t nf=0x02;
                if(r&0x8000) nf|=0x80;
                if(!r) nf|=0x40;
                if(((lhs^rhs)&(lhs^r)&0x1000)!=0)nf|=0x10;
                if(((lhs^rhs)&(lhs^r)&0x8000)!=0)nf|=0x04;
                if(x&0x10000) nf|=1;
                f_=nf; setHL16(r); return 15;
            }
            if(q==0xA2||q==0xAA||q==0xB2||q==0xBA||q==0xA3||q==0xAB||q==0xB3||q==0xBB){
                const bool input=(q&0x01)==0;
                const bool dec=(q&0x08)!=0;
                const bool repeat=(q&0x10)!=0;
                uint8_t oldB=b_;
                uint16_t oldHL=HL();
                uint8_t value=0;
                if(input){
                    uint8_t newB=uint8_t(oldB-1);
                    uint16_t port=uint16_t((uint16_t(newB)<<8)|c_);
                    value=ioRead_?ioRead_(port):0xFF;
                    wr(oldHL,value);
                    b_=newB;
                }else{
                    value=rd(oldHL);
                    uint16_t port=uint16_t((uint16_t(oldB)<<8)|c_);
                    if(ioWrite_)ioWrite_(port,value);
                    b_=uint8_t(oldB-1);
                }
                int delta=dec?-1:1;
                setHL16(uint16_t(oldHL+delta));
                uint8_t newB=b_;
                uint16_t t;
                if(input){
                    t=uint16_t(uint8_t(c_ + (dec?-1:1))) + value;
                }else{
                    t=uint16_t(uint8_t(c_ + (dec?-1:1))) + value;
                }
                uint8_t nf=uint8_t((newB&0x80)|(newB?0:0x40)|((t&0x100)?0x11:0)|((value&0x80)?0x02:0));
                uint8_t pvSource=uint8_t((t&7)^newB);
                if((__builtin_parity((unsigned)pvSource)==0)) nf|=0x04;
                nf|=uint8_t(newB&0x28);
                f_=nf;
                if(repeat && newB!=0){pc_=uint16_t(pc_-2);return 21;}
                return 16;
            }

            if((q&0xC7)==0x40){ // IN r,(C)
                uint8_t r=(q>>3)&7;uint16_t port=uint16_t((uint16_t(b_)<<8)|c_);uint8_t v=ioRead_?ioRead_(port):0xFF;
                if(r!=6)regWrite(r,v);
                f_=uint8_t((f_&1)|(v&0x80)|(v?0:0x40)|(v&0x28)|parity(v));return 12;
            }
            if((q&0xC7)==0x41){ // OUT (C),r
                uint8_t r=(q>>3)&7;uint8_t v=0;
                switch(r){case 0:v=b_;break;case 1:v=c_;break;case 2:v=d_;break;case 3:v=e_;break;case 4:v=h_;break;case 5:v=l_;break;case 6:v=0;break;default:v=a_;break;}
                uint16_t port=uint16_t((uint16_t(b_)<<8)|c_);if(ioWrite_)ioWrite_(port,v);return 12;
            }
            if(q==0x44||q==0x4C||q==0x54||q==0x5C||q==0x64||q==0x6C||q==0x74||q==0x7C){
                uint8_t old=a_;uint16_t x=uint16_t(0)-old;uint8_t r=uint8_t(x);
                uint8_t nf=0x02;if(!r)nf|=0x40;if(r&0x80)nf|=0x80;if(old)nf|=1;
                if(old&0x0F) nf|=0x10;
                if(old==0x80) nf|=0x04;
                nf|=uint8_t(r&0x28);
                f_=nf; a_=r; return 8;
            }
            if(q==0x45||q==0x4D){pc_=pop16();iff1_=iff2_;return 14;}
            if(q==0x46||q==0x4E){im_=0;return 8;}
            if(q==0x56||q==0x76){im_=1;return 8;}
            if(q==0x5E||q==0x7E){im_=2;return 8;}
            if(q==0x47){i_=a_;return 9;}
            if(q==0x4F){r_=a_;return 9;}
            if(q==0x57){a_=i_;f_=uint8_t((f_&1)|(a_&0x80)|(a_?0:0x40)|(a_&0x28)|((iff2_?0x04:0)));return 9;}
            if(q==0x5F){a_=r_;f_=uint8_t((f_&1)|(a_&0x80)|(a_?0:0x40)|(a_&0x28)|((iff2_?0x04:0)));return 9;}
            if((q&0xE7)==0xA0 || (q&0xE7)==0xA1 || (q&0xE7)==0xA8 || (q&0xE7)==0xA9 ||
               (q&0xE7)==0xB0 || (q&0xE7)==0xB1 || (q&0xE7)==0xB8 || (q&0xE7)==0xB9){
                bool dec=(q&8)!=0, repeat=(q&0x10)!=0, compare=(q&1)!=0;
                uint8_t v=rd(HL());
                if(compare){
                    uint8_t oldA=a_;
                    uint8_t oldF=f_;
                    uint8_t r=uint8_t(oldA-v);
                    bool h=(oldA&0x0F)<(v&0x0F);
                    setHL16(uint16_t(HL()+(dec?-1:1)));
                    setBC(uint16_t(BC()-1));
                    uint8_t nf=uint8_t((oldF&1)|0x02|(r&0x80)|(r?0:0x40));
                    // PV reflects BC!=0; F3/F5 follow the adjusted subtraction result.
                    if(BC()!=0)nf|=0x04;
                    if(h)nf|=0x10;
                    nf|=uint8_t((uint8_t(r-(h?1:0)))&0x28);
                    f_=nf;
                    bool again=(BC()!=0)&&(r!=0);
                    if(repeat&&again){pc_=uint16_t(pc_-2);return 21;}
                    return 16;
                }else{
                    wr(DE(),v);
                    setHL16(uint16_t(HL()+(dec?-1:1)));setDE(uint16_t(DE()+(dec?-1:1)));
                    setBC(uint16_t(BC()-1));
                    uint8_t nf=uint8_t(f_&0xC1); // preserve S,Z,C; clear H,N
                    if(BC()!=0)nf|=0x04;
                    nf|=uint8_t((uint8_t(a_+v))&0x28);
                    f_=nf;
                    if(repeat&&BC()!=0){pc_=uint16_t(pc_-2);return 21;}
                    return 16;
                }
            }
            return 8;
        }
        default:{
            // Remaining documented primary opcode groups.
            if(op==0x08){std::swap(a_,a2_);std::swap(f_,f2_);return 4;}
            if(op==0xD9){std::swap(b_,b2_);std::swap(c_,c2_);std::swap(d_,d2_);std::swap(e_,e2_);std::swap(h_,h2_);std::swap(l_,l2_);return 4;}
            if(op==0x27){
                uint8_t old=a_,adj=0; bool c=(f_&1)!=0;
                if((f_&0x10)||((old&0x0F)>9)) adj|=0x06;
                if(c||(old>0x99)) {adj|=0x60;c=true;}
                uint8_t r=(f_&2)?uint8_t(old-adj):uint8_t(old+adj);
                uint8_t nf=uint8_t((r&0x80)|(r?0:0x40)|parity(r)|(f_&0x02)|(c?1:0)|(r&0x28));
                if(((old^r)&0x10)!=0) nf|=0x10;
                f_=nf; a_=r; return 4;
            }
            if(op==0x2F){a_=uint8_t(~a_);f_=uint8_t((f_&0xC5)|0x12|(a_&0x28));return 4;}
            if(op==0x37){f_=uint8_t((f_&0xC4)|0x01|(a_&0x28));return 4;}
            if(op==0x3F){uint8_t old=f_&1;uint8_t c=old?0:1;f_=uint8_t((f_&0xC4)|c|(a_&0x28)| (old?0x10:0));return 4;}
            if(op>=0x40 && op<=0x7F && op!=0x76){uint8_t d=(op>>3)&7,sr=op&7;regWrite(d,regRead(sr));return sr==6?7:4;}
            if((op&0xC0)==0x80){uint8_t src=(op&7),grp=(op>>3)&7,v=regRead(src);switch(grp){case 0:aluAdd(v,false);break;case 1:aluAdd(v,true);break;case 2:aluSub(v,false);break;case 3:aluSub(v,true);break;case 4:a_&=v;logical(a_,0xA0);break;case 5:a_^=v;logical(a_,0xA8);break;case 6:a_|=v;logical(a_,0xB0);break;case 7:cp8(v);break;}return src==6?7:4;}
            if((op&0xC7)==0xC7){push16(pc_);pc_=uint16_t(op&0x38);return 11;}
            if(op==0xE9){pc_=HL();return 4;}
            if(op==0xF9){sp_=HL();return 6;}
            if(op==0x33){sp_=uint16_t(sp_+1);return 6;}
            if(op==0x3B){sp_=uint16_t(sp_-1);return 6;}
            if(op==0xE8){if(f_&4){pc_=pop16();return 11;}return 5;}
            if(op==0xF8){if(f_&0x80){pc_=pop16();return 11;}return 5;}
            if(op==0xE2||op==0xEA){uint16_t t=fetch16();uint8_t cc=(op==0xE2)?2:3;if(cond(cc))pc_=t;return 10;}
            if(op==0xE7||op==0xEF||op==0xF7||op==0xFF){push16(pc_);pc_=uint16_t(op&0x38);return 11;}
            if(op==0xD3){uint8_t n=fetch8();uint16_t port=uint16_t((uint16_t(a_)<<8)|n);if(ioWrite_)ioWrite_(port,a_);return 11;}
            if(op==0xDB){uint8_t n=fetch8();uint16_t port=uint16_t((uint16_t(a_)<<8)|n);a_=ioRead_?ioRead_(port):0xFF;return 11;}
            if(op==0xF8){return 5;}
            return 4;
        }
    }
}
static uint32_t z80PredictCost(const Z80& cpu,uint8_t op){
    const uint8_t f=cpu.f();
    if(op==0x00||op==0x08||op==0x27||op==0x2F||op==0x37||op==0x3F||op==0x76||op==0xD9||op==0xE9)return 4;
    if((op&0xC7)==0x04 || (op&0xC7)==0x05)return 4;
    if((op&0xC7)==0x06)return 7;
    if(op==0x36)return 10;
    if(op>=0x40&&op<=0x7F)return (op&7)==6?7:4;
    if(op>=0x80&&op<=0xBF)return (op&7)==6?7:4;
    if(op==0x3E||op==0x06||op==0x0E||op==0x16||op==0x1E||op==0x26||op==0x2E)return 7;
    if(op==0x32||op==0x3A)return 13;
    if(op==0x21||op==0x01||op==0x11||op==0x31)return 10;
    if(op==0x22||op==0x2A)return 16;
    if(op==0x03||op==0x0B||op==0x13||op==0x1B||op==0x23||op==0x2B)return 6;
    if(op==0x09||op==0x19||op==0x29||op==0x39)return 11;
    if(op==0xC5||op==0xD5||op==0xE5||op==0xF5)return 11;
    if(op==0xC1||op==0xD1||op==0xE1||op==0xF1)return 10;
    if(op==0xC3||op==0xE9||op==0xE2||op==0xEA||op==0xF2||op==0xFA)return 10;
    if(op==0x18)return 12;
    if(op==0x10)return cpu.bc()?13:8; // overwritten below for B via public BC high byte
    if(op==0x20)return (f&0x40)?7:12;
    if(op==0x28)return (f&0x40)?12:7;
    if(op==0x30)return (f&1)?7:12;
    if(op==0x38)return (f&1)?12:7;
    if(op==0xCD)return 17;
    if((op&0xC7)==0xC4){
        uint8_t cc=(op>>3)&7;bool take=false;switch(cc){case 0:take=(f&0x40)==0;break;case 1:take=(f&0x40)!=0;break;case 2:take=(f&1)==0;break;case 3:take=(f&1)!=0;break;case 4:take=(f&4)==0;break;case 5:take=(f&4)!=0;break;case 6:take=(f&0x80)==0;break;default:take=(f&0x80)!=0;break;}return take?17:10;
    }
    if(op==0xC9)return 10;
    if((op&0xC7)==0xC0){uint8_t cc=(op>>3)&7;bool take=false;switch(cc){case 0:take=(f&0x40)==0;break;case 1:take=(f&0x40)!=0;break;case 2:take=(f&1)==0;break;case 3:take=(f&1)!=0;break;case 4:take=(f&4)==0;break;case 5:take=(f&4)!=0;break;case 6:take=(f&0x80)==0;break;default:take=(f&0x80)!=0;break;}return take?11:5;}
    if((op&0xC7)==0xC7)return 11;
    if(op==0xCB){ return 8; }
    if(op==0xDD||op==0xFD)return 4;
    if(op==0xED)return 8;
    if(op==0xF9)return 6;
    return 4;
}

uint32_t Z80::run(uint32_t cycles){
    if(resetAsserted_||busGranted_)return 0;
    uint32_t used=0; lastInstructionCycles_=0;
    while(used<cycles){
        if(busGranted_)break;
        uint32_t budget=cycles-used;
        if(nmiPending_){
            if(budget<11)break;
            nmiPending_=false; iff1_=false; halted_=false;
            push16(pc_); pc_=0x0066;
            lastInstructionCycles_=11; used+=11; totalCycles_+=11; continue;
        }
        if(irqPending_ && iff1_ && eiDelay_==0){
            const uint32_t cost=(im_==2)?19:13;
            if(cost>budget)break;
            irqPending_=false; iff1_=iff2_=false; halted_=false;
            push16(pc_);
            if(im_==2){uint16_t vector=uint16_t((uint16_t(i_)<<8)|irqVector_);pc_=uint16_t(rd(vector)) | (uint16_t(rd(uint16_t(vector+1)))<<8);}
            else if(im_==0 && (irqVector_&0xC7)==0xC7) pc_=uint16_t(irqVector_&0x38);
            else pc_=0x0038;
            lastInstructionCycles_=cost; used+=cost; totalCycles_+=cost; continue;
        }
        if(halted_){if(budget<4)break;lastInstructionCycles_=4;used+=4;totalCycles_+=4;continue;}
        const uint16_t start_pc=pc_;
        const uint8_t op=rd(pc_);
        const uint32_t predicted=z80PredictCost(*this,op);
        if(predicted>budget)break;
        Snapshot before=saveSnapshot();
        uint32_t c=execute(fetchOpcode());
        if(c>budget){loadSnapshot(before);lastInstructionCycles_=0;break;}
        lastInstructionCycles_=c;used+=c;totalCycles_+=c;
        if(eiDelay_>0){--eiDelay_;if(eiDelay_==0)iff1_=iff2_=true;}
        if(busRequested_){busGranted_=true;break;}
        (void)start_pc;
    }
    return used;
}

uint8_t Z80::fetchOpcode(){ uint8_t v=fetch8(); r_=uint8_t((r_&0x80)|((r_+1)&0x7F)); return v; }

Z80::Snapshot Z80::saveSnapshot() const {
    Snapshot x; x.a=a_;x.f=f_;x.b=b_;x.c=c_;x.d=d_;x.e=e_;x.h=h_;x.l=l_;
    x.pc=pc_;x.sp=sp_;x.ix=ix_;x.iy=iy_;x.i=i_;x.r=r_;
    x.iff1=iff1_;x.iff2=iff2_;x.halted=halted_;
    x.irqPending=irqPending_;x.nmiPending=nmiPending_;x.im=im_;x.eiDelay=eiDelay_;x.irqVector=irqVector_;
    x.altA=a2_;x.altF=f2_;x.altB=b2_;x.altC=c2_;x.altD=d2_;x.altE=e2_;x.altH=h2_;x.altL=l2_;x.totalCycles=totalCycles_;
    x.busRequested=busRequested_;x.busGranted=busGranted_;x.resetAsserted=resetAsserted_;
    x.ram.assign(ram_.begin(),ram_.end()); return x;
}
bool Z80::loadSnapshot(const Snapshot& x) {
    if(x.ram.size()!=ram_.size())return false;
    a_=x.a;f_=x.f;b_=x.b;c_=x.c;d_=x.d;e_=x.e;h_=x.h;l_=x.l;
    pc_=x.pc;sp_=x.sp;ix_=x.ix;iy_=x.iy;i_=x.i;r_=x.r;
    iff1_=x.iff1;iff2_=x.iff2;halted_=x.halted;
    irqPending_=x.irqPending;nmiPending_=x.nmiPending;im_=x.im;eiDelay_=x.eiDelay;irqVector_=x.irqVector;
    a2_=x.altA;f2_=x.altF;b2_=x.altB;c2_=x.altC;d2_=x.altD;e2_=x.altE;h2_=x.altH;l2_=x.altL;totalCycles_=x.totalCycles;
    busRequested_=x.busRequested;busGranted_=x.busGranted;resetAsserted_=x.resetAsserted;
    std::copy(x.ram.begin(),x.ram.end(),ram_.begin()); return true;
}
