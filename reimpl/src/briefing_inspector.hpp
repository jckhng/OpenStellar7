#pragma once
#include "briefing_preview.hpp"
#include "world_presentation.hpp"

namespace stellar7 {
// Desktop camera state is independent of the original briefing's animation clock.
class BriefingInspector {
public:
    enum class Drag { none, orbit, pan };
    void select(const BriefingSnapshot& model);
    bool active() const { return page_.has_value(); }
    bool expandHit(double x, double y) const;
    void wheel(double steps);
    void begin(Drag mode, double x, double y);
    void move(double x, double y);
    void release();
    void cancel();
    void reset();
    void toggleRotation();
    void toggleExpanded();
    void advance(double seconds);
    bool expanded() const { return expanded_; }
    bool dragging() const { return drag_ != Drag::none; }
    bool contains(double x, double y) const;
    void render(std::vector<std::uint32_t>& output, const IndexedScreen& frame,
        const GameplayAssets& assets, const BriefingSnapshot& snapshot, unsigned scale,
        ProjectedPoint cursor) const;

private:
    std::optional<std::size_t> page_;
    Drag drag_ = Drag::none;
    bool expanded_ = false;
    bool rotating_ = true;
    double yaw_ = 0, tilt_ = 0, panX_ = 0, panY_ = 0;
    double zoom_ = 1, targetZoom_ = 1, lastX_ = 0, lastY_ = 0;
    double spin_ = 0, poseSeconds_ = 0;
    std::uint16_t lastYaw_ = 0;
    std::int16_t lastSpeed_ = 0;
    std::int32_t homeDepth_ = 0, depth_ = 0;
};
} // namespace stellar7
