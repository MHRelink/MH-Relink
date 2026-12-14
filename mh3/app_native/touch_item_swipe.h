// Distance-only item selection: retain the fraction and never start an inertia timer.
#pragma once
#include <cmath>
#include <limits>
namespace touch_item_swipe {
inline int steps(float& distance, float height) {
    const double step = .075 * double(height);
    const double amount = double(distance) / step;
    if (!(step > 0) || !std::isfinite(step) || !std::isfinite(amount) ||
        std::abs(amount) > std::numeric_limits<int>::max()) { distance = 0; return 0; }
    const int count = static_cast<int>(amount);
    distance = float(double(distance) - count * step);
    return count;
}
}
