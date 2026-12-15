#pragma once
#include "stellar7/level1.hpp"
#include "stellar7/resource_codec.hpp"
#include <optional>

namespace stellar7 {
struct ProjectedGroup {
    const ModelGroup* source;
    std::vector<FixedPosition> cameraPoints;
    std::int32_t depth;
};

FixedPosition transformModelVertex(const std::array<std::int16_t,3>& vertex, const FixedMatrixQ14& matrix);
enum class ModelGroupOrder { depth, authored };
std::vector<ProjectedGroup> projectModelGroups(const ModelLod& lod, const FixedMatrixQ14& matrix,
    FixedPosition origin, ModelGroupOrder order=ModelGroupOrder::depth);
FixedPosition modelNormal(const ProjectedGroup& group, const ModelShape& shape, const FixedMatrixQ14& matrix);
std::optional<std::vector<FixedPosition>> visibleModelPolygon(const ProjectedGroup& group,
    const ModelShape& shape, FixedPosition normal);
std::uint8_t litModelColor(const ModelShape& shape, const FixedPosition& normal, const FixedPosition& light);
double modelSurfaceLighting(const ModelShape& shape, const std::vector<FixedPosition>& polygon, FixedPosition light);
} // namespace stellar7
