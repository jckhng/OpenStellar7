#include "enhanced_panel.hpp"
#include "enhanced_runtime.hpp"
#include <cctype>
#include "playable_menu_pages.hpp"
#include "stellar7/gameplay.hpp"
#include "stellar7/indexed_render.hpp"
#include "stellar7/native_game_rate.hpp"
#include "stellar7/ui_bitmap_work.hpp"
#include "stellar7/ui_text_work.hpp"

namespace stellar7::enhancedPanel {
Control controlAt(Page page,std::size_t item) {
    switch(page) {
    case Page::home:return Control::speed;
    case Page::display:{
        constexpr std::array<Control,buttons> display{Control::fullscreen,Control::aspect,Control::scaling,
            Control::filter,Control::resolution,Control::displayRate};
        return display.at(item);
    }
    case Page::camera:{
        constexpr std::array<Control,3> camera{Control::view,Control::chaseDistance,Control::chaseHeight};
        return camera.at(item);
    }
    case Page::effects:{
        constexpr std::array<Control,3> effects{Control::cockpitStyle,Control::groundDetail,Control::localLights};
        return effects.at(item);
    }
    case Page::audio:return item==0?Control::volume:Control::mute;
    case Page::gamepad:{
        constexpr std::array<Control,3> gamepad{Control::controller,Control::deadzone,Control::buttons};
        return gamepad.at(item);
    }
    default:throw std::logic_error("No adjustable setting on this page");
    }
}

int sliderValue(Control control,const EnhancedOptions& options) {
    switch(control) {
    case Control::volume:return options.volume;
    case Control::deadzone:return options.deadzone;
    case Control::chaseDistance:return options.camera.distance;
    case Control::chaseHeight:return options.camera.height;
    default:return 0;
    }
}

namespace {
constexpr std::uint16_t pageAddress=0xa000;
constexpr Viewport screen{0,319,0,199};
constexpr std::uint8_t light=128,lavender=135,edge=147,ink=156,navy=157,red=239;
constexpr std::array<const char*,8> titles{"E N H A N C E D","D I S P L A Y","C A M E R A","E F F E C T S",
    "A U D I O","K E Y B O A R D","G A M E P A D","B U T T O N S"};
constexpr std::array<const char*,buttons> categoryNames{"DISPLAY","CAMERA","EFFECTS","AUDIO","KEYBOARD","GAMEPAD"};
constexpr std::array<const char*,enhancedActionCount> actions{"LEFT","RIGHT","FORWARD","REVERSE","FIRE","ACTIVATE",
    "CYCLE","DECOY","BOMB","JUMP","SHIELD","SCANNER","CANNON","TURBO","PREFS"};
struct Setting {const char* name;const char* hint;};
constexpr Setting settingInfo(Control control) {
    switch(control) {
    case Control::fullscreen:return {"FULLSCREEN","FULL SCREEN OR WINDOW"};
    case Control::aspect:return {"ASPECT","DOS DISPLAY OR SQUARE PIXELS"};
    case Control::scaling:return {"SCALING","FIT WINDOW OR INTEGER SCALE"};
    case Control::filter:return {"FILTER","SHARP OR SMOOTH PIXELS"};
    case Control::resolution:return {"WORLD","3D WORLD RESOLUTION"};
    case Control::displayRate:return {"FRAME RATE","DISPLAY ONLY - SAME GAME SPEED"};
    case Control::view:return {"VIEW","COCKPIT OR CHASE VIEW"};
    case Control::chaseDistance:return {"DISTANCE","CHASE CAMERA DISTANCE"};
    case Control::chaseHeight:return {"HEIGHT","CHASE CAMERA HEIGHT"};
    case Control::cockpitStyle:return {"COCKPIT","ORIGINAL OR 3D COCKPIT"};
    case Control::groundDetail:return {"GROUND DETAIL","SHOW LANDSCAPE DETAIL"};
    case Control::localLights:return {"EXPLOSION LIGHTS","LIGHT NEARBY SURFACES"};
    case Control::volume:return {"VOLUME","MASTER VOLUME"};
    case Control::mute:return {"MUTE","MUTE ALL AUDIO"};
    case Control::controller:return {"INPUT MODE","MODERN PAD OR DOS JOYSTICK"};
    case Control::deadzone:return {"DEAD ZONE","IGNORE SMALL STICK MOVEMENTS"};
    case Control::buttons:return {"BUTTONS","ASSIGN GAMEPAD BUTTONS"};
    default:throw std::logic_error("Missing panel setting");
    }
}
using Values=std::array<std::string,defaults+1>;

std::uint32_t argb(const Rgb& color) {
    return 0xff000000U|(color.red<<16)|(color.green<<8)|color.blue;
}
ProjectedPoint point(int x,int y) {
    return {static_cast<std::int16_t>(x),static_cast<std::int16_t>(y)};
}

class Canvas {
public:
    Canvas(Pixels& pixels,const GameplayAssets& assets)
        :pixels_(pixels),assets_(assets),art_(assets.artGroups.at(0)) {}

    void frame() {
        for(int y=0,x=0;y<200;y+=2,x+=3) {
            for(int offset=x-524;offset<320;offset+=262) {
                if(offset>-264) {bitmap(20,offset,y);}
            }
        }
        apply(dialogPanelPageEffects(art_.at(12),{35,5,250,186},pageAddress));
        bitmap(14,52,15);
        for(int tile=0;tile<8;++tile) {bitmap(23,76+21*tile,15);}
        apply(uiMirroredBitmapOperations(art_.at(14),{244,15},screen,pageAddress).effects);
    }
    void title(std::string_view label) {
        text(assets_.titleFont,UiFontLayout::fixed,label,160,22,light);
        text(assets_.titleFont,UiFontLayout::fixed,label,161,23,ink);
    }
    void button(Page page,std::size_t item,std::string_view label,bool active) {
        const auto box=bounds(page,item);
        apply(dialogButtonEffects(art_,assets_.titleFont,label,point(box.x,box.y),DialogButton::single,
            active?MenuWidgetState::pressed:MenuWidgetState::released,pageAddress));
    }
    void slider(unsigned rate,std::string_view label,bool active) {
        const auto box=bounds(Page::home,speed);
        bitmap(17,box.x,box.y);
        if(active) {bitmap(11,114,52);bitmap(11,199,52);}
        fill(118,43,85,6,141);
        fill(125,49,71,8,navy);
        const auto tick=std::find(nativeGameRates.begin(),nativeGameRates.end(),rate)-nativeGameRates.begin();
        const int handle=static_cast<int>(tick)*trackWidth/static_cast<int>(nativeGameRates.size()-1);
        for(int x=2;x<84;x+=2) {fill(118+x,44,1,4,x<=handle+2?red:edge);}
        bitmap(24,118+handle,42);
        caption(label,160,51,active?light:lavender);
    }
    void setting(std::size_t item,std::string_view value,bool active) {
        const auto box=bounds(Page::display,item);
        const int x=box.x,y=box.y;
        bitmap(25,x,y);
        if(active) {bitmap(11,x+106,y+8);bitmap(26,x+10,y+5);}
        const auto control=controlAt(Page::display,item);
        icon(control,x+13,y+7,active);
        fill(x+31,y+3,72,17,navy);
        fill(x+31,y+4,72,16,lavender);
        fill(x+31,y+4,72,15,edge);
        fill(x+32,y+5,70,14,0);
        caption(settingInfo(control).name,x+67,y+6,active?light:lavender);
        caption(value,x+67,y+13,red);
    }
    void row(Page page,std::size_t item,const std::string& value,bool active,int level) {
        const auto box=bounds(page,item);
        const int x=box.x,y=box.y;
        const auto control=controlAt(page,item);
        // Stretch only the dark field between the original keycap and lamp.
        const auto& base=art_.at(25);
        if(base.width!=120||base.height!=29) {throw std::invalid_argument("Unexpected options button dimensions");}
        for(int row=0;row<base.height;++row) {
            for(int column=0;column<220;++column) {
                const int source=column<30?column:column<130?30:column-100;
                const auto color=base.pixels.at(row*base.width+source);
                if(color) {pixels_[(row+y)*320+column+x]=argb(assets_.uiPalette.at(color));}
            }
        }
        fill(x+30,y+3,174,17,navy);
        if(active) {bitmap(11,x+206,y+8);bitmap(26,x+10,y+5);}
        icon(control,x+12,y+7,active);
        const auto label=settingInfo(control).name;
        if(sliderRange(control).step) {
            field(x+31,y+4,68,16);
            caption(label,x+65,y+6,active?light:lavender);
            caption(value,x+65,y+13,red);
            stepKey(minusX,y+5,"-");
            stepKey(plusX,y+5,"+");
            constexpr int start=sliderStart,width=sliderWidth;
            fill(start-1,y+8,width+3,8,edge);
            fill(start,y+9,width+1,6,0);
            const int offset=level*width/100;
            for(int tick=0;tick<=width;tick+=2) {fill(start+tick,y+10,1,4,tick<=offset?red:edge);}
            bitmap(24,start+offset-2,y+8);
        } else {
            field(x+31,y+5,171,14);
            caption(label,x+79,y+9,active?light:lavender);
            fill(x+131,y+7,1,10,edge);
            caption(value,x+167,y+9,red);
        }
    }
    void assignment(Page page,std::size_t item,std::string value,bool active) {
        const auto box=bounds(page,item);
        const int x=box.x,y=box.y;
        if(item%bindingRows==0) {field(x-1,y-1,box.w+2,12*bindingRows+2);}
        fill(x,y,box.w,11,active?edge:navy);
        if(active) {bitmap(11,x+1,y+2);}
        const auto color=active?light:lavender;
        if(item==defaults) {caption(value,x+56,y+3,color);return;}
        caption(actions.at(item),x+32,y+3,color);
        fill(x+56,y+1,55,9,0);
        while(!value.empty()&&uiTextWidthOperations(assets_.scoreFont,UiFontLayout::proportional,value).width>53) {
            value.pop_back();
        }
        caption(value,x+84,y+3,red);
    }
    void inset(std::string_view label,int y) {
        fill(51,y,218,14,light);
        fill(51,y,217,13,edge);
        fill(52,y+1,216,12,navy);
        while(!label.empty()&&uiTextWidthOperations(assets_.scoreFont,UiFontLayout::proportional,label).width>210) {
            label.remove_suffix(1);
        }
        caption(label,160,y+4,light);
    }
private:
    void field(int x,int y,int w,int h) {
        fill(x,y,w,h,lavender);
        fill(x,y,w,h-1,edge);
        fill(x+1,y+1,w-2,h-2,0);
    }
    void stepKey(int x,int y,std::string_view label) {
        fill(x,y,14,14,edge);
        fill(x,y,13,13,light);
        fill(x+1,y+1,12,12,lavender);
        caption(label,x+7,y+4,ink);
    }
    void icon(Control control,int x,int y,bool active) {
        // Nine rows per keycap. Offset the highlight one pixel, like the title lettering.
        using Glyph=std::array<unsigned,9>;
        const auto glyph=[&]() -> Glyph {
            switch(control) {
            case Control::fullscreen:return {0xf0f,0x801,0x801,0x000,0x000,0x000,0x801,0x801,0xf0f};
            case Control::aspect:return {0x000,0xfff,0x801,0x801,0x801,0x801,0x801,0xfff,0x000};
            case Control::scaling:return {0x03f,0x003,0x005,0x009,0xf90,0x890,0x880,0x880,0xf80};
            case Control::filter:return {0xccc,0xccc,0x000,0x333,0x333,0x000,0xccc,0xccc,0x000};
            case Control::resolution:return {0x0f0,0x30c,0xc03,0xb0d,0x8f1,0x841,0xc43,0x34c,0x0f0};
            case Control::displayRate:return {0x000,0x040,0x0a0,0x0a0,0xf1f,0x500,0x500,0x200,0x000};
            case Control::view:return {0x000,0x0f0,0x30c,0x462,0x8f1,0x462,0x30c,0x0f0,0x000};
            case Control::chaseDistance:return {0x000,0x000,0x204,0x402,0xfff,0x402,0x204,0x000,0x000};
            case Control::chaseHeight:return {0x060,0x0f0,0x168,0x060,0x060,0x060,0x168,0x0f0,0x060};
            case Control::cockpitStyle:return {0x0f0,0x108,0x204,0x402,0x402,0x801,0x9f9,0x666,0x3fc};
            case Control::groundDetail:return {0x000,0x000,0xfff,0x168,0x264,0xfff,0x462,0x861,0xfff};
            case Control::localLights:return {0x060,0x462,0x204,0x0f0,0xf9f,0x0f0,0x204,0x462,0x060};
            case Control::volume:return {0x040,0x0c2,0x141,0xf49,0x84a,0xf49,0x141,0x0c2,0x040};
            case Control::mute:return {0x040,0x0c0,0x151,0xf4a,0x844,0xf4a,0x151,0x0c0,0x040};
            case Control::controller:return {0x000,0x7fe,0x801,0xa09,0xf01,0xa05,0x8f1,0x906,0x600};
            case Control::deadzone:return {0x0f0,0x108,0x204,0x264,0x2f4,0x264,0x204,0x108,0x0f0};
            case Control::buttons:return {0x060,0x090,0x060,0x606,0x909,0x606,0x060,0x090,0x060};
            default:return {};
            }
        }();
        for(int pass=0;pass<2;++pass) {
            for(int row=0;row<9;++row) {
                for(int col=0;col<12;++col) {
                    if(glyph[row]&(0x800>>col)) {
                        fill(x+col+pass,y+row+pass,1,1,pass?ink:active?light:lavender);
                    }
                }
            }
        }
    }
    void apply(const std::vector<IndexedPageEffect>& effects) {
        for(const auto& effect:effects) {
            const auto& write=std::get<RadarPixelWrite>(effect);
            pixels_.at(write.point.y*320+write.point.x)=argb(assets_.uiPalette.at(write.color));
        }
    }
    void bitmap(std::size_t id,int x,int y) {
        apply(uiBitmapOperations(art_.at(id),point(x,y),screen,pageAddress).effects);
    }
    void fill(int x,int y,int width,int height,std::uint8_t color) {
        for(int row=y;row<y+height;++row) {
            std::fill_n(pixels_.begin()+320*row+x,width,argb(assets_.uiPalette.at(color)));
        }
    }
    void caption(std::string_view label,int center,int y,std::uint8_t color) {
        text(assets_.scoreFont,UiFontLayout::proportional,label,center,y,color);
    }
    void text(const BitmapFont& font,UiFontLayout layout,std::string_view label,int center,int y,std::uint8_t color) {
        const int width=uiTextWidthOperations(font,layout,label).width;
        apply(uiTextOperations(font,layout,label,point(center-width/2,y),color,pageAddress,screen).effects);
    }
    Pixels& pixels_;
    const GameplayAssets& assets_;
    const std::vector<IndexedBitmap>& art_;
};

std::string bindingName(std::string name) {
    if(name=="none") {return "-";}
    if(name=="leftshoulder") {return "LB";}
    if(name=="rightshoulder") {return "RB";}
    if(name=="leftstick") {return "L STICK";}
    if(name=="rightstick") {return "R STICK";}
    if(name.substr(0,2)=="dp") {name="D-"+name.substr(2);}
    for(auto& character:name) {
        const auto byte=static_cast<unsigned char>(character);
        character=byte>=32&&byte<127?static_cast<char>(std::toupper(byte)):'?';
    }
    return name;
}
Values labels(const State& state,const EnhancedOptions& options,EnhancedView view) {
    const auto onOff=[](bool enabled) {return enabled?"ON":"OFF";};
    switch(state.page) {
    case Page::home:
        return {options.gameRate?"SPEED "+std::to_string(options.gameRate)+"/S":"SPEED NATIVE"};
    case Page::display:
        return {onOff(options.fullscreen),options.aspect==EnhancedAspect::display4by3?"DOS 4:3":"SQUARE 8:5",
            options.scaling==EnhancedScaling::fit?"FIT WINDOW":"INTEGER",
            options.filter==EnhancedFilter::sharp?"SHARP":"SMOOTH",
            std::to_string(320*options.renderScale)+" X "+std::to_string(200*options.renderScale),
            options.presentationRate?std::to_string(options.presentationRate)+" HZ":"SOURCE"};
    case Page::camera:
        return {view==EnhancedView::cockpit?"COCKPIT":"CHASE",
            std::to_string(options.camera.distance),std::to_string(options.camera.height)};
    case Page::effects:
        if(!enhancedXrScale()&&enhancedGraphics()==EnhancedGraphics::cpu) {return {"GL ONLY","GL ONLY","GL ONLY"};}
        return {enhancedXrScale()?"3D XR":options.scene.cockpit==CockpitStyle::spatial?"3D":"ORIGINAL",
            onOff(options.scene.groundDetail),onOff(options.scene.localLights)};
    case Page::audio:return {std::to_string(options.volume)+"%",onOff(options.muted)};
    case Page::gamepad:
        return {!enhancedControllersEnabled()?"DISABLED":options.controller==EnhancedController::modern?"MODERN":
            options.controller==EnhancedController::original?"ORIGINAL":"OFF",std::to_string(options.deadzone)+"%","ASSIGN"};
    case Page::keyboard:
    case Page::padButtons:{
        Values result;
        for(std::size_t i=0;i<enhancedActionCount;++i) {
            const auto& entry=options.bindings[i];
            result[i]=state.capturing&&i==state.focus?"...":bindingName(state.page==Page::keyboard?entry.key:entry.button);
        }
        result[defaults]=state.confirmReset?"CONFIRM RESET":"DEFAULTS";
        return result;
    }
    }
    throw std::logic_error("Invalid panel page");
}
int sliderLevel(Control control,const EnhancedOptions& options) {
    const auto range=sliderRange(control);
    if(!range.step) {return 0;}
    return (sliderValue(control,options)-range.minimum)*100/(range.maximum-range.minimum);
}
std::string hint(const State& state,const Values& values) {
    const auto page=state.page;
    if(state.focus==backIndex(page)) {return page==Page::padButtons?"RETURN TO GAMEPAD":"RETURN TO ENHANCED";}
    if(bindings(page)) {
        if(state.confirmReset) {return "CONFIRM DEFAULTS OR ESC TO CANCEL";}
        if(state.focus==defaults) {return page==Page::keyboard?"RESTORE KEYBOARD ONLY":"RESTORE GAMEPAD BUTTONS ONLY";}
        if(values[state.focus].size()>8) {return std::string(actions[state.focus])+" - "+values[state.focus];}
        if(state.focus==static_cast<std::size_t>(EnhancedAction::menu)&&page==Page::keyboard) {
            return "F10 ALWAYS OPENS PREFERENCES";
        }
        return page==Page::keyboard?"ENTER TO SET - DEL TO CLEAR":"A TO SET - Y TO CLEAR";
    }
    if(page==Page::effects&&state.focus==0&&values.front()=="3D XR") {return "OPENXR USES THE 3D COCKPIT";}
    if(page==Page::effects&&values.front()=="GL ONLY") {return "REQUIRES OPENGL OR OPENXR";}
    if(page==Page::gamepad&&state.focus==0&&!enhancedControllersEnabled()) {return "CONTROLLER INPUT DISABLED";}
    return settingInfo(controlAt(page,state.focus)).hint;
}
} //namespace

void Painter::draw(Pixels& pixels,const GameplayAssets& assets,const State& state,
    const EnhancedOptions& options,EnhancedView view,const std::string& notice) {
    const auto page=state.page;
    const auto focus=state.focus;
    const auto values=labels(state,options,view);
    // The paused host redraws continuously. Only rebuild the indexed artwork when a control changes.
    if(!cached_.empty()&&page_==page&&focus_==focus&&values_==values&&notice_==notice) {
        std::copy(cached_.begin(),cached_.end(),pixels.begin());
        return;
    }
    Canvas canvas(pixels,assets);
    if(backdrop_.empty()) {
        pixels.fill(0xff000000U);
        canvas.frame();
        backdrop_.assign(pixels.begin(),pixels.end());
    } else {std::copy(backdrop_.begin(),backdrop_.end(),pixels.begin());}
    const bool home=page==Page::home;
    canvas.title(titles.at(static_cast<std::size_t>(page)));
    if(home) {canvas.slider(options.gameRate,values.front(),focus==speed);}
    else {canvas.inset(notice.empty()?hint(state,values):notice,bindings(page)?40:46);}
    const auto back=backIndex(page);
    for(std::size_t item=0;item<back;++item) {
        if(home) {canvas.button(page,item,categoryNames[item],focus==item);}
        else if(page==Page::display) {canvas.setting(item,values[item],focus==item);}
        else if(bindings(page)) {canvas.assignment(page,item,values[item],focus==item);}
        else {canvas.row(page,item,values[item],focus==item,sliderLevel(controlAt(page,item),options));}
    }
    canvas.button(page,back,home?"RESUME":state.capturing||state.confirmReset?"CANCEL":"BACK",focus==back);
    if(home&&!notice.empty()) {canvas.inset(notice,184);}
    cached_.assign(pixels.begin(),pixels.end());
    page_=page;focus_=focus;values_=values;notice_=notice;
}

void Painter::pointer(Pixels& pixels,const GameplayAssets& assets,Pointer position) const {
    const auto& cursor=assets.artGroups.at(0).at(0);
    for(int y=0;y<cursor.height&&position.y+y<200;++y) {
        for(int x=0;x<cursor.width&&position.x+x<320;++x) {
            const auto index=cursor.pixels.at(y*cursor.width+x);
            if(index) {pixels[(position.y+y)*320+position.x+x]=argb(assets.uiPalette.at(index));}
        }
    }
}
} //namespace stellar7::enhancedPanel
