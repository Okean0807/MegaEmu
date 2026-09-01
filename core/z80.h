#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

class Z80 {
public:
    using Read = std::function<uint8_t(uint16_t)>;
    using Write = std::function<void(uint16_t,uint8_t)>;
    using IORead = std::function<uint8_t(uint16_t)>;
    using IOWrite = std::function<void(uint16_t,uint8_t)>;

    Z80();

    void reset();
    void setFetchTrace(std::function<void(uint16_t,uint8_t)> cb){fetchTrace_=std::move(cb);}
    void setMemoryCallbacks(Read read, Write write);
    void setIOCallbacks(IORead read, IOWrite write);
    void requestBus(bool request);
    void setReset(bool asserted);
    uint32_t run(uint32_t cycles);

    bool busGranted() const { return busGranted_; }
    bool resetAsserted() const { return resetAsserted_; }
    uint16_t pc() const { return pc_; }
    uint16_t sp() const { return sp_; }
    void setSP(uint16_t v){sp_=v;}
    uint8_t a() const { return a_; }
    uint8_t getR() const { return r_; }
    void setRForTest(uint8_t v) { r_=v; }
    void setA(uint8_t v){a_=v;}
    uint16_t bc() const { return uint16_t(b_<<8)|c_; }
    void setBC(uint16_t v){b_=uint8_t(v>>8);c_=uint8_t(v);}
    void setDE(uint16_t v){d_=uint8_t(v>>8);e_=uint8_t(v);}
    uint16_t hl() const { return uint16_t(h_<<8)|l_; }
    uint16_t ix() const { return ix_; }
    uint16_t iy() const { return iy_; }
    void setIX(uint16_t v){ix_=v;}
    void setIY(uint16_t v){iy_=v;}
    void setHL(uint16_t v){h_=uint8_t(v>>8);l_=uint8_t(v);}
    uint8_t f() const { return f_; }
    void setF(uint8_t v){f_=v;}
    bool iff1() const { return iff1_; }
    bool iff2() const { return iff2_; }
    uint8_t im() const { return im_; }
    void requestInterrupt(bool level=true){irqPending_=level;}
    void requestNMI(){nmiPending_=true;}
    bool nmiPending() const { return nmiPending_; }
    void setBusGranted(bool v){busGranted_=v;}
    void setInterruptVector(uint8_t v){irqVector_=v;}
    uint8_t interruptVector() const { return irqVector_;}
    bool irqPending() const { return irqPending_; }
    void setIff1(bool v){iff1_=v;}
    void setIff2(bool v){iff2_=v;}
    void setIM(uint8_t v){im_=v;}
    void setI(uint8_t v){i_=v;}
    bool halted() const { return halted_; }
    uint32_t lastInstructionCycles() const { return lastInstructionCycles_; }
    uint64_t totalCycles() const { return totalCycles_; }

        uint8_t fetchOpcode();
struct Snapshot {
        uint8_t a=0,f=0,b=0,c=0,d=0,e=0,h=0,l=0,i=0,r=0;
        uint16_t pc=0,sp=0,ix=0,iy=0;
        bool iff1=false,iff2=false,halted=false;
        bool busRequested=false,busGranted=false,resetAsserted=true;
        bool irqPending=false,nmiPending=false; uint8_t im=0,eiDelay=0,irqVector=0xFF;
        uint8_t altA=0,altF=0,altB=0,altC=0,altD=0,altE=0,altH=0,altL=0;
        uint64_t totalCycles=0;
        std::vector<uint8_t> ram;
    };
    Snapshot saveSnapshot() const;
    bool loadSnapshot(const Snapshot&);
private:
    uint8_t a_=0,f_=0,b_=0,c_=0,d_=0,e_=0,h_=0,l_=0;
    uint8_t a2_=0,f2_=0,b2_=0,c2_=0,d2_=0,e2_=0,h2_=0,l2_=0;
    uint16_t pc_=0, sp_=0x1FFF;
    uint16_t ix_=0, iy_=0;
    uint8_t i_=0,r_=0;
    bool iff1_=false, iff2_=false;
    bool halted_=false;
    bool busRequested_=false,busGranted_=false,resetAsserted_=true;

    std::array<uint8_t,0x2000> ram_{};
    Read read_;
    Write write_;
    IORead ioRead_;
    IOWrite ioWrite_;

    uint8_t rd(uint16_t address) const;
    void wr(uint16_t address,uint8_t value);
    uint8_t fetch8();
    uint16_t fetch16();
    uint32_t execute(uint8_t op);
    void setSZ(uint8_t v);
    uint32_t lastInstructionCycles_=0;
    uint64_t totalCycles_=0;
    void push16(uint16_t v){sp_-=2;wr(sp_,uint8_t(v));wr(uint16_t(sp_+1),uint8_t(v>>8));}
    uint16_t pop16(){uint16_t v=uint16_t(rd(sp_))|(uint16_t(rd(uint16_t(sp_+1)))<<8);sp_+=2;return v;}
    uint8_t im_=0;
    bool irqPending_=false,nmiPending_=false;
    uint8_t eiDelay_=0;
    uint8_t irqVector_=0xFF;
    std::function<void(uint16_t,uint8_t)> fetchTrace_;
};
