#include "MidiLearn.h"
#include <iostream>
#define CHECK(x) do { if(!(x)) { std::cerr<<"Failed line "<<__LINE__<<" " #x "\n"; return 1; } } while(false)
int main() {
    pure::MidiLearn learn;
    float values[7]{.5f};
    auto send=[&](int channel,int number,int value) {
        learn.receive(channel-1,number,value,[&](int i){return values[i];},
            [&](int i,float v){values[i]=v;});
    };
    learn.arm(0);
    send(2,64,127);
    send(2,123,0);
    CHECK(learn.waiting()==0);
    send(2,7,0);
    CHECK(learn.mapping(0)==135 && learn.waiting()==-1);
    send(1,7,64);
    send(2,7,20);
    CHECK(values[0]==.5f);
    send(2,7,64);
    send(2,7,100);
    CHECK(values[0]==100.f/127);
    values[0]=.2f;
    send(2,7,99);
    CHECK(values[0]==.2f);
    send(2,7,25);
    CHECK(values[0]==25.f/127);
    learn.arm(3);
    send(2,7,20);
    CHECK(learn.mapping(0)==-1 && learn.mapping(3)==135);
    learn.arm(3);
    send(16,119,127);
    CHECK(learn.mapping(3)==2039);
    learn.forget(3);
    CHECK(learn.mapping(3)==-1);
    learn.arm(6);
    learn.arm(-1);
    send(1,2,0);
    CHECK(learn.mapping(6)==-1);
    learn.restore({135,135,-5,2048,64,123,0});
    CHECK(learn.mapping(0)==-1 && learn.mapping(1)==135 && learn.mapping(6)==0);
    for(int i=2;i<=5;++i) CHECK(learn.mapping(i)==-1);
}
