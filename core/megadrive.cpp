#include "megadrive.h"
#include "savestate.h"
#include <cstring>
#include <algorithm>
MegaDrive::MegaDrive():bus_(),vdp_(),z80_(),cpu_(bus_),scheduler_(Scheduler::Region::NTSC),z80_bus_(&ym_,&psg_){
    z80_.setMemoryCallbacks(
        [this](uint16_t a){return z80_bus_.read(a);},
        [this](uint16_t a,uint8_t v){z80_bus_.write(a,v);}
    );
    z80_bus_.setBankedRead([this](uint32_t a){
        uint8_t value=0;
        return bus_.read68000Gated8(a,value) ? value : uint8_t(0xFF);
    });
    z80_bus_.setBankedWrite([this](uint32_t a,uint8_t v){
        bus_.write68000Gated(a,v);
    });

    attachZ80();
    bus_.attachVDP(&vdp_);
    vdp_.setInterruptCallback([this](uint8_t level){ if(level==6) cpu_.raiseInterrupt(6); });
    vdp_.setDmaReadCallback([this](uint32_t a){ return bus_.read16(a); });
}
void MegaDrive::reset(){
    vdp_.reset(); z80_.reset(); scheduler_.reset(); z80Accumulator_=0; vblankIrq_=false; cpu_.reset();
}
bool MegaDrive::loadRom(const std::vector<uint8_t>& rom){
    if(rom.size()<8)return false;
    bus_.loadRom(rom);
    return true;
}
bool MegaDrive::step(){
    try{ cpu_.step(); }
    catch(...){ return false; }
    z80Accumulator_++;
    if(z80Accumulator_>=7){z80Accumulator_=0;z80_.run(1);}
    vdp_.advanceCycles(1);
    if(scheduler_.tick()) { vdp_.renderFrame(); vblankIrq_=true; }
    return true;
}
void MegaDrive::runFrame() {
    constexpr uint32_t TOTAL_SCANLINES=262;
    for(uint32_t line=0; line<TOTAL_SCANLINES; ++line){
        runScanline();
        if(line==224) {
            // VBlank begins after the visible region and raises Genesis VBlank IRQ (level 6).
            vdp_.setVBlank(true);
            if(vdp_.vblankIrqPending()) {
                cpu_.raiseInterrupt(6);
                vdp_.acknowledgeVBlankIrq();
            }
        }
    }
    vdp_.setVBlank(false);
}



static void put32(std::vector<uint8_t>&o,uint32_t v){for(int i=0;i<4;i++)o.push_back(uint8_t(v>>(i*8)));}
static void put16(std::vector<uint8_t>&o,uint16_t v){o.push_back(uint8_t(v));o.push_back(uint8_t(v>>8));}
static void put64(std::vector<uint8_t>&o,uint64_t v){for(int i=0;i<8;i++)o.push_back(uint8_t(v>>(i*8)));}
static uint32_t get32(const std::vector<uint8_t>&b,size_t&p){uint32_t v=0;for(int i=0;i<4;i++)v|=uint32_t(b[p++])<<(i*8);return v;}
static uint16_t get16(const std::vector<uint8_t>&b,size_t&p){uint16_t lo=b[p++];uint16_t hi=b[p++];return uint16_t(lo|(hi<<8));}
static uint64_t get64(const std::vector<uint8_t>&b,size_t&p){uint64_t v=0;for(int i=0;i<8;i++)v|=uint64_t(b[p++])<<(i*8);return v;}
static void blob(std::vector<uint8_t>&o,const std::vector<uint8_t>&b){put32(o,uint32_t(b.size()));o.insert(o.end(),b.begin(),b.end());}
static bool unblob(const std::vector<uint8_t>&b,size_t&p,std::vector<uint8_t>&out){
    if(p+4>b.size()) return false;
    uint32_t n=get32(b,p);
    if(p+n>b.size()) return false;
    out.assign(b.begin()+p,b.begin()+p+n);p+=n;return true;
}

std::vector<uint8_t> MegaDrive::saveState() const {
    SaveState st; std::vector<uint8_t>&o=st.payload;
    uint32_t pc;uint16_t sr;uint32_t d[8],a[8];cpu_.saveState(pc,sr,d,a);
    put32(o,pc);put16(o,sr);for(auto v:d)put32(o,v);for(auto v:a)put32(o,v);
    auto ram=bus_.saveRAM();blob(o,ram);
    auto vr=vdp_.saveVRAM();blob(o,vr);
    auto vs=vdp_.saveSnapshot();
    blob(o,vs.cram);blob(o,vs.vsram);blob(o,vs.regs);
    put16(o,vs.address);o.push_back(vs.auto_increment);put16(o,vs.h_counter);put16(o,vs.v_counter);
    o.push_back(vs.dma_active);o.push_back(vs.vblank);o.push_back(vs.irq_pending);put16(o,vs.dma_length);put32(o,vs.dma_source);
    auto zs=z80_.saveSnapshot();o.push_back(zs.a);o.push_back(zs.f);o.push_back(zs.b);o.push_back(zs.c);
    o.push_back(zs.d);o.push_back(zs.e);o.push_back(zs.h);o.push_back(zs.l);put16(o,zs.pc);put16(o,zs.sp);put16(o,zs.ix);put16(o,zs.iy);
    o.push_back(zs.i);o.push_back(zs.r);o.push_back(zs.iff1);o.push_back(zs.iff2);o.push_back(zs.halted);o.push_back(zs.busRequested);o.push_back(zs.busGranted);o.push_back(zs.resetAsserted);blob(o,zs.ram);
    auto ps=psg_.saveSnapshot();for(auto v:ps.tone)put16(o,v);for(auto v:ps.volume)o.push_back(v);o.push_back(ps.latchedChannel);put16(o,ps.noiseLfsr);o.push_back(ps.noiseControl);
    auto ym=ym_.saveSnapshot();for(int p=0;p<2;p++)for(auto v:ym.regs[p])o.push_back(v);for(int p=0;p<2;p++)o.push_back(ym.address[p]);
    for(int i=0;i<6;i++) put64(o,*reinterpret_cast<const uint64_t*>(&ym.phase[i]));
    for(int i=0;i<6;i++) put64(o,*reinterpret_cast<const uint64_t*>(&ym.frequency[i]));
    o.push_back(ym.status);
    put32(o,ym.timerA);
    put32(o,ym.timerB);
    auto ss=scheduler_.saveSnapshot();put64(o,ss.master);put64(o,ss.frame);put32(o,uint32_t(ss.scanline));put32(o,uint32_t(ss.cycle));
    // Extended Z80 state is appended so old v3 payloads remain readable.
    o.push_back(zs.irqPending); o.push_back(zs.im); o.push_back(zs.eiDelay); o.push_back(zs.irqVector);
    o.push_back(zs.altA);o.push_back(zs.altF);o.push_back(zs.altB);o.push_back(zs.altC);o.push_back(zs.altD);o.push_back(zs.altE);o.push_back(zs.altH);o.push_back(zs.altL);
    put64(o,zs.totalCycles);
    o.push_back(zs.nmiPending);
    return encodeState(st);
}
bool MegaDrive::loadState(const std::vector<uint8_t>&bytes){
    SaveState st;if(!decodeState(bytes,st))return false;const auto&b=st.payload;size_t p=0;
    if(b.size()<4+2+32+32) return false;
    uint32_t pc=get32(b,p); uint16_t sr=get16(b,p); uint32_t d[8],a[8];
    for(auto&v:d) v=get32(b,p);
    for(auto&v:a) v=get32(b,p);
    std::vector<uint8_t>ram,vr,cr,vsr,rg;if(!unblob(b,p,ram)||!unblob(b,p,vr)||!unblob(b,p,cr)||!unblob(b,p,vsr)||!unblob(b,p,rg))return false;
    VDP::Snapshot v;v.vram=vr;v.cram=cr;v.vsram=vsr;v.regs=rg;
    if(p+2+1+2+2+3+2+4>b.size()) return false;
    v.address=get16(b,p); v.auto_increment=b[p++]; v.h_counter=get16(b,p); v.v_counter=get16(b,p);
    v.dma_active=b[p++];v.vblank=b[p++];v.irq_pending=b[p++];v.dma_length=get16(b,p);v.dma_source=get32(b,p);
    Z80::Snapshot z; if(p+8+8+8>b.size())return false;
    z.a=b[p++];z.f=b[p++];z.b=b[p++];z.c=b[p++];z.d=b[p++];z.e=b[p++];z.h=b[p++];z.l=b[p++];
    z.pc=get16(b,p);z.sp=get16(b,p);z.ix=get16(b,p);z.iy=get16(b,p);z.i=b[p++];z.r=b[p++];z.iff1=b[p++];z.iff2=b[p++];z.halted=b[p++];z.busRequested=b[p++];z.busGranted=b[p++];z.resetAsserted=b[p++];if(!unblob(b,p,z.ram))return false;
    PSG::Snapshot q;for(auto&x:q.tone)x=get16(b,p);for(auto&x:q.volume)x=b[p++];q.latchedChannel=b[p++]; if(p+3>b.size()) return false; q.noiseLfsr=get16(b,p); q.noiseControl=b[p++];
    YM2612::Snapshot y;for(int k=0;k<2;k++)for(auto&x:y.regs[k])x=b[p++];for(int k=0;k<2;k++)y.address[k]=b[p++];
    for(int i=0;i<6;i++){uint64_t u=get64(b,p);std::memcpy(&y.phase[i],&u,8);}for(int i=0;i<6;i++){uint64_t u=get64(b,p);std::memcpy(&y.frequency[i],&u,8);} if(p+9>b.size()) return false; y.status=b[p++];y.timerA=get32(b,p);y.timerB=get32(b,p);
    Scheduler::Snapshot ss{get64(b,p),get64(b,p),int(get32(b,p)),int(get32(b,p))};
    if(p+20<=b.size()){
        z.irqPending=b[p++]; z.im=b[p++]; z.eiDelay=b[p++]; z.irqVector=b[p++];
        z.altA=b[p++];z.altF=b[p++];z.altB=b[p++];z.altC=b[p++];z.altD=b[p++];z.altE=b[p++];z.altH=b[p++];z.altL=b[p++];
        z.totalCycles=get64(b,p);
        if(p<b.size()) z.nmiPending=b[p++];
    }
    if(!bus_.loadRAM(ram)||!vdp_.loadSnapshot(v)||!z80_.loadSnapshot(z)||!psg_.loadSnapshot(q)||!ym_.loadSnapshot(y))return false;
    cpu_.loadState(pc,sr,d,a);scheduler_.loadSnapshot(ss);return true;
}

void MegaDrive::setPadState(uint8_t port,uint16_t state){ if(port==0) bus_.controller1().setState(state); }

void MegaDrive::setSixButtonMode(bool enabled){ bus_.controller1().setSixButtonMode(enabled); }

void MegaDrive::renderAudio(uint32_t samples){
    auto fm=ym_.render(samples,AudioMixer::SAMPLE_RATE);
    auto ps=psg_.render(samples,AudioMixer::SAMPLE_RATE);
    std::vector<int16_t> mix(samples*2,0);
    for(size_t i=0;i<mix.size();++i){
        int v=int(i<fm.size()?fm[i]:0)+int(i<ps.size()?ps[i]:0);
        mix[i]=static_cast<int16_t>(std::clamp(v,-32768,32767));
    }
    audio_.mixPcm(mix);
}

AudioMixer& MegaDrive::audio(){ return audio_; }


ClockDomains& MegaDrive::clocks(){return clocks_;}
const ClockDomains& MegaDrive::clocks() const{return clocks_;}

void MegaDrive::runClockSlice(uint32_t masterTicks){
    clocks_.advanceMaster(masterTicks);
    uint32_t cpuCycles=masterTicks/7;
    for(uint32_t i=0;i<cpuCycles;i++) cpu_.step();
}

void MegaDrive::runScanline(){
    constexpr uint32_t MASTER_PER_SCANLINE=3420;
    clocks_.advanceMaster(MASTER_PER_SCANLINE);
    bus_.advanceBusTiming(MASTER_PER_SCANLINE);
    for(uint32_t i=0;i<MASTER_PER_SCANLINE/7;i++) cpu_.step();
    runZ80Slice(MASTER_PER_SCANLINE);
    uint16_t line=static_cast<uint16_t>(clocks_.vdp/855);
    if(line<224) vdp_.composeScanline(line);
}

void MegaDrive::runZ80Slice(uint32_t masterTicks){
    syncZ80BusGrant();
    // Z80 clock is approximately master/15; preserve sub-cycle remainder in ClockDomains.
    uint32_t cycles=masterTicks/15;
    if(cycles && bus_.canZ80Execute()){
        z80_.run(cycles);
        z80_executed_cycles_+=cycles;
    }
}

void MegaDrive::attachZ80(){bus_.attachZ80(&z80_);}

uint64_t MegaDrive::z80ExecutedCycles() const{return z80_executed_cycles_;}

uint8_t MegaDrive::z80Fetch8(uint16_t address){return z80_bus_.read(address);}

void MegaDrive::setZ80Bank(uint16_t bank){z80_bus_.setBank(bank);}

uint32_t MegaDrive::runZ80Cycles(uint32_t cycles){ syncZ80BusGrant(); if(!z80ClockEnabled_) return 0; return z80_.run(cycles); }

void MegaDrive::loadZ80Ram(uint16_t address,uint8_t value){z80_bus_.loadRam(address,value);}

void MegaDrive::requestZ80Interrupt(uint8_t vector){z80_.setInterruptVector(vector);z80_.requestInterrupt();}
bool MegaDrive::z80IrqPending() const{return z80_.irqPending();}

void MegaDrive::syncZ80BusGrant(){ z80_.setBusGranted(bus_.z80BusGranted()); }
void MegaDrive::syncZ80ControlState(){ z80_.setBusGranted(bus_.z80BusGranted()); z80_.setReset(bus_.z80ResetAsserted()); }
