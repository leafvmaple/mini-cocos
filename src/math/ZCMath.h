#pragma once

// Named ZCMath.h so "Math.h" does not shadow system <math.h> on case-insensitive filesystems.

#include "base/ZCStd.h"

namespace zocos {

struct Vec2 {
    float x{};
    float y{};

    constexpr bool operator==(const Vec2& other) const noexcept {
        return x == other.x && y == other.y;
    }
    constexpr bool operator!=(const Vec2& other) const noexcept { return !(*this == other); }
};

struct Size {
    float width{};
    float height{};

    constexpr bool operator==(const Size& other) const noexcept {
        return width == other.width && height == other.height;
    }
    constexpr bool operator!=(const Size& other) const noexcept { return !(*this == other); }
};

struct Rect {
    float x{};
    float y{};
    float width{};
    float height{};

    constexpr bool operator==(const Rect& other) const noexcept {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }
    constexpr bool operator!=(const Rect& other) const noexcept { return !(*this == other); }
};

// Column-major 4x4, compatible with glUniformMatrix4fv(..., GL_FALSE, ...).
struct Mat4 {
    float m[16]{};

    [[nodiscard]] static constexpr Mat4 identity() noexcept {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.f;
        return r;
    }

    [[nodiscard]] static constexpr Mat4 translate(float tx, float ty, float tz = 0.f) noexcept {
        Mat4 r = identity();
        r.m[12] = tx;
        r.m[13] = ty;
        r.m[14] = tz;
        return r;
    }

    [[nodiscard]] static constexpr Mat4 scale(float sx, float sy, float sz = 1.f) noexcept {
        Mat4 r = identity();
        r.m[0] = sx;
        r.m[5] = sy;
        r.m[10] = sz;
        return r;
    }

    [[nodiscard]] static Mat4 rotateZ(float degrees) noexcept {
        const float rad = degrees * 3.14159265f / 180.f;
        const float c = mstd::cos(rad);
        const float s = mstd::sin(rad);
        Mat4 r = identity();
        r.m[0] = c;
        r.m[1] = s;
        r.m[4] = -s;
        r.m[5] = c;
        return r;
    }

    [[nodiscard]] static constexpr Mat4 ortho(float left, float right, float bottom, float top,
                                              float nearZ, float farZ) noexcept {
        Mat4 r = identity();
        r.m[0] = 2.f / (right - left);
        r.m[5] = 2.f / (top - bottom);
        r.m[10] = -2.f / (farZ - nearZ);
        r.m[12] = -(right + left) / (right - left);
        r.m[13] = -(top + bottom) / (top - bottom);
        r.m[14] = -(farZ + nearZ) / (farZ - nearZ);
        return r;
    }

    [[nodiscard]] constexpr Mat4 operator*(const Mat4& b) const noexcept {
        Mat4 o{};
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                o.m[c * 4 + r] = m[0 * 4 + r] * b.m[c * 4 + 0] + m[1 * 4 + r] * b.m[c * 4 + 1] +
                                 m[2 * 4 + r] * b.m[c * 4 + 2] + m[3 * 4 + r] * b.m[c * 4 + 3];
            }
        }
        return o;
    }

    // Transform a 2D point (z = 0, w = 1). This assumes an affine matrix,
    // so no perspective divide is performed.
    [[nodiscard]] constexpr Vec2 transformPoint(const Vec2& point) const noexcept {
        return {m[0] * point.x + m[4] * point.y + m[12], m[1] * point.x + m[5] * point.y + m[13]};
    }

    [[nodiscard]] bool getAffineInverse2D(Mat4& inverse) const noexcept {
        const float determinant = m[0] * m[5] - m[1] * m[4];
        if (mstd::fabs(determinant) <= 1e-6f) {
            return false;
        }

        const float inverseDeterminant = 1.f / determinant;
        Mat4 result = identity();
        result.m[0] = m[5] * inverseDeterminant;
        result.m[1] = -m[1] * inverseDeterminant;
        result.m[4] = -m[4] * inverseDeterminant;
        result.m[5] = m[0] * inverseDeterminant;
        result.m[12] = (m[4] * m[13] - m[5] * m[12]) * inverseDeterminant;
        result.m[13] = (m[1] * m[12] - m[0] * m[13]) * inverseDeterminant;
        inverse = result;
        return true;
    }

    [[nodiscard]] constexpr const float* data() const noexcept { return m; }
};

[[nodiscard]] inline Mat4 zcNodeLocalMatrix(const Vec2& position, const Vec2& scale,
                                            float rotationDegrees, const Vec2& anchorPoint,
                                            const Size& contentSize) noexcept {
    const float ax = anchorPoint.x * contentSize.width;
    const float ay = anchorPoint.y * contentSize.height;
    return Mat4::translate(position.x, position.y, 0.f) * Mat4::rotateZ(rotationDegrees) *
           Mat4::scale(scale.x, scale.y, 1.f) * Mat4::translate(-ax, -ay, 0.f);
}

} // namespace zocos
