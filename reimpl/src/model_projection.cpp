#include "model_projection.hpp"
#include "chase_view.hpp"
#include "stellar7/world_model_work.hpp"
#include <algorithm>
#include <stdexcept>

namespace stellar7 {
static std::int32_t extractModelQ14(const std::int64_t value) {
    const auto quotient = value / 0x4000;
    const auto remainder = value % 0x4000;
    return static_cast<std::int32_t>(
        quotient - (value < 0 && remainder != 0 ? 1 : 0)
    );
}

FixedPosition transformModelVertex(
    const std::array<std::int16_t, 3>& vertex,
    const FixedMatrixQ14& matrix
) {
    std::array<std::int32_t, 3> transformed{};
    for (std::size_t output = 0; output < transformed.size(); ++output) {
        std::int64_t sum = 0;
        for (std::size_t input = 0; input < vertex.size(); ++input) {
            sum += static_cast<std::int64_t>(vertex[input])
                * matrix.values[output + input * 3];
        }
        transformed[output] = extractModelQ14(sum);
    }
    return {transformed[0], transformed[1], transformed[2]};
}

constexpr std::array<std::uint8_t, 256> level1ShadeLevels{{
    0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 4, 4, 0, 0, 8, 6, 0, 0, 4, 0, 0, 0,
    0, 0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0, 4, 0, 0, 0,
    0, 0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0, 4, 0, 0, 0,
    0, 0, 0, 0, 4, 4, 0, 0, 8, 8, 0, 0, 4, 0, 0, 0,
    8, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 6, 0,
    4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 6, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0, 4, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
}};

constexpr std::array<std::int8_t, 256> faceLightingAdjustments{{
    -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
    -2, -2, -2, -2, -2, -2, -2, -2,
    -2, -2, -1, -1, -1, -1, -1, -1,
     0,  0,  0,  0,  0,  0,  1,  1,
     1,  1,  1,  1,  1,  1,  1,  1,
    -3, -3, -3, -3, -3, -3, -3, -3,
    -2, -2, -2, -2, -1, -1, -1, -1,
     0,  0,  0,  0,  1,  1,  1,  1,
     2,  2,  2,  2,  2,  2,  2,  2,
    -4, -4, -4, -4, -4, -4, -3, -3,
    -3, -3, -2, -2, -2, -2, -1, -1,
     0,  0,  1,  1,  1,  1,  2,  2,
     2,  2,  3,  3,  3,  3,  3,  3,
    -5, -5, -5, -5, -5, -5, -4, -4,
    -3, -3, -2, -2, -1, -1, -1, -1,
     0,  0,  1,  1,  2,  2,  3,  3,
     3,  3,  4,  4,  4,  4,  4,  4,
    -6, -6, -6, -6, -6, -6, -5, -5,
    -4, -4, -3, -3, -2, -2, -1, -1,
     0,  0,  1,  1,  2,  2,  3,  3,
     4,  4,  5,  5,  5,  5,  5,  5,
    -7, -7, -7, -7, -7, -6, -6, -5,
    -4, -4, -3, -3, -2, -2, -1, -1,
     0,  0,  1,  1,  2,  2,  3,  3,
     4,  5,  5,  6,  6,  6,  6,  6,
    -8, -8, -8, -8, -8, -7, -7, -6,
    -5, -5, -4, -3, -3, -2, -1, -1,
     0,  0,  1,  2,  2,  3,  4,  4,
     5,  6,  6,  7,  7,  7,  7,  7,
}};

static std::int32_t highSignedWord(const std::int64_t value) {
    if (value >= 0) {
        return static_cast<std::int32_t>(value / 0x10000);
    }
    return -static_cast<std::int32_t>(
        (-value + 0xffff) / 0x10000
    );
}

std::uint8_t litModelColor(
    const ModelShape& shape,
    const FixedPosition& normal,
    const FixedPosition& light
) {
    std::uint8_t primary = shape.colors[0];
    const std::uint8_t secondary = shape.colors[1];
    if ((shape.flags & 0xa0U) != 0xa0U) {
        return primary;
    }
    const std::uint8_t level = level1ShadeLevels[secondary];
    if (level == 0 || level > 8) {
        return primary;
    }
    auto direction = highSignedWord(
        static_cast<std::int64_t>(normal.x) * light.x
        + static_cast<std::int64_t>(normal.y) * light.y
        + static_cast<std::int64_t>(normal.z) * light.z
    );
    if (direction == 0x10) {
        direction = 0x0f;
    }
    if (direction < -0x10 || direction > 0x0f) {
        return primary;
    }
    const auto adjustment = faceLightingAdjustments[
        static_cast<std::size_t>(level - 1) * 32
        + static_cast<std::size_t>(direction + 0x10)
    ];
    if (primary == secondary) {
        primary = static_cast<std::uint8_t>(primary + adjustment);
    }
    return primary;
}

double modelSurfaceLighting(const ModelShape& shape, const std::vector<FixedPosition>& polygon, FixedPosition light) {
    const auto shade = level1ShadeLevels[shape.colors[1]];
    const bool sourceLit = (shape.flags & 0xa0U) == 0xa0U && shape.colors[0] == shape.colors[1] && shade > 0 && shade <= 8;
    return sourceLit ? 1.0 : enhancedSurfaceLighting(polygon, light);
}

std::vector<ProjectedGroup> projectModelGroups(const ModelLod& lod, const FixedMatrixQ14& combinedMatrix,
    FixedPosition entityViewOrigin, ModelGroupOrder order) {
    std::vector<ProjectedGroup> groups;
    groups.reserve(lod.groups.size());
    for (const auto& group : lod.groups) {
        ProjectedGroup projected{&group, {}, 0};
        projected.cameraPoints.reserve(group.vertices.size());
        for (const auto& vertex : group.vertices) {
            auto local = transformModelVertex(vertex, combinedMatrix);
            local.x += entityViewOrigin.x;
            local.y += entityViewOrigin.y;
            local.z += entityViewOrigin.z;
            projected.cameraPoints.push_back(local);
        }
        if (order==ModelGroupOrder::authored) {
            groups.push_back(std::move(projected));
            continue;
        }
        auto origin = transformModelVertex(
            group.vertices[group.originVertex],
            combinedMatrix
        );
        // FUN_1000_c9de orders groups by the signed 32-bit result of
        // FUN_26e6_4051(entity-view origin, transformed group origin).
        // This retains the full fixed-point dot product; it is not the
        // truncated camera-space Y coordinate of the group origin.
        const auto depth = static_cast<std::uint32_t>(
            static_cast<std::int64_t>(entityViewOrigin.x) * origin.x
            + static_cast<std::int64_t>(entityViewOrigin.y) * origin.y
            + static_cast<std::int64_t>(entityViewOrigin.z) * origin.z
        );
        projected.depth = static_cast<std::int32_t>(depth);
        groups.push_back(std::move(projected));
    }
    if (order==ModelGroupOrder::authored) { return groups; }
    // FUN_1000_c9de uses an in-place descending selection sort. It retains
    // the first candidate for a direct depth tie, but later maximum swaps
    // can still reorder equal-depth groups globally.
    for (
        std::size_t destination = 0;
        destination < groups.size();
        ++destination
    ) {
        auto selected = destination;
        for (
            std::size_t candidate = destination + 1;
            candidate < groups.size();
            ++candidate
        ) {
            if (groups[selected].depth < groups[candidate].depth) {
                selected = candidate;
            }
        }
        if (selected != destination) {
            std::swap(groups[destination], groups[selected]);
        }
    }
    return groups;
}

FixedPosition modelNormal(const ProjectedGroup& group, const ModelShape& shape, const FixedMatrixQ14& matrix) {
    return shape.normalVertex < group.source->vertices.size()
        ? transformModelVertex(group.source->vertices[shape.normalVertex], matrix) : FixedPosition{};
}

static std::vector<FixedPosition> clipModelPolygonToNearPlane(
    const std::vector<FixedPosition>& points,
    const std::int32_t nearPlane
) {
    std::vector<FixedPosition> clipped;
    if (points.empty()) {
        return clipped;
    }
    clipped.reserve(points.size() + 2);
    auto first = points.back();
    bool firstInside = first.y >= nearPlane;
    for (const auto second : points) {
        const bool secondInside = second.y >= nearPlane;
        if (firstInside != secondInside) {
            const auto numerator = static_cast<std::int64_t>(
                nearPlane - first.y
            );
            const auto denominator = static_cast<std::int64_t>(
                second.y - first.y
            );
            clipped.push_back({
                first.x + static_cast<std::int32_t>(
                    static_cast<std::int64_t>(second.x - first.x)
                    * numerator
                    / denominator
                ),
                nearPlane,
                first.z + static_cast<std::int32_t>(
                    static_cast<std::int64_t>(second.z - first.z)
                    * numerator
                    / denominator
                ),
            });
        }
        if (secondInside) {
            clipped.push_back(second);
        }
        first = second;
        firstInside = secondInside;
    }
    return clipped;
}

std::optional<std::vector<FixedPosition>> visibleModelPolygon(const ProjectedGroup& group,
    const ModelShape& shape, FixedPosition normal) {
    const auto cullingMode = shape.flags & 3U;
    if (
        cullingMode != 0
        && cullingMode != 2
        && !shape.vertexIndices.empty()
        && shape.normalVertex < group.source->vertices.size()
        && shape.vertexIndices.front()
            < group.cameraPoints.size()
    ) {
        const auto& first = group.cameraPoints[
            shape.vertexIndices.front()
        ];
        const auto facing = static_cast<std::int64_t>(normal.x)
            * first.x
            + static_cast<std::int64_t>(normal.y) * first.y
            + static_cast<std::int64_t>(normal.z) * first.z;
        if (facing >= 0) {
            return std::nullopt;
        }
    }
    std::vector<FixedPosition> cameraPolygon;
    cameraPolygon.reserve(shape.vertexIndices.size());
    bool valid = true;
    for (const std::uint8_t vertexIndex : shape.vertexIndices) {
        if (vertexIndex >= group.cameraPoints.size()) {
            valid = false;
            break;
        }
        cameraPolygon.push_back(group.cameraPoints[vertexIndex]);
    }
    if (!valid) {
        return std::nullopt;
    }
    cameraPolygon = clipModelPolygonToNearPlane(
        cameraPolygon,
        0x80
    );
    return cameraPolygon;
}

WorldModelGeometryInput worldModelGeometryInput(const GameplayAssets& assets, const WorldModelSetupWork& setup) {
    if (setup.vertexPrecision != 0) {
        throw std::invalid_argument("wide world geometry requires its unshifted center");
    }
    return worldModelGeometryInput(assets, setup, setup.translation, PolygonClipMode::Disabled);
}

WorldModelGeometryInput worldModelGeometryInput(const GameplayAssets& assets, const WorldModelSetupWork& setup,
    const FixedPosition& fullCenter, PolygonClipMode clipping) {
    if (assets.modelColorTables.size() != 2) {
        throw std::invalid_argument("world geometry requires original remap and shade arrays");
    }
    if (setup.vertexPrecision > 1) {
        throw std::invalid_argument("unsupported world geometry vertex precision");
    }
    WorldModelGeometryInput input;
    input.vertexPrecision = setup.vertexPrecision;
    input.fullCenter = fullCenter;
    input.clipping = clipping;
    input.matrix = setup.matrix;
    input.translation = setup.translation;
    input.groupOrder = setup.groupOrder;
    input.colorRemap = assets.modelColorTables[0];
    input.shadeLevels = assets.modelColorTables[1];
    for (std::size_t index = 0; index < faceLightingAdjustments.size(); ++index) {
        input.lightingAdjustments[index] = static_cast<std::uint8_t>(faceLightingAdjustments[index]);
    }
    return input;
}

} // namespace stellar7
