#pragma once
#include <array>
#include <atomic>
#include <cmath>

namespace pure {
// Indices match the host's parameter order. Only the audio thread touches pickup.
class MidiLearn {
public:
    static constexpr int count=7;
    static constexpr int none=-1;
    using Map=std::array<int,count>;
    static bool valid(int code) noexcept {
        return code>=0 && code<2048 && code%128<120 && code%128!=64;
    }
    MidiLearn() { for(auto& slot:slots) slot.store(none); }
    int mapping(int i) const noexcept { return slots[i].load(); }
    int waiting() const noexcept { return armed.load(); }
    void arm(int i) noexcept { armed.store(i>=0 && i<count ? i : none); }
    void forget(int i) noexcept { arm(none); slots[i].store(none); }
    void restore(const Map& saved) noexcept {
        arm(none);
        for(int i=0;i<count;++i) assign(i,saved[i]);
        reset.store(true);
    }
    template<class Read,class Write>
    void receive(int channelIndex,int cc,int value,Read read,Write write) noexcept {
        const int code=channelIndex*128+cc;
        if(!valid(code)) return;
        if(reset.exchange(false)) pickup={};
        const int learning=armed.exchange(none);
        if(learning!=none) {
            assign(learning,code);
            pickup[learning]={value,read(learning),false};
            return;
        }
        for(int i=0;i<count;++i) {
            if(mapping(i)!=code) continue;
            auto& p=pickup[i];
            const float current=read(i);
            if(current!=p.target) p={-1,current,false};
            const float target=current*127.f;
            if(!p.live) {
                const bool close=std::abs(value-target)<=1.f;
                const bool crossed=p.last>=0 && (p.last-target)*(value-target)<=0;
                p.last=value;
                if(!close && !crossed) return;
                p.live=true;
                if(!close) return; // swallow a coarse crossing rather than jump
            }
            // Read back the snapped value so host quantisation does not re-arm pickup.
            write(i,value/127.f);
            p.target=read(i);
            return;
        }
    }
private:
    void assign(int i,int code) noexcept {
        if(!valid(code)) code=none;
        else for(auto& slot:slots) if(slot.load()==code) slot.store(none);
        slots[i].store(code);
    }
    struct Pickup { int last=-1; float target=-1; bool live=false; };
    std::array<Pickup,count> pickup{};
    std::array<std::atomic<int>,count> slots{};
    std::atomic<int> armed{none};
    std::atomic<bool> reset{};
};
}
