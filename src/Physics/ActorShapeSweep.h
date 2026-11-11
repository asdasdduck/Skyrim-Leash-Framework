#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

#include "../PCH.h"

namespace LeashFramework::Physics::ActorShapeSweep {
    // A rectangle swept by a sphere. Zero half-height is a capsule; zero half-width and half-height is a sphere.
    struct Shape {
        RE::NiPoint3 center;
        RE::NiPoint3 halfWidth;
        RE::NiPoint3 halfHeight;
        float radius{};
    };

    // Surface coordinates in [-1, 1] along the half-width and half-height axes
    struct SurfacePoint {
        RE::NiPoint3 position;
        float width{};
        float height{};
    };

    struct Hit {
        RE::NiPoint3 normal;
        float fraction{};
        float width{};
        float height{};
    };

    [[nodiscard]] inline double Dot(const RE::NiPoint3& a_left, const RE::NiPoint3& a_right) {
        return static_cast<double>(a_left.x) * a_right.x + static_cast<double>(a_left.y) * a_right.y + static_cast<double>(a_left.z) * a_right.z;
    }

    [[nodiscard]] inline Shape Interpolate(const Shape& a_previous, const Shape& a_current, float a_fraction) {
        return {.center = a_previous.center + (a_current.center - a_previous.center) * a_fraction,
            .halfWidth = a_previous.halfWidth + (a_current.halfWidth - a_previous.halfWidth) * a_fraction,
            .halfHeight = a_previous.halfHeight + (a_current.halfHeight - a_previous.halfHeight) * a_fraction,
            .radius = std::lerp(a_previous.radius, a_current.radius, a_fraction)};
    }

    [[nodiscard]] inline RE::NiPoint3 PointAt(const Shape& a_shape, float a_width, float a_height) { return a_shape.center + a_shape.halfWidth * a_width + a_shape.halfHeight * a_height; }

    // Closest core point to the origin. Clamping each axis separately is exact because the axes come from orthogonal bone axes.
    [[nodiscard]] inline SurfacePoint FindClosestPoint(const Shape& a_shape) {
        const auto project = [&](const RE::NiPoint3& a_axis) {
            const auto lengthSquared = Dot(a_axis, a_axis);
            return lengthSquared > 1.0e-6 ? static_cast<float>(std::clamp(-Dot(a_shape.center, a_axis) / lengthSquared, -1.0, 1.0)) : 0.0F;
        };
        const auto width = project(a_shape.halfWidth);
        const auto height = project(a_shape.halfHeight);
        return {.position = PointAt(a_shape, width, height), .width = width, .height = height};
    }

    // Frame displacement of the surface point at these coordinates, including radius growth along the normal
    [[nodiscard]] inline RE::NiPoint3 SurfaceDisplacement(const Shape& a_previous, const Shape& a_current, float a_width, float a_height, const RE::NiPoint3& a_normal) {
        return PointAt(a_current, a_width, a_height) - PointAt(a_previous, a_width, a_height) + a_normal * (a_current.radius - a_previous.radius);
    }

    [[nodiscard]] inline std::optional<Hit> Cast(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to, float a_radius, const Shape& a_previous, const Shape& a_current) {
        constexpr double kContactTolerance = 0.0001;
        constexpr std::size_t kMaximumIterations = 64;
        constexpr std::array<std::array<float, 2>, 4> kCorners{{{-1.0F, -1.0F}, {1.0F, -1.0F}, {-1.0F, 1.0F}, {1.0F, 1.0F}}};
        // Work relative to the particle, avoiding interpolation of large world coordinates.
        auto previous = a_previous;
        auto current = a_current;
        previous.center -= a_from;
        current.center -= a_to;
        previous.radius += a_radius;
        current.radius += a_radius;
        const auto radiusMovement = static_cast<double>(current.radius) - previous.radius;
        double fraction{};

        for (std::size_t iteration = 0; iteration < kMaximumIterations; ++iteration) {
            const auto shape = Interpolate(previous, current, static_cast<float>(fraction));
            const auto closest = FindClosestPoint(shape);
            const auto pointMovement = PointAt(current, closest.width, closest.height) - PointAt(previous, closest.width, closest.height);
            auto normal = -closest.position;
            const auto distance = std::sqrt(Dot(normal, normal));
            if (distance <= kContactTolerance) {
                normal = -pointMovement;
                if (normal.Unitize() <= 0.0F) {
                    normal = {0.0F, 0.0F, 1.0F};
                }
                return Hit{.normal = normal, .fraction = static_cast<float>(fraction), .width = closest.width, .height = closest.height};
            }
            normal *= static_cast<float>(1.0 / distance);
            const auto separation = distance - shape.radius;
            const auto closingSpeed = Dot(pointMovement, normal) + radiusMovement;
            if (separation <= kContactTolerance && (separation < 0.0 || closingSpeed > 0.0)) {
                return Hit{.normal = normal, .fraction = static_cast<float>(fraction), .width = closest.width, .height = closest.height};
            }

            // Every core point moves as a blend of the corners, so no part of the shape can cross this separating
            // plane before the first corner does.
            auto advance = 2.0;
            for (const auto& [width, height] : kCorners) {
                const auto cornerClosing = Dot(PointAt(current, width, height) - PointAt(previous, width, height), normal) + radiusMovement;
                if (cornerClosing > 0.0) {
                    advance = (std::min)(advance, (std::max)(0.0, -Dot(PointAt(shape, width, height), normal) - shape.radius) / cornerClosing);
                }
            }
            if (fraction + advance > 1.0) {
                return std::nullopt;
            }
            if (advance <= 1.0e-8 || iteration + 1 == kMaximumIterations) {
                // Preserve the last non-penetrating time if a grazing contact exhausts numerical progress.
                return Hit{.normal = normal, .fraction = static_cast<float>(fraction), .width = closest.width, .height = closest.height};
            }
            fraction += advance;
        }
        return std::nullopt;
    }
}  // namespace LeashFramework::Physics::ActorShapeSweep
