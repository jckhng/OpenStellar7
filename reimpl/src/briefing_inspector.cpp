#include "briefing_inspector.hpp"
#include "model_projection.hpp"
#include "briefing_strip.hpp"
#include "briefing_raster.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace stellar7 {
namespace {
constexpr Viewport pane{50,295,35,109};
constexpr Viewport full{0,319,0,199};
constexpr double turn=65536;
// DOS meshes often omit the base. Keep the eye above the model even at the shallow stop.
constexpr double minTilt=turn*6/360;
constexpr double maxTilt=turn*60/360;
constexpr double maxSpin=turn*0.4;
constexpr double quarterTurn=turn/4;
constexpr double defaultYaw=turn*7/12;
constexpr double defaultTilt=turn/36;
constexpr double zoomFactor=1.15;
constexpr int expandWidth=44;
constexpr int expandHeight=12;
}

bool BriefingInspector::contains(double x, double y) const {
    const auto bounds=expanded_ ? full : pane;
    return x>=bounds.left && x<bounds.right+1 && y>=bounds.top && y<bounds.bottom+1;
}
bool BriefingInspector::expandHit(double x, double y) const {
    const auto bounds=expanded_ ? full : pane;
    return contains(x,y) && x>=bounds.right-expandWidth+1 && y<bounds.top+expandHeight;
}
void BriefingInspector::select(const BriefingSnapshot& model) {
    const auto preview=briefingPreview(model.page);
    if (!preview || preview->model==250) {
        *this={};
        return;
    }
    depth_=model.depth;
    if (page_!=model.page) {
        page_=model.page;
        reset();
    } else {
        if (model.speed!=lastSpeed_) { rotating_=model.speed!=0; }
        if (rotating_) { yaw_+=static_cast<std::uint16_t>(model.yaw-lastYaw_); }
    }
    lastYaw_=model.yaw;
    lastSpeed_=model.speed;
}
void BriefingInspector::reset() {
    cancel();
    yaw_=defaultYaw;
    tilt_=defaultTilt;
    panX_=panY_=0;
    poseSeconds_=0;
    homeDepth_=depth_;
    zoom_=targetZoom_=1;
    rotating_=true;
}
void BriefingInspector::toggleRotation() {
    cancel();
    rotating_=!rotating_;
}
void BriefingInspector::toggleExpanded() {
    cancel();
    expanded_=!expanded_;
    panX_=panY_=0;
}
void BriefingInspector::wheel(double steps) {
    targetZoom_=std::clamp(targetZoom_*std::pow(zoomFactor,steps),0.4,4.0);
}
void BriefingInspector::begin(Drag mode, double x, double y) {
    if (!contains(x,y)) { return; }
    cancel();
    drag_=mode;
    lastX_=x;
    lastY_=y;
    if (mode==Drag::orbit) { rotating_=false; }
}
void BriefingInspector::move(double x, double y) {
    const auto dx=x-lastX_,dy=y-lastY_;
    lastX_=x;
    lastY_=y;
    if (drag_==Drag::orbit) {
        const double anglePerPixel=quarterTurn/(expanded_ ? 96 : 60);
        yaw_+=dx*anglePerPixel;
        tilt_=std::clamp(tilt_+dy*anglePerPixel,minTilt,maxTilt);
        spin_=std::clamp(dx*anglePerPixel*25,-maxSpin,maxSpin);
    } else if (drag_==Drag::pan) {
        const auto bounds=expanded_ ? full : pane;
        const double limitX=(bounds.right-bounds.left)*0.43, limitY=(bounds.bottom-bounds.top)*0.43;
        panX_=std::clamp(panX_+dx,-limitX,limitX);
        panY_=std::clamp(panY_+dy,-limitY,limitY);
    }
}
void BriefingInspector::release() { drag_=Drag::none; }
void BriefingInspector::cancel() {
    release();
    spin_=0;
}
void BriefingInspector::advance(double seconds) {
    const double dt=std::clamp(seconds,0.0,0.1);
    poseSeconds_+=dt;
    zoom_+=(targetZoom_-zoom_)*(1-std::exp(-18*dt));
    if (!dragging()) { yaw_+=spin_*dt; }
    // Space can resume inspection even after the original STOP button.
    if (rotating_ && lastSpeed_==0) { yaw_+=turn*dt/5; }
    spin_*=std::exp(-12*dt);
    yaw_=std::remainder(yaw_,turn);
}

namespace {
struct Framing {
    std::array<std::int16_t,3> center;
    double radius, height;
};

Framing framing(const ModelLod& lod, const ModelLod* companion) {
    // The shared vertex pool also stores normals and sort points.
    constexpr int limit=std::numeric_limits<std::int16_t>::max();
    std::array<int,3> low{limit,limit,limit}, high{-limit,-limit,-limit};
    const auto include=[&](const ModelGroup& group, const ModelShape& shape) {
        for (const auto index:shape.vertexIndices) {
            const auto& vertex=group.vertices.at(index);
            for (int axis=0;axis<3;++axis) {
                low[axis]=std::min<int>(low[axis],vertex[axis]);
                high[axis]=std::max<int>(high[axis],vertex[axis]);
            }
        }
    };
    for (const auto* mesh:{&lod,companion}) {
        if (!mesh) { continue; }
        for (const auto& group:mesh->groups) {
            for (const auto& primitive:group.primitives) {
                for (const auto& shape:primitive.shapes) { include(group,shape); }
            }
        }
    }
    Framing result{};
    for (int axis=0;axis<3;++axis) {
        result.center[axis]=static_cast<std::int16_t>((high[axis]+low[axis])/2);
    }
    result.radius=std::max(1.0,std::hypot(high[0]-low[0],high[1]-low[1])*0.5);
    result.height=std::max(1,high[2]-low[2]);
    return result;
}

std::vector<std::uint8_t> inspectionPose(const Model3d& model, int type, double seconds) {
    // Presentation-only cadence. Keep both Skimmer wings and all Guardian
    // selectors in phase independently of camera spin or the display rate.
    constexpr double posesPerSecond=10;
    constexpr int skimmer=11,warplink=25,guardian=44;
    // Other tables include state switches, such as the fuel bay barrier.
    // The bay lights have their own clock in the original preview.
    if (type!=skimmer && type!=warplink && type!=guardian) { return {}; }
    const auto step=static_cast<std::uint64_t>(seconds*posesPerSecond+1e-8);
    auto selectors=model.animationLimits;
    for (auto& limit:selectors) {
        if (limit<=1) { limit=0; continue; }
        if (type==warplink) {
            const auto period=2u*(limit-1);
            const auto phase=step%period;
            limit=static_cast<std::uint8_t>(std::min(phase,period-phase));
        } else {
            limit=static_cast<std::uint8_t>(step%limit);
        }
    }
    return selectors;
}

struct InspectionCamera {
    FixedMatrixQ14 matrix;
    FixedPosition origin;
    double x, y, focal;
};

void drawModel(BriefingRaster& raster, const std::vector<Rgb>& palette,
    const InspectionCamera& camera, const ModelLod& lod,
    const std::vector<std::uint8_t>& selectors) {
    constexpr FixedPosition light{256,-256,362};
    // Coplanar markings retain authored order as the camera crosses group origins.
    const auto groups=projectModelGroups(lod,camera.matrix,camera.origin,ModelGroupOrder::authored);
    for (const auto& group:groups) {
        const auto offset=static_cast<std::size_t>(group.source->animationOffset);
        const std::size_t variant=offset<selectors.size() ? selectors[offset] : 0;
        const auto& variants=group.source->primitives;
        const auto& primitive=variants.at(variant<variants.size() ? variant : 0);
        if (primitive.kind!=0) { continue; }
        for (const auto& shape:primitive.shapes) {
            const auto normal=modelNormal(group,shape,camera.matrix);
            const auto polygon=visibleModelPolygon(group,shape,normal);
            if (!polygon || polygon->empty()) { continue; }
            const auto filled=(shape.flags&0x80U)!=0;
            for (const auto point:*polygon) {
                raster.project(camera.x+camera.focal*point.x/point.y,camera.y-camera.focal*point.z/point.y,point.y);
            }
            raster.draw(palette[litModelColor(shape,normal,light)],
                filled ? modelSurfaceLighting(shape,*polygon,light) : 1.0,
                filled ? BriefingRaster::Style::solid : BriefingRaster::Style::outline);
        }
    }
}

struct Overlay {
    std::vector<std::uint32_t>& pixels;
    const std::vector<Rgb>& palette;
    Viewport bounds;
    unsigned scale;

    void pixel(int x, int y, std::uint8_t index) const {
        if (x<bounds.left || x>bounds.right || y<bounds.top || y>bounds.bottom) { return; }
        const auto c=palette[index];
        const auto color=0xff000000u|(unsigned{c.red}<<16)|(unsigned{c.green}<<8)|c.blue;
        auto row=pixels.begin()+(y*320*scale+x)*scale;
        for (unsigned i=0;i<scale;++i) {
            std::fill_n(row,scale,color);
            if (i+1<scale) { row+=320*scale; }
        }
    }
    void bitmap(const IndexedBitmap& image, int x, int y, std::optional<std::uint8_t> color={}) const {
        for (int row=0;row<image.height;++row) {
            for (int col=0;col<image.width;++col) {
                const auto value=image.pixels[row*image.width+col];
                if (value) { pixel(x+col,y+row,color.value_or(value)); }
            }
        }
    }
    void label(const BitmapFont& font, int x, int y, std::string_view text) const {
        for (unsigned char c:text) {
            const auto& glyph=font.glyphs.at(c-font.firstCharacter);
            bitmap(glyph,x,y,87);
            x+=glyph.width;
        }
    }
    void bar(int x, int y, int width, int height) const {
        for (int row=0;row<height;++row) {
            for (int col=0;col<width;++col) {
                pixel(x+col,y+row,row==0 ? 141 : 159);
            }
        }
    }
    void backdrop(const GameplayAssets& assets, std::int16_t index) const {
        constexpr int w=pane.right-pane.left+1,h=pane.bottom-pane.top+1;
        std::array<std::uint8_t,w*h> strip{};
        for (const auto& effect:briefingStripEffects(index,assets,0xa800)) {
            const auto& p=std::get<RadarPixelWrite>(effect);
            strip[(p.point.y-pane.top)*w+p.point.x-pane.left]=p.color;
        }
        for (int y=bounds.top;y<=bounds.bottom;++y) {
            const auto row=(y-bounds.top)*h/(bounds.bottom-bounds.top+1);
            for (int x=bounds.left;x<=bounds.right;++x) {
                pixel(x,y,strip[row*w+(x-bounds.left)*w/(bounds.right-bounds.left+1)]);
            }
        }
    }
};
}

void BriefingInspector::render(std::vector<std::uint32_t>& output, const IndexedScreen& frame,
    const GameplayAssets& assets, const BriefingSnapshot& model, unsigned scale, ProjectedPoint cursor) const {
    if (page_!=model.page) { return; }
    if ((scale!=1 && scale!=2 && scale!=4) || output.size()!=320*200*scale*scale || frame.palette.size()!=256) {
        throw std::invalid_argument("Invalid briefing surface");
    }
    const auto bounds=expanded_ ? full : pane;
    const Overlay overlay{output,frame.palette,bounds,scale};
    overlay.backdrop(assets,model.stripIndex);
    const auto& mesh=briefingModel(assets,model.type);
    const auto& lod=mesh.lods.back();
    const auto* companion=model.type==31 ? &briefingModel(assets,24).lods.back() : nullptr;
    const auto fit=framing(lod,companion);
    const auto angle=[](double value) { return static_cast<std::uint16_t>(static_cast<int>(value)); };
    const auto matrix=composeFixedMatricesQ14(makeFixedMatrixQ14(0,0,angle(yaw_)),
        makeFixedMatrixQ14(angle(tilt_),0,0),0);
    const auto center=transformModelVertex(fit.center,matrix);
    // Fit the full rotation at the home tilt. Keep the focal length stable as the user orbits.
    const auto distance=static_cast<int>(std::max(512.0,6*std::hypot(fit.radius,fit.height/2)));
    const double width=bounds.right-bounds.left+1, height=bounds.bottom-bounds.top+1;
    const auto tiltRadians=defaultTilt*2*std::acos(-1.0)/turn;
    const auto halfHeight=fit.height*0.5*std::cos(tiltRadians)+fit.radius*std::sin(tiltRadians);
    const auto nearDepth=distance-fit.radius*std::cos(tiltRadians)-fit.height*0.5*std::sin(tiltRadians);
    const auto focal=nearDepth*std::min(width*0.46/fit.radius,height*0.42/halfHeight);
    const InspectionCamera camera{matrix,{-center.x,distance-center.y,-center.z},
        bounds.left+width/2+panX_,bounds.top+height*0.5+panY_,focal*zoom_*homeDepth_/depth_};
    BriefingRaster raster(output,bounds,scale);
    drawModel(raster,frame.palette,camera,lod,inspectionPose(mesh,model.type,poseSeconds_));
    if (companion) { drawModel(raster,frame.palette,camera,*companion,model.referenceSelectors); }
    overlay.label(assets.titleFont,bounds.left+3,bounds.top+3,briefingPreview(model.page)->name);
    const auto buttonLeft=bounds.right-expandWidth+1;
    overlay.bar(buttonLeft,bounds.top,expandWidth,expandHeight);
    overlay.label(assets.scoreFont,buttonLeft+(expanded_ ? 11 : 6),bounds.top+3,expanded_ ? "BACK" : "EXPAND");
    if (expanded_) {
        overlay.bar(0,186,320,14);
        overlay.label(assets.scoreFont,8,190,"Drag: turn   Right: pan   Wheel: zoom   Space: spin   Tab: back");
    }
    if (!dragging()) { overlay.bitmap(assets.artGroups.at(0).at(0),cursor.x,cursor.y); }
}
} // namespace stellar7
