#include "Engine.h"
#include <iostream>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << " " #x << '\n'; std::exit(1); } } while(false)

int main() {
    using namespace pure;
    std::vector<Sample> bank;
    for (int l : {1,16})
        bank.push_back({60,l,48000,std::vector<float>(40000,l==1?.25f:1.f),
                        std::vector<float>(40000,-.5f)});
    Engine e;
    float a[256], b[256];
    auto block = [&](float volume=1) { e.render(a,b,256,volume); };
    for (int key=21;key<=108;++key) {
        e.prepare(bank,48000,1);
        e.midi(144,key,127);
        block();
        CHECK(a[128]>.17f && b[128]<-.08f);
    }
    e.prepare(bank,48000,1);
    e.midi(144,20,127);
    e.midi(144,109,127);
    block();
    CHECK(!e.active() && a[0]==0);
    e.midi(144,60,32);
    block();
    CHECK(std::abs(a[128]-.18f*.25f*32/127)<.00001f);
    e.midi(176,64,64);
    e.midi(144,60,0);
    e.midi(177,64,0);
    for(int i=0;i<60;++i) block();
    CHECK(e.active()==1);
    e.midi(176,64,63);
    for(int i=0;i<60;++i) block();
    CHECK(!e.active());
    for(int i=0;i<127;++i) e.midi(144,60,1);
    e.midi(145,60,127);
    block();
    e.midi(129,60,0);
    e.midi(146,60,127);
    CHECK(e.active()==128);
    e.midi(178,120,0);
    CHECK(e.active()==127);
    for(int i=0;i<2000;++i) e.midi(144,60,127);
    block();
    CHECK(e.active()==128 && std::isfinite(a[255]));
    for(int i=0;i<20;++i) block(0);
    CHECK(std::abs(a[255])<.0001f);
    bank[0].left[1]=1;
    e.prepare(bank,96000,1);
    e.midi(144,60,1);
    block();
    CHECK(std::abs(a[1]/a[0]-5)<.0001f);
    for(int i=0;i<320;++i) block();
    CHECK(!e.active());
    // Exercise every attack layer with a distinct identification level.
    std::vector<Sample> layers;
    for(int layer=1;layer<=16;++layer) {
        Sample sample{60,layer,48000,std::vector<float>(48000,layer/16.f),
                      std::vector<float>(48000,layer/16.f)};
        sample.compact();
        layers.push_back(std::move(sample));
    }
    for(int layer=1;layer<=16;++layer) {
        e.prepare(layers,48000,1);
        int velocity=layer*8-4;
        e.midi(144,60,velocity);
        block();
        CHECK(std::abs(a[255]-.18f*velocity/127*layer/16)<.00001f);
    }
    layers.push_back(layers.front());
    layers.back().kind=Sample::Kind::release;
    layers.push_back(layers.front());
    layers.back().kind=Sample::Kind::harmonic;
    layers.back().layer=3;
    e.prepare(layers,48000,1);
    e.midi(176,64,127);
    e.midi(144,60,120);
    CHECK(e.active()==2);
    block();
    e.midi(128,60,0);
    CHECK(e.active()==3);
    e.midi(176,64,0);
    e.panic();
    block();
    CHECK(e.active()==0 && a[255]==0);
    // Test continuous damping with a steady sample, independent of the source tail.
    layers.resize(17);
    layers.back().left.clear();
    layers.back().blocks.clear();
    layers.back().left.assign(48000,0);
    layers.back().right.assign(48000,0);
    auto releaseLevel=[&](int depth,bool catchNote) {
        e.prepare(layers,48000,1);
        e.setResonance(0);
        e.midi(144,60,127);
        block();
        e.midi(176,64,depth);
        e.midi(128,60,0);
        for (int i=0;i<10;++i) block();
        if (catchNote) e.midi(176,64,127);
        for (int i=0;i<28;++i) block();
        return a[240];
    };
    float dry=releaseLevel(0,false),half=releaseLevel(48,false);
    float caught=releaseLevel(0,true),sustained=releaseLevel(127,false);
    CHECK(dry<half && half<sustained && dry<caught && caught<sustained);
    std::vector<Sample> strings;
    for (int part=0;part<8;++part) {
        Sample s{60,part,48000,std::vector<float>(512,.25f),std::vector<float>(512,-.2f)};
        s.kind=Sample::Kind::bowed;
        strings.push_back(std::move(s));
    }
    e.prepare(layers,48000,1);
    e.useStrings(true);
    e.mapStrings(strings);
    for (int n=21;n<=108;++n) {
        e.panic();
        e.midi(144,n,80);
        for(int i=0;i<8;++i) block();
        CHECK(a[240]>0 && b[240]<0 && e.active()<=4);
    }
    e.midi(128,108,0);
    for(int i=0;i<360;++i) block();
    CHECK(e.active()==0);
    // A held hybrid note must retain the piano at zero and recover bowed
    // voices without a fresh MIDI attack. Opposite polarities isolate each layer.
    std::vector<Sample> steady{{60,8,48000,std::vector<float>(250000,1.f),
                               std::vector<float>(250000,1.f)}};
    e.prepare(steady,48000,1);
    e.arrange({1,2,.5f,.01f,.2f,9,true});
    e.setBlend(true,0);
    e.midi(144,60,90);
    block();
    float piano=.18f*90/127;
    CHECK(std::abs(a[255]-piano)<1e-5f && std::abs(b[255]-piano)<1e-5f);
    e.setBlend(true,1);
    block();
    CHECK(a[255]>piano && b[255]<piano);
    for(int i=0;i<100;++i) block();
    float normal=a[255]-piano;
    e.setBlend(true,2);
    for(int i=0;i<100;++i) block();
    CHECK(std::abs(a[255]-piano-2*normal)<1e-4f);
    e.setBlend(true,0);
    for(int i=0;i<100;++i) block();
    CHECK(std::abs(a[255]-piano)<1e-5f);
    // Independent live layer mixer: mute piano while retaining strings, then
    // mute strings and recover the held piano without a new note attack.
    e.setBlend(true,1);
    e.setPianoLevel(0);
    for(int i=0;i<100;++i) block();
    CHECK(a[255]>.01f && b[255]<-.01f);
    e.setBlend(true,0);
    for(int i=0;i<100;++i) block();
    CHECK(std::abs(a[255])<1e-5f && std::abs(b[255])<1e-5f);
    e.setPianoLevel(1);
    for(int i=0;i<100;++i) block();
    CHECK(std::abs(a[255]-piano)<1e-5f && std::abs(b[255]-piano)<1e-5f);
    // Upright uses its own recordings, two dynamics and the same 128-voice pool.
    std::vector<Sample> upright;
    for(int layer:{1,2}){
        Sample s{60,layer,48000,std::vector<float>(4096,layer==1?.2f:.8f),
                 std::vector<float>(4096,layer==1?-.2f:-.8f)};
        s.loopStart=512;s.loopEnd=3500;upright.push_back(std::move(s));
    }
    e.prepare(bank,48000,1);e.arrange({});e.mapUpright(upright);e.selectUpright(true);
    for(int n=21;n<=108;++n){
        e.panic();e.midi(144,n,55);block();CHECK(a[240]>0 && b[240]<0);
    }
    e.panic();e.midi(144,60,55);block();const float soft=a[240];
    e.panic();e.midi(144,60,110);block();CHECK(a[240]>soft*3);
    e.midi(176,64,127);e.midi(128,60,0);
    for(int n=0;n<180;++n)block();
    CHECK(e.active()==1);
    e.midi(176,64,0);for(int n=0;n<300;++n)block();
    CHECK(e.active()==0);
    e.selectUpright(false);e.midi(144,60,127);block();
    CHECK(a[240]>.17f);
    std::cout<<"All engine checks passed\n";
}
