#pragma once

#include "briefing_pages.hpp"
#include "stellar7/gameplay.hpp"

namespace stellar7 {

const Model3d& briefingModel(const GameplayAssets& assets, std::int16_t type);

struct BriefingSnapshot {
    std::size_t page;
    std::int16_t type;
    std::uint16_t yaw;
    std::int16_t speed;
    std::int32_t depth;
    std::int16_t stripIndex;
    std::vector<std::uint8_t> referenceSelectors;
    ProjectedPoint cursor;
};

enum class BriefingViewerControl { stop, faster, zoomIn, zoomOut };

// Owns only1D9E's source-local actors/counters; never borrows gameplay actors/RNG.
class BriefingViewer {
public:
    explicit BriefingViewer(const GameplayAssets& assets, PlayableModelDetail sharedDetail = {});
    void select(std::size_t textPage, const GameplayAssets& assets);
    // Returns true only on20C4's strip-index branch; caller can redraw source strip.
    bool control(BriefingViewerControl control);
    std::int16_t stripIndex() const noexcept { return stripIndex_; }
    // One source1F0E..1F86 foreground delivery. No samples/cycles are manufactured.
    // Caller restores source cache preview50,35,246,75 before applying these pixels.
    std::vector<IndexedPageEffect> poll(const GameplayAssets& assets, std::uint16_t backPage);
    BriefingSnapshot snapshot(std::size_t page, ProjectedPoint cursor) const;

private:
    PlayableModelDetail sharedDetail_{};
    std::optional<BriefingPreview> preview_;
    Level1Entity actor_{};
    Level1Entity reference_{};
    std::vector<std::uint8_t> referenceSelectors_;
    std::uint8_t referenceWait_ = 0;
    std::uint16_t obstaclePhase_ = 0;
    std::int16_t stripIndex_ = 0;
    std::int32_t baseline_ = 2000;
    std::int16_t zoomStep_ = 100;
};

} // namespace stellar7
