#pragma once

#include "stellar7/level1.hpp"
#include "stellar7/resource_codec.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace stellar7 {
// Inspecting from above exposes interleaved parts that a single depth per
// model group cannot order. Interpolate reciprocal depth across each span.
class BriefingRaster {
public:
    BriefingRaster(std::vector<std::uint32_t>& pixels, Viewport bounds, unsigned scale)
        : pixels_(pixels), scale_(scale), left_(bounds.left*scale), top_(bounds.top*scale),
          width_((bounds.right-bounds.left+1)*scale), height_((bounds.bottom-bounds.top+1)*scale),
          depth_(width_*height_) {}

    void project(double x, double y, double distance) {
        vertices_.push_back({(x+0.5)*scale_,(y+0.5)*scale_,1.0/distance});
    }
    enum class Style { solid, outline };
    void draw(Rgb color, double light, Style style) {
        const auto channel=[&](unsigned value) { return static_cast<std::uint32_t>(std::lround(value*light)); };
        ink_=0xff000000u|(channel(color.red)<<16)|(channel(color.green)<<8)|channel(color.blue);
        if (style==Style::solid && vertices_.size()>=3) {
            fill();
        } else {
            const auto count=vertices_.size()==2 ? 1 : vertices_.size();
            for (std::size_t i=0;i<count;++i) { line(vertices_[i],vertices_[(i+1)%vertices_.size()]); }
        }
        vertices_.clear();
    }

private:
    struct Vertex { double x,y,inverse; };
    void pixel(int x, int y, double inverse) {
        auto& old=depth_[(y-top_)*width_+x-left_];
        if (inverse<old) { return; }
        old=inverse;
        pixels_[y*320*scale_+x]=ink_;
    }
    void line(Vertex a, Vertex b) {
        const auto steps=std::max(1,int(std::ceil(std::max(std::abs(b.x-a.x),std::abs(b.y-a.y)))));
        for (int i=0;i<=steps;++i) {
            const double t=double(i)/steps;
            const auto x=int(std::floor(a.x+t*(b.x-a.x))),y=int(std::floor(a.y+t*(b.y-a.y)));
            if (x>=left_ && x<left_+width_ && y>=top_ && y<top_+height_) {
                pixel(x,y,a.inverse+t*(b.inverse-a.inverse));
            }
        }
    }
    void fill() {
        const auto limits=std::minmax_element(vertices_.begin(),vertices_.end(),
            [](Vertex a,Vertex b) { return a.y<b.y; });
        const int first=std::max(top_,int(std::ceil(limits.first->y-0.5)));
        const int end=std::min(top_+height_,int(std::ceil(limits.second->y-0.5)));
        for (int y=first;y<end;++y) {
            const auto scan=y+0.5;
            edges_.clear();
            auto a=vertices_.back();
            for (const auto b:vertices_) {
                if ((a.y<=scan)!=(b.y<=scan)) {
                    const auto t=(scan-a.y)/(b.y-a.y);
                    edges_.push_back({a.x+t*(b.x-a.x),scan,a.inverse+t*(b.inverse-a.inverse)});
                }
                a=b;
            }
            std::sort(edges_.begin(),edges_.end(),[](Vertex l,Vertex r) { return l.x<r.x; });
            for (std::size_t i=1;i<edges_.size();i+=2) {
                const auto l=edges_[i-1],r=edges_[i];
                const auto start=std::max(left_,int(std::ceil(l.x-0.5)));
                const auto stop=std::min(left_+width_,int(std::ceil(r.x-0.5)));
                if (start>=stop) { continue; }
                const auto slope=(r.inverse-l.inverse)/(r.x-l.x);
                for (int x=start;x<stop;++x) { pixel(x,y,l.inverse+(x+0.5-l.x)*slope); }
            }
        }
    }
    std::vector<std::uint32_t>& pixels_;
    int scale_,left_,top_,width_,height_;
    std::vector<double> depth_;
    std::uint32_t ink_=0;
    std::vector<Vertex> vertices_,edges_;
};
} // namespace stellar7
