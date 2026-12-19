// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <algorithm>
#include <climits>
#include <vector>

namespace sigfm {
struct Angle { double x, y; };

// Keep the original relative tolerance, including its exclusion of zero pairs.
inline bool close_angle(double low, double high)
{
    return high > 0 && 1 - low / high <= 0.05;
}

// Sweep in x. A Fenwick tree counts active y coordinates in the matching
// interval, including duplicates. Each unordered pair is counted once.
inline int score(std::vector<Angle>& angles)
{
    std::sort(angles.begin(), angles.end(),
              [](Angle a, Angle b) { return a.x < b.x; });
    std::vector<double> ys;
    ys.reserve(angles.size());
    for (auto a : angles) ys.push_back(a.y);
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());

    std::vector<std::size_t> tree(ys.size() + 1);
    auto update = [&](double y, bool add) {
        std::size_t i = std::lower_bound(ys.begin(), ys.end(), y) - ys.begin() + 1;
        for (; i < tree.size(); i += i & -i) {
            if (add) ++tree[i];
            else --tree[i];
        }
    };
    auto prefix = [&](std::size_t i) {
        std::size_t sum = 0;
        for (; i; i &= i - 1) sum += tree[i];
        return sum;
    };

    std::size_t first = 0, total = 0;
    for (std::size_t i = 0; i < angles.size(); ++i) {
        const auto current = angles[i];
        while (first < i && !close_angle(angles[first].x, current.x))
            update(angles[first++].y, false);
        const auto low = std::partition_point(ys.begin(), ys.end(), [&](double y) {
            return y < current.y && !close_angle(y, current.y);
        });
        const auto high = std::partition_point(low, ys.end(), [&](double y) {
            return y < current.y || close_angle(current.y, y);
        });
        total += prefix(high - ys.begin()) - prefix(low - ys.begin());
        if (total >= INT_MAX) return INT_MAX;
        update(current.y, true);
    }
    return static_cast<int>(total);
}
}
