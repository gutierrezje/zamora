#pragma once

#include <cmath>

namespace zc {
    struct Point2D {
        float x;
        float y;
    };

    inline constexpr float epsilon = 1e-4F;

    inline bool isNear(float a, float b) {
        return std::abs(a - b) < epsilon;
    }

    inline bool isNear(Point2D a, Point2D b) {
        return isNear(a.x, b.x) && isNear(a.y, b.y);
    }

    inline Point2D lerp(Point2D a, Point2D b, float t = 0.5F) {
        return {
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t
        };
    }
}