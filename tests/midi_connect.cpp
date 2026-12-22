#include "MidiAutoConnect.h"
#include <iostream>
#include <vector>
int main() {
    pure::MidiAutoConnect policy;
    std::vector<std::string> actions;
    auto scan=[&](std::vector<std::string> a) {
        actions.clear();
        policy.scan(a,[&](const auto& id){actions.push_back("+"+id);},
                      [&](const auto& id){actions.push_back("-"+id);});
    };
    scan({"keyboard","pads"});
    if(actions!=std::vector<std::string>{"+keyboard","+pads"})return 1;
    scan({"pads","keyboard"}); // ordering changes and manual toggles must not reopen devices
    if(!actions.empty())return 2;
    scan({"keyboard","pads","pedal"});
    if(actions!=std::vector<std::string>{"+pedal"})return 3;
    scan({"keyboard","pedal"});
    if(actions!=std::vector<std::string>{"-pads"})return 4;
    scan({"keyboard","pedal","pads","pads",""});
    if(actions!=std::vector<std::string>{"+pads"})return 5;
    scan({});
    if(actions!=std::vector<std::string>{"-keyboard","-pedal","-pads"})return 6;
    scan({"keyboard"});
    if(actions!=std::vector<std::string>{"+keyboard"})return 7;
    std::cout<<"MIDI startup/hot-plug policy tests passed\n";
}
