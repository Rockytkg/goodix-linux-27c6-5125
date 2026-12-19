// SPDX-License-Identifier: GPL-2.0-or-later
#include "sigfm/geometry.hpp"
#include <cassert>
#include <random>

int main()
{
    std::mt19937 rng(5125);
    for (int n = 0; n < 256; ++n) {
        std::vector<sigfm::Angle> data;
        for (int i = 0; i < n; ++i)
            data.push_back({(rng() % 64) / 20., (rng() % 64) / 20.});
        int expected = 0;
        auto similar = [](double a, double b) {
            return std::max(a,b) > 0 && 1 - std::min(a,b) / std::max(a,b) <= 0.05;
        };
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < i; ++j)
                expected += similar(data[i].x, data[j].x) && similar(data[i].y, data[j].y);
        assert(sigfm::score(data) == expected);
    }
    std::vector<sigfm::Angle> dense(65537, {1, 1});
    assert(sigfm::score(dense) == INT_MAX);
}
