#pragma once
#include "Engine.h"
#include <numbers>

namespace pure {
inline std::vector<Sample> fixture() {
    std::vector<Sample> bank;
    for (int key = 21; key <= 108; key += 6) {
        Sample s{key, 8, 24000, {}, {}};
        s.left.reserve(96000);
        s.right.reserve(96000);
        double hz = 440 * std::exp2((key-69)/12.);
        for (int i = 0; i < 96000; ++i) {
            double t = i/24000., phase = (2 * std::numbers::pi) * hz * t;
            float x = float(.65 * std::exp(-2*t) * (std::sin(phase) + .2*std::sin(2.002*phase)));
            s.left.push_back(x);
            s.right.push_back(x);
        }
        bank.push_back(std::move(s));
    }
    return bank;
}

}
