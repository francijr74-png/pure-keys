#include "Engine.h"
#include <cstdlib>
#include <new>

namespace {
bool monitoring{};
int allocations{};
}
void* operator new(std::size_t size) {
    if (monitoring) ++allocations;
    if (auto* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main() {
    std::vector<pure::Sample> bank{{60,1,44100,std::vector<float>(8192,.2f),
                                               std::vector<float>(8192,.4f)}};
    pure::Engine engine;
    engine.prepare(bank,48000,.7f);
    float l[128],r[128];
    monitoring = true;
    engine.midi(176,64,127);
    for (int i=0;i<256;++i) {
        engine.midi(144,21+i%88,90);
        engine.midi(128,21+i%88,0);
        if (i%32==0) engine.render(l,r,128,.5f);
    }
    engine.midi(176,64,0);
    engine.render(l,r,128,1.f);
    monitoring = false;
    return allocations || !(r[0]>0);
}
