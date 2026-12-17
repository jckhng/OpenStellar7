#pragma once

#include "enhanced_options.hpp"
#include "enhanced_view.hpp"
#include <cstdint>
#include <vector>

namespace stellar7 {
struct GameplayAssets;

namespace enhancedPanel {
enum class Page { home, display, camera, effects, audio, keyboard, gamepad, padButtons };
enum class Control {
    fullscreen,aspect,scaling,filter,resolution,displayRate,speed,
    controller,deadzone,buttons,volume,mute,view,chaseDistance,chaseHeight,
    cockpitStyle,groundDetail,localLights
};
constexpr std::size_t columns=2,buttons=6,gridBack=buttons,speed=gridBack+1;
constexpr std::size_t defaults=enhancedActionCount,bindingRows=(enhancedActionCount+1)/columns;
constexpr int trackLeft=119,trackWidth=80;
constexpr int minusX=154,plusX=243,sliderStart=minusX+20,sliderWidth=plusX-sliderStart-5;
constexpr std::size_t buttonSetup=2;
struct Range {int minimum,maximum,step;};
constexpr Range sliderRange(Control control) {
    switch(control) {
    case Control::chaseDistance:return {ChaseOptions::minimumDistance,ChaseOptions::maximumDistance,ChaseOptions::distanceStep};
    case Control::chaseHeight:return {ChaseOptions::minimumHeight,ChaseOptions::maximumHeight,ChaseOptions::heightStep};
    case Control::deadzone:return {5,95,5};
    case Control::volume:return {0,100,5};
    default:return {0,0,0};
    }
}
constexpr std::array<Page,buttons> categories{Page::display,Page::camera,Page::effects,
    Page::audio,Page::keyboard,Page::gamepad};
constexpr bool grid(Page page) {return page==Page::home||page==Page::display;}
constexpr bool bindings(Page page) {return page==Page::keyboard||page==Page::padButtons;}
constexpr std::size_t backIndex(Page page) {
    if(grid(page)) {return gridBack;}
    if(bindings(page)) {return defaults+1;}
    return page==Page::audio?2:3;
}
Control controlAt(Page page,std::size_t item);
int sliderValue(Control control,const EnhancedOptions& options);
struct Bounds {int x,y,w,h;};
constexpr Bounds bounds(Page page,std::size_t item) {
    if(item==backIndex(page)) {return {102,159,116,24};}
    if(bindings(page)) {
        return {46+116*static_cast<int>(item/bindingRows),59+12*static_cast<int>(item%bindingRows),112,12};
    }
    if(!grid(page)) {
        const int y=page==Page::audio?78+40*static_cast<int>(item):72+29*static_cast<int>(item);
        return {51,y,218,24};
    }
    if(item==speed) {return {100,38,120,29};}
    return {42+118*static_cast<int>(item%columns),72+29*static_cast<int>(item/columns),116,24};
}

struct Pointer {int x,y;};
using Pixels=std::array<std::uint32_t,320*200>;
struct State {
    Page page=Page::home;
    std::size_t focus=0;
    bool capturing=false,confirmReset=false;
};
class Painter {
public:
    void draw(Pixels& pixels,const GameplayAssets& assets,const State& state,
        const EnhancedOptions& options,EnhancedView view,const std::string& notice);
    void pointer(Pixels& pixels,const GameplayAssets& assets,Pointer position) const;
private:
    std::vector<std::uint32_t> backdrop_,cached_;
    std::array<std::string,defaults+1> values_;
    std::string notice_;
    std::size_t focus_=0;
    Page page_=Page::home;
};
} //namespace enhancedPanel
} //namespace stellar7
