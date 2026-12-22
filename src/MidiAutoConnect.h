#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include <utility>

namespace pure {
// UI-thread-only connection policy. An intentionally disabled device remains
// disabled while attached; a newly attached device is enabled automatically.
class MidiAutoConnect {
    std::vector<std::string> known;
public:
    template<class Enable,class Disable>
    void scan(const std::vector<std::string>& attached,Enable enable,Disable disable) {
        auto contains=[](const auto& ids,const auto& id) {
            return std::find(ids.begin(),ids.end(),id)!=ids.end();
        };
        for(const auto& id:known)
            if(!contains(attached,id))disable(id);
        std::vector<std::string> next;
        for(const auto& id:attached) {
            if(id.empty()||contains(next,id))continue;
            if(!contains(known,id))enable(id);
            next.push_back(id);
        }
        known=std::move(next);
    }
};
}
