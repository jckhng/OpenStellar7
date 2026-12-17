#include "enhanced_sdl.hpp"
#include "enhanced_runtime.hpp"
#include "enhanced_diagnostics.hpp"
#include "stellar7/native_game_rate.hpp"
#include <iostream>

namespace stellar7 {
namespace {
using enhancedPanel::Control;
constexpr Uint64 repeatDelayMilliseconds=300,repeatIntervalMilliseconds=100;
constexpr int displayWidth=320,displayHeight=240,sourceHeight=200;
bool reserved(SDL_Scancode key) {
    return key==SDL_SCANCODE_F10||key==SDL_SCANCODE_F6||key==SDL_SCANCODE_F7||key==SDL_SCANCODE_F8
        ||key==SDL_SCANCODE_F11||key==SDL_SCANCODE_F12;
}
bool fixedGameplayKey(SDL_Scancode key) {
    return key==SDL_SCANCODE_ESCAPE||key==SDL_SCANCODE_P||key==SDL_SCANCODE_Q
        ||key==SDL_SCANCODE_Z||key==SDL_SCANCODE_F2;
}
bool allowedKey(std::size_t action,SDL_Scancode key) {
    if(reserved(key)||fixedGameplayKey(key)) {return false;}
    constexpr std::array<SDL_Scancode,4> arrows{SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN};
    for(std::size_t index=0;index<arrows.size();++index) {
        if(key==arrows[index]&&action!=index) {return false;}
    }
    return true;
}
void migrateLegacyKeys(EnhancedOptions& options) {
    auto& reverse=options.bindings[static_cast<std::size_t>(EnhancedAction::reverse)].key;
    auto& cannon=options.bindings[static_cast<std::size_t>(EnhancedAction::superPrimary)].key;
    const auto& menu=options.bindings[static_cast<std::size_t>(EnhancedAction::menu)].key;
    // Old and current profiles share a format. Escape identifies the former default layout.
    if(menu=="Escape"&&reverse=="S"&&cannon=="X") {
        reverse="Down";
        cannon="S";
    }
}
}
EnhancedSdl::EnhancedSdl(std::filesystem::path path,const unsigned gameRate)
    :store_(std::move(path)) {
    try {options_=store_.load();migrateLegacyKeys(options_);validateBindings();}
    catch(const std::exception& error) {
        std::cerr<<"Enhanced options: "<<error.what()<<'\n';options_=EnhancedOptions{};
        validateBindings();loaded_=false;message_="OPTIONS NOT LOADED - USING DEFAULTS";
    }
    safeMode_=enhancedSafeMode();
    if(safeMode_) {
        options_.fullscreen=false;options_.width=960;options_.height=720;
        options_.controller=EnhancedController::off;options_.renderScale=2;options_.presentationRate=60;
    }
    if(enhancedGamepadMode()&&!safeMode_) {options_.fullscreen=false;options_.controller=EnhancedController::modern;}
    if(!enhancedControllersEnabled()) {options_.controller=EnhancedController::off;}
    options_.gameRate=gameRate;filterHint();
    if(!enhancedControllersEnabled()) {enhancedHostTrace("controller initialization disabled");}
    else {enhancedHostTrace("opening controller");openController();enhancedHostTrace("controller ready");}
}
EnhancedSdl::~EnhancedSdl() {closeController();}
void EnhancedSdl::validateBindings() {
    for(std::size_t index=0;index<enhancedActionCount;++index) {
        auto& value=options_.bindings[index];
        keys_[index]=value.key=="none"?SDL_SCANCODE_UNKNOWN:SDL_GetScancodeFromName(value.key.c_str());
        if(fixedGameplayKey(keys_[index])) {
            // Older profiles could assign these keys, including Escape for Menu.
            // Clear only the conflicts so the rest of the profile still loads.
            keys_[index]=SDL_SCANCODE_UNKNOWN;
            value.key="none";
        }
        bindings_[index]=value.button=="none"?SDL_CONTROLLER_BUTTON_INVALID:SDL_GameControllerGetButtonFromString(value.button.c_str());
        if((keys_[index]==SDL_SCANCODE_UNKNOWN&&value.key!="none")||!allowedKey(index,keys_[index])
            ||(bindings_[index]==SDL_CONTROLLER_BUTTON_INVALID&&value.button!="none")) {
            throw std::invalid_argument("Invalid enhanced binding: "+std::string(enhancedActionNames[index]));
        }
        for(std::size_t other=0;other<index;++other) {
            if((keys_[index]!=SDL_SCANCODE_UNKNOWN&&keys_[index]==keys_[other])
                ||(bindings_[index]!=SDL_CONTROLLER_BUTTON_INVALID&&bindings_[index]==bindings_[other])) {
                throw std::invalid_argument("Duplicate enhanced control binding");
            }
        }
    }
}
void EnhancedSdl::filterHint() const {SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,options_.filter==EnhancedFilter::sharp?"0":"1");}
void EnhancedSdl::attach(SDL_Window* window) {
    filterHint();
    SDL_SetWindowMinimumSize(window,displayWidth,sourceHeight);
    if(options_.fullscreen) {fullscreen(window,true);}
}
void EnhancedSdl::fullscreen(SDL_Window* window,const bool enabled) {
    if((safeMode_||enhancedGamepadMode())&&enabled) {message_="THIS MODE USES A WINDOW";return;}
    if(!options_.fullscreen&&enabled) {SDL_GetWindowSize(window,&options_.width,&options_.height);}
    const auto result=enhancedHostCall("SDL_SetWindowFullscreen",[&] {
        return SDL_SetWindowFullscreen(window,enabled?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
    });
    if(result!=0) {
        options_.fullscreen=(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN_DESKTOP)!=0;
        message_="FULLSCREEN UNAVAILABLE";std::cerr<<SDL_GetError()<<'\n';return;
    }
    options_.fullscreen=enabled;
    if(!enabled) {SDL_SetWindowSize(window,options_.width,options_.height);}
}
SDL_Rect EnhancedSdl::viewport(SDL_Renderer* renderer,SDL_Window* window) const {
    int width=0,height=0;
    if(renderer) {sdlHost::check(SDL_GetRendererOutputSize(renderer,&width,&height),"SDL_GetRendererOutputSize");}
    else if(window) {SDL_GL_GetDrawableSize(window,&width,&height);}
    const int targetHeight=options_.aspect==EnhancedAspect::display4by3?displayHeight:sourceHeight;
    auto scale=std::min(static_cast<double>(width)/displayWidth,static_cast<double>(height)/targetHeight);
    if(options_.scaling==EnhancedScaling::integer&&scale>=1) {scale=static_cast<int>(scale);}
    const int w=static_cast<int>(displayWidth*scale),h=static_cast<int>(targetHeight*scale);
    return {(width-w)/2,(height-h)/2,w,h};
}
void EnhancedSdl::pointer(SDL_Window* window,SDL_Renderer* renderer,float& x,float& y) const {
    int width=0,height=0,outputWidth=0,outputHeight=0;SDL_GetWindowSize(window,&width,&height);
    if(renderer) {sdlHost::check(SDL_GetRendererOutputSize(renderer,&outputWidth,&outputHeight),"SDL_GetRendererOutputSize");}
    else {SDL_GL_GetDrawableSize(window,&outputWidth,&outputHeight);}
    const auto bounds=viewport(renderer,window);
    if(width<=0||height<=0||bounds.w<=0||bounds.h<=0) {x=-1;y=-1;return;}
    x=(x*outputWidth/width-bounds.x)*displayWidth/bounds.w;
    y=(y*outputHeight/height-bounds.y)*sourceHeight/bounds.h;
}
void EnhancedSdl::warp(SDL_Window* window,SDL_Renderer* renderer,float x,float y) const {
    int width=0,height=0,outputWidth=0,outputHeight=0;SDL_GetWindowSize(window,&width,&height);
    if(renderer) {sdlHost::check(SDL_GetRendererOutputSize(renderer,&outputWidth,&outputHeight),"SDL_GetRendererOutputSize");}
    else {SDL_GL_GetDrawableSize(window,&outputWidth,&outputHeight);}
    if(outputWidth<=0||outputHeight<=0) {return;}
    const auto bounds=viewport(renderer,window);
    SDL_WarpMouseInWindow(window,static_cast<int>((bounds.x+x*bounds.w/displayWidth)*width/outputWidth),
        static_cast<int>((bounds.y+y*bounds.h/sourceHeight)*height/outputHeight));
}
void EnhancedSdl::save(SDL_Window* window) {
    if(safeMode_||enhancedHostOverrides()) {return;}
    if(!loaded_&&!dirty_) {return;}
    if(!options_.fullscreen) {
        SDL_GetWindowSize(window,&options_.width,&options_.height);
        options_.width=std::clamp(options_.width,320,7680);options_.height=std::clamp(options_.height,200,4320);
    }
    try {store_.save(options_);loaded_=true;dirty_=false;}
    catch(const std::exception& error) {message_="OPTIONS NOT SAVED";std::cerr<<error.what()<<'\n';}
}
void EnhancedSdl::rate(const unsigned value,SDL_Window* window) {options_.gameRate=value;dirty_=true;save(window);}
void EnhancedSdl::setSlider(Control control,int value,SDL_Window* window) {
    const auto range=enhancedPanel::sliderRange(control);
    value=std::clamp(value,range.minimum,range.maximum);
    switch(control) {
    case Control::deadzone:options_.deadzone=value;break;
    case Control::volume:options_.volume=value;options_.muted=false;break;
    case Control::chaseDistance:options_.camera.distance=value;break;
    case Control::chaseHeight:options_.camera.height=value;break;
    default:return;
    }
    dirty_=true;save(window);
}
void EnhancedSdl::adjust(const Control control,const int direction,SDL_Window* window) {
    switch(control) {
    case Control::fullscreen:fullscreen(window,!options_.fullscreen);break;
    case Control::aspect:options_.aspect=options_.aspect==EnhancedAspect::display4by3?EnhancedAspect::sourcePixels:EnhancedAspect::display4by3;break;
    case Control::scaling:options_.scaling=options_.scaling==EnhancedScaling::fit?EnhancedScaling::integer:EnhancedScaling::fit;break;
    case Control::filter:options_.filter=options_.filter==EnhancedFilter::sharp?EnhancedFilter::smooth:EnhancedFilter::sharp;filterHint();textureChanged_=true;break;
    case Control::resolution: {
        constexpr std::array<unsigned,3> scales{1,2,4};
        const auto index=std::find(scales.begin(),scales.end(),options_.renderScale)-scales.begin();
        options_.renderScale=scales[(static_cast<int>(index)+direction+3)%3];textureChanged_=true;break;
    }
    case Control::displayRate: {
        constexpr std::array<unsigned,3> rates{0,60,120};
        const auto index=std::find(rates.begin(),rates.end(),options_.presentationRate)-rates.begin();
        options_.presentationRate=rates[(static_cast<int>(index)+direction+3)%3];break;
    }
    case Control::speed: {
        const auto found=std::find(nativeGameRates.begin(),nativeGameRates.end(),options_.gameRate);
        const auto next=(static_cast<int>(found-nativeGameRates.begin())+direction+static_cast<int>(nativeGameRates.size()))%static_cast<int>(nativeGameRates.size());
        options_.gameRate=nativeGameRates[static_cast<std::size_t>(next)];break;
    }
    case Control::controller:
        if(!enhancedControllersEnabled()) {message_="CONTROLLER DISABLED BY HOST POLICY";return;}
        options_.controller=static_cast<EnhancedController>((static_cast<int>(options_.controller)+direction+3)%3);clearGameplay();break;
    case Control::mute:options_.muted=!options_.muted;break;
    case Control::view:view_=view_==EnhancedView::cockpit?EnhancedView::chase:EnhancedView::cockpit;return;
    case Control::deadzone:
    case Control::volume:
    case Control::chaseDistance:
    case Control::chaseHeight:
        setSlider(control,enhancedPanel::sliderValue(control,options_)+direction*enhancedPanel::sliderRange(control).step,window);
        return;
    case Control::cockpitStyle:
    case Control::groundDetail:
    case Control::localLights:
        if(enhancedGraphics()==EnhancedGraphics::cpu&&!enhancedXrScale()) {message_="GL MODE REQUIRED";return;}
        if(control==Control::cockpitStyle&&enhancedXrScale()) {message_="XR USES 3D COCKPIT";return;}
        if(control==Control::cockpitStyle) {options_.scene.cockpit=options_.scene.cockpit==CockpitStyle::spatial?CockpitStyle::original:CockpitStyle::spatial;}
        else if(control==Control::groundDetail) {options_.scene.groundDetail=!options_.scene.groundDetail;}
        else {options_.scene.localLights=!options_.scene.localLights;}
        break;
    default:return;
    }
    dirty_=true;save(window);
}
void EnhancedSdl::togglePanel(SDL_Window* window) {
    panel_=!panel_;panelState_={};cancel();
    if(!panel_) {message_.clear();save(window);}
}
void EnhancedSdl::navigate(const PanelAction action,SDL_Window* window) {
    using namespace enhancedPanel;
    const auto page=panelState_.page;
    auto& focus=panelState_.focus;
    const auto back=backIndex(page);
    const bool home=page==Page::home;
    if(action==PanelAction::left||action==PanelAction::right) {
        const bool right=action==PanelAction::right;
        if(focus==back) {return;}
        if(home&&focus==speed) {adjust(Control::speed,right?1:-1,window);}
        else if(grid(page)) {focus=focus/columns*columns+(right?1:0);}
        else if(bindings(page)) {focus=focus%bindingRows+(right?bindingRows:0);}
        else if(controlAt(page,focus)!=Control::buttons) {adjust(controlAt(page,focus),right?1:-1,window);}
        return;
    }
    const bool up=action==PanelAction::up;
    if(grid(page)) {
        if(focus==speed) {focus=up?back:0;}
        else if(focus==back) {focus=up?buttons-columns:(home?speed:0);}
        else if(up) {focus=focus<columns?(home?speed:back):focus-columns;}
        else {focus=std::min(back,focus+columns);}
        return;
    }
    if(bindings(page)) {
        if(focus==back) {focus=up?bindingRows-1:0;}
        else if(up) {focus=focus%bindingRows==0?back:focus-1;}
        else {focus=(focus+1)%bindingRows==0?back:focus+1;}
        return;
    }
    focus=up?(focus+back)%(back+1):(focus+1)%(back+1);
}
void EnhancedSdl::bindingAction(const PanelAction action,SDL_Window* window) {
    using namespace enhancedPanel;
    const auto index=panelState_.focus;
    const bool keyboard=panelState_.page==Page::keyboard;
    if(index==defaults) {
        if(action!=PanelAction::activate) {return;}
        if(!panelState_.confirmReset) {panelState_.confirmReset=true;return;}
        panelState_.confirmReset=false;
        const EnhancedOptions original;
        for(std::size_t i=0;i<enhancedActionCount;++i) {
            if(keyboard) {options_.bindings[i].key=original.bindings[i].key;}
            else {options_.bindings[i].button=original.bindings[i].button;}
        }
        validateBindings();clearGameplay();panelAwaitRelease_=true;
        message_=keyboard?"DEFAULT KEYS RESTORED":"DEFAULT BUTTONS RESTORED";
    } else if(action==PanelAction::clear) {
        if(keyboard) {keys_[index]=SDL_SCANCODE_UNKNOWN;options_.bindings[index].key="none";}
        else {bindings_[index]=SDL_CONTROLLER_BUTTON_INVALID;options_.bindings[index].button="none";}
        message_="BINDING CLEARED";
    } else {
        panelState_.capturing=true;capturePendingButton_.reset();panelAwaitRelease_=true;
        return;
    }
    dirty_=true;save(window);
}
void EnhancedSdl::panelAction(const PanelAction action,SDL_Window* window) {
    using namespace enhancedPanel;
    panelPointer_.reset();
    const auto page=panelState_.page;
    const auto focus=panelState_.focus;
    if(action==PanelAction::back||(action==PanelAction::activate&&focus==backIndex(page))) {
        message_.clear();
        if(panelState_.capturing) {
            panelState_.capturing=false;capturePendingButton_.reset();panelAwaitRelease_=true;
        } else if(panelState_.confirmReset) {panelState_.confirmReset=false;}
        else if(page==Page::padButtons) {panelState_={Page::gamepad,buttonSetup};}
        else if(page!=Page::home) {panelState_={Page::home,homeFocus_};}
        else {togglePanel(window);}
        return;
    }
    if(panelState_.capturing) {return;}
    message_.clear();
    if(action!=PanelAction::activate&&action!=PanelAction::clear) {
        panelState_.confirmReset=false;
        navigate(action,window);
        return;
    }
    if(bindings(page)&&focus<backIndex(page)) {bindingAction(action,window);return;}
    if(action==PanelAction::clear) {return;}
    if(page==Page::home&&focus<buttons) {
        homeFocus_=focus;panelState_={categories[focus]};
        return;
    }
    const auto control=controlAt(page,focus);
    if(control==Control::buttons) {panelState_={Page::padButtons};return;}
    adjust(control,1,window);
}
bool EnhancedSdl::panelMouse(const SDL_Event& event,const bool focused,SDL_Window* window,SDL_Renderer* renderer) {
    using namespace enhancedPanel;
    if(event.type!=SDL_MOUSEMOTION&&event.type!=SDL_MOUSEBUTTONDOWN
        &&event.type!=SDL_MOUSEBUTTONUP&&event.type!=SDL_MOUSEWHEEL) {return false;}
    if(!focused) {panelMouseArmed_=false;return true;}
    if(!panelMouseArmed_||!window||event.type==SDL_MOUSEBUTTONUP) {return true;}
    if(event.type==SDL_MOUSEBUTTONDOWN&&event.button.button!=SDL_BUTTON_LEFT&&event.button.button!=SDL_BUTTON_RIGHT) {return true;}
    int mouseX=0,mouseY=0;
    if(event.type==SDL_MOUSEWHEEL) {SDL_GetMouseState(&mouseX,&mouseY);}
    else if(event.type==SDL_MOUSEMOTION) {mouseX=event.motion.x;mouseY=event.motion.y;}
    else {mouseX=event.button.x;mouseY=event.button.y;}
    float x=static_cast<float>(mouseX),y=static_cast<float>(mouseY);
    pointer(window,renderer,x,y);
    panelPointer_.reset();
    if(x<0||x>=displayWidth||y<0||y>=sourceHeight) {return true;}
    const Pointer cursor{static_cast<int>(x),static_cast<int>(y)};
    panelPointer_=cursor;
    const auto page=panelState_.page;
    const auto back=backIndex(page);
    const auto last=page==Page::home?speed:back;
    if(event.type==SDL_MOUSEWHEEL) {
        if(panelState_.capturing) {return true;}
        const int limit=static_cast<int>(last+1);
        const int steps=std::clamp(event.wheel.y,-limit,limit);
        const bool up=(steps>0)!=(event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED);
        for(int step=0;step<std::abs(steps);++step) {panelAction(up?PanelAction::up:PanelAction::down,window);}
        return true;
    }
    for(std::size_t item=0;item<=last;++item) {
        const auto box=bounds(page,item);
        if(x<box.x||x>=box.x+box.w||y<box.y||y>=box.y+box.h) {continue;}
        if(panelState_.capturing||(panelState_.confirmReset&&item!=defaults)) {
            if(item==back&&event.type==SDL_MOUSEBUTTONDOWN) {panelAction(PanelAction::back,window);}
            return true;
        }
        if(panelState_.focus!=item) {message_.clear();panelState_.confirmReset=false;}
        panelState_.focus=item;
        if(event.type==SDL_MOUSEMOTION) {return true;}
        const bool right=event.button.button==SDL_BUTTON_RIGHT;
        if(page==Page::home&&item==speed) {
            const int offset=std::clamp(cursor.x-trackLeft,0,trackWidth);
            const auto tick=(offset*(nativeGameRates.size()-1)+trackWidth/2)/trackWidth;
            rate(nativeGameRates[tick],window);
        } else if(item==back||page==Page::home) {
            panelAction(PanelAction::activate,window);
        } else if(bindings(page)) {
            panelAction(right?PanelAction::clear:PanelAction::activate,window);
        } else {
            const auto control=controlAt(page,item);
            if(control==Control::buttons) {panelAction(PanelAction::activate,window);}
            else {
                message_.clear();
                const auto range=sliderRange(control);
                if(!right&&range.step&&x>=sliderStart&&x<=sliderStart+sliderWidth) {
                    const int steps=(range.maximum-range.minimum)/range.step;
                    const int tick=((cursor.x-sliderStart)*steps+sliderWidth/2)/sliderWidth;
                    setSlider(control,range.minimum+tick*range.step,window);
                } else {
                    const bool decrease=right||(range.step&&x>=minusX&&x<sliderStart);
                    adjust(control,decrease?-1:1,window);
                }
            }
        }
        if(panel_) {panelPointer_=cursor;}
        break;
    }
    return true;
}
void EnhancedSdl::captureKey(const SDL_Scancode key) {
    const auto index=panelState_.focus;
    if(key==SDL_SCANCODE_UNKNOWN||!*SDL_GetScancodeName(key)) {message_="UNRECOGNIZED KEY";return;}
    if(!allowedKey(index,key)) {message_="THAT KEY IS RESERVED";return;}
    const auto value=key==SDL_SCANCODE_DELETE?SDL_SCANCODE_UNKNOWN:key;
    for(std::size_t other=0;other<keys_.size();++other) {
        if(other!=index&&value!=SDL_SCANCODE_UNKNOWN&&keys_[other]==value) {message_="KEY ALREADY ASSIGNED";return;}
    }
    options_.bindings[index].key=value==SDL_SCANCODE_UNKNOWN?"none":SDL_GetScancodeName(value);
    keys_[index]=value;panelState_.capturing=false;dirty_=true;message_="BINDING ASSIGNED";
}
void EnhancedSdl::captureButton(const SDL_GameControllerButton button) {
    const auto index=panelState_.focus;
    for(std::size_t other=0;other<bindings_.size();++other) {
        if(other!=index&&button!=SDL_CONTROLLER_BUTTON_INVALID&&bindings_[other]==button) {message_="BUTTON ALREADY ASSIGNED";return;}
    }
    options_.bindings[index].button=button==SDL_CONTROLLER_BUTTON_INVALID?"none":SDL_GameControllerGetStringForButton(button);
    bindings_[index]=button;panelState_.capturing=false;dirty_=true;message_="BINDING ASSIGNED";cancel();
}
bool EnhancedSdl::key(const SDL_KeyboardEvent& event,SDL_Window* window) {
    const auto code=event.keysym.scancode;
    if(!panel_&&code==SDL_SCANCODE_F9&&viewHotkeyAvailable()
        &&(event.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))==0) {
        if(!event.repeat) {view_=view_==EnhancedView::cockpit?EnhancedView::chase:EnhancedView::cockpit;}
        return true;
    }
    const bool navigation=code==SDL_SCANCODE_UP||code==SDL_SCANCODE_DOWN||code==SDL_SCANCODE_LEFT||code==SDL_SCANCODE_RIGHT;
    if(event.repeat&&(!panel_||panelState_.capturing||!navigation)) {return panel_;}
    if(panel_&&panelState_.capturing) {
        if(code==SDL_SCANCODE_ESCAPE) {panelAction(PanelAction::back,window);}
        else if(panelState_.page==enhancedPanel::Page::keyboard) {captureKey(code);}
        else if(code==SDL_SCANCODE_DELETE) {captureButton(SDL_CONTROLLER_BUTTON_INVALID);}
        return true;
    }
    if(code==SDL_SCANCODE_F12) {togglePanel(window);return true;}
    if(panel_&&code==SDL_SCANCODE_ESCAPE) {panelAction(PanelAction::back,window);return true;}
    if(code==SDL_SCANCODE_F11||(code==SDL_SCANCODE_RETURN&&(event.keysym.mod&KMOD_ALT)!=0)) {
        fullscreen(window,!options_.fullscreen);dirty_=true;save(window);return true;
    }
    if(!panel_&&(code==SDL_SCANCODE_F6||code==SDL_SCANCODE_F7||code==SDL_SCANCODE_F8)) {
        const auto control=code==SDL_SCANCODE_F6?Control::aspect:code==SDL_SCANCODE_F7?Control::scaling:Control::filter;
        adjust(control,1,window);return true;
    }
    if(!panel_) {return false;}
    switch(code) {
    case SDL_SCANCODE_UP:panelAction(PanelAction::up,window);break;
    case SDL_SCANCODE_DOWN:panelAction(PanelAction::down,window);break;
    case SDL_SCANCODE_LEFT:panelAction(PanelAction::left,window);break;
    case SDL_SCANCODE_RIGHT:panelAction(PanelAction::right,window);break;
    case SDL_SCANCODE_RETURN:panelAction(PanelAction::activate,window);break;
    case SDL_SCANCODE_DELETE:panelAction(PanelAction::clear,window);break;
    default:break;
    }
    return true;
}
bool EnhancedSdl::takeTextureChange() {return std::exchange(textureChanged_,false);}
void EnhancedSdl::openController() {
    //Keep a recognized pad available for native options even when gameplay input
    //is disabled or delegated to the original joystick owner.
    if(!enhancedControllersEnabled()||controller_||!controllerScanPending_
        ||(SDL_WasInit(SDL_INIT_GAMECONTROLLER)&SDL_INIT_GAMECONTROLLER)==0) {return;}
    // A failed open is retried on a device change, not on every source poll.
    controllerScanPending_=false;
    const EnhancedHostOperation operation("controller discovery/open");
    const auto count=SDL_NumJoysticks();
    for(int index=0;index<count;++index) {
        if(SDL_IsGameController(index)) {controller_=SDL_GameControllerOpen(index);if(controller_) {panelAwaitRelease_=true;break;}}
    }
}
void EnhancedSdl::closeController() {
    cancel();controllerScanPending_=true;
    if(controller_) {SDL_GameControllerClose(controller_);controller_=nullptr;}
}
void EnhancedSdl::clearGameplay() {
    armed_=false;axisX_=0;axisY_=0;held_.fill(false);pressed_.fill(false);
    for(auto& button:buttons_) {button.clear();}
}
void EnhancedSdl::cancel() {
    external_.cancel();externalRepeating_.reset();externalRepeatAt_=0;
    clearGameplay();panelAwaitRelease_=true;repeating_.reset();repeatAt_=0;
    panelMouseArmed_=false;panelPointer_.reset();
    backReceived_=false;startReceived_=false;chordHeld_=false;capturePendingButton_.reset();
}
bool EnhancedSdl::backAssigned() const {
    return std::find(bindings_.begin(),bindings_.end(),SDL_CONTROLLER_BUTTON_BACK)!=bindings_.end();
}
bool EnhancedSdl::viewHotkeyAvailable() const {
    return std::find(keys_.begin(),keys_.end(),SDL_SCANCODE_F9)==keys_.end();
}
void EnhancedSdl::repeat(const PanelAction action,SDL_Window* window) {
    panelAction(action,window);repeating_=action;
    repeatAt_=SDL_GetPerformanceCounter()+repeatDelayMilliseconds*SDL_GetPerformanceFrequency()/1000;
}
bool EnhancedSdl::event(const SDL_Event& event,const bool focused,SDL_Window* window,SDL_Renderer* renderer) {
    if(panel_&&panelMouse(event,focused,window,renderer)) {return true;}
    if(event.type==SDL_CONTROLLERDEVICEADDED||event.type==SDL_CONTROLLERDEVICEREMOVED) {
        controllerScanPending_=true;
        if(controller_&&!SDL_GameControllerGetAttached(controller_)) {closeController();}
        openController();return false;
    }
    if(!focused||!controller_||(event.type!=SDL_CONTROLLERBUTTONDOWN&&event.type!=SDL_CONTROLLERBUTTONUP)
        ||event.cbutton.which!=SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_))
        ||event.cbutton.button>=buttons_.size()) {return false;}
    const auto button=static_cast<SDL_GameControllerButton>(event.cbutton.button);
    const bool down=event.type==SDL_CONTROLLERBUTTONDOWN;
    if(button==SDL_CONTROLLER_BUTTON_BACK) {backReceived_=down;}
    if(button==SDL_CONTROLLER_BUTTON_START) {startReceived_=down;}
    const bool chord=backReceived_&&startReceived_;
    if(!chord) {chordHeld_=false;}
    if(chord&&!chordHeld_) {
        chordHeld_=true;
        if(panel_&&panelState_.capturing) {panelAction(PanelAction::back,window);}
        else {togglePanel(window);}
        return true;
    }
    if(!panel_) {
        if(down&&button==SDL_CONTROLLER_BUTTON_BACK&&!backAssigned()) {togglePanel(window);return true;}
        if(options_.controller==EnhancedController::modern) {buttons_[event.cbutton.button].transition(down);}
        return false;
    }
    if(panelAwaitRelease_) {return true;}
    if(panelState_.capturing) {
        if(panelState_.page==enhancedPanel::Page::keyboard) {
            // Wait for Back release so Back+Start cancels capture only once in either order.
            if(button==SDL_CONTROLLER_BUTTON_BACK) {
                if(!down) {panelAction(PanelAction::back,window);}
            } else if(down&&button==SDL_CONTROLLER_BUTTON_B) {panelAction(PanelAction::back,window);}
            else if(down&&button!=SDL_CONTROLLER_BUTTON_START) {message_="KEYBOARD KEY REQUIRED - B CANCELS";}
            return true;
        }
        //Back/Start complete on release so their chord can cancel capture first.
        if(button==SDL_CONTROLLER_BUTTON_BACK||button==SDL_CONTROLLER_BUTTON_START) {
            if(down) {capturePendingButton_=button;}
            else if(capturePendingButton_==button) {capturePendingButton_.reset();captureButton(button);}
        } else if(down) {captureButton(button);}
        return true;
    }
    if(!down) {return true;}
    switch(button) {
    case SDL_CONTROLLER_BUTTON_A:panelAction(PanelAction::activate,window);break;
    case SDL_CONTROLLER_BUTTON_B:panelAction(PanelAction::back,window);break;
    case SDL_CONTROLLER_BUTTON_Y:panelAction(PanelAction::clear,window);break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:repeat(PanelAction::up,window);break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:repeat(PanelAction::down,window);break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:repeat(PanelAction::left,window);break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:repeat(PanelAction::right,window);break;
    default:break;
    }
    return true;
}
void EnhancedSdl::servicePanel(SDL_Window* window,const bool focused) {
    if(!panel_) {return;}
    if(!focused) {panelMouseArmed_=false;}
    else if(SDL_GetMouseState(nullptr,nullptr)==0) {panelMouseArmed_=true;}
    if(controller_&&!SDL_GameControllerGetAttached(controller_)) {closeController();message_="CONTROLLER DISCONNECTED";}
    openController();
    if(!focused||!controller_) {panelAwaitRelease_=true;repeating_.reset();return;}
    const auto button=[&](SDL_GameControllerButton value) {return SDL_GameControllerGetButton(controller_,value)!=0;};
    const int x=SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_LEFTX);
    const int y=SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_LEFTY);
    const int threshold=options_.deadzone*32767/100;
    if(panelAwaitRelease_) {
        bool any=false;for(int index=0;index<SDL_CONTROLLER_BUTTON_MAX;++index) {any=any||button(static_cast<SDL_GameControllerButton>(index));}
        if(!any&&std::abs(x)<=threshold&&std::abs(y)<=threshold) {panelAwaitRelease_=false;}
        return;
    }
    if(panelState_.capturing) {repeating_.reset();return;}
    std::optional<PanelAction> direction;
    if(button(SDL_CONTROLLER_BUTTON_DPAD_UP)) {direction=PanelAction::up;}
    else if(button(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) {direction=PanelAction::down;}
    else if(button(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) {direction=PanelAction::left;}
    else if(button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) {direction=PanelAction::right;}
    else if(std::abs(y)>=std::abs(x)&&std::abs(y)>threshold) {direction=y<0?PanelAction::up:PanelAction::down;}
    else if(std::abs(x)>threshold) {direction=x<0?PanelAction::left:PanelAction::right;}
    if(!direction) {repeating_.reset();return;}
    if(repeating_!=direction) {repeat(*direction,window);return;}
    if(SDL_GetPerformanceCounter()>=repeatAt_) {
        panelAction(*direction,window);
        repeatAt_=SDL_GetPerformanceCounter()+repeatIntervalMilliseconds*SDL_GetPerformanceFrequency()/1000;
    }
}
void EnhancedSdl::poll(const bool focused) {
    const EnhancedHostOperation operation("controller poll");
    if(controller_&&!SDL_GameControllerGetAttached(controller_)) {closeController();}
    openController();
    if(!focused||!controller_||panel_||options_.controller!=EnhancedController::modern) {clearGameplay();return;}
    const int threshold=options_.deadzone*32767/100;
    axisX_=SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_LEFTX);
    axisY_=SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_LEFTY);
    bool any=false;
    for(std::size_t index=0;index<buttons_.size();++index) {
        buttons_[index].transition(SDL_GameControllerGetButton(controller_,static_cast<SDL_GameControllerButton>(index))!=0);
        buttons_[index].poll();any=any||buttons_[index].held();
    }
    if(!armed_) {
        if(!any&&std::abs(axisX_)<=threshold&&std::abs(axisY_)<=threshold) {armed_=true;}
        held_.fill(false);pressed_.fill(false);return;
    }
    for(std::size_t index=0;index<enhancedActionCount;++index) {
        const auto button=bindings_[index];const bool down=button!=SDL_CONTROLLER_BUTTON_INVALID&&buttons_[static_cast<std::size_t>(button)].held();
        const bool stick=index==static_cast<std::size_t>(EnhancedAction::left)?axisX_<-threshold
            :index==static_cast<std::size_t>(EnhancedAction::right)?axisX_>threshold
            :index==static_cast<std::size_t>(EnhancedAction::forward)?axisY_<-threshold
            :index==static_cast<std::size_t>(EnhancedAction::reverse)&&axisY_>threshold;
        const bool current=down||stick;pressed_[index]=current&&!held_[index];held_[index]=current;
    }
}
namespace {
std::optional<ControllerButton> externalButton(EnhancedAction action) {
    switch(action) {
    case EnhancedAction::left:return ControllerButton::left;
    case EnhancedAction::right:return ControllerButton::right;
    case EnhancedAction::forward:return ControllerButton::forward;
    case EnhancedAction::reverse:return ControllerButton::reverse;
    case EnhancedAction::fire:return ControllerButton::fire;
    case EnhancedAction::activate:return ControllerButton::activate;
    case EnhancedAction::cycle:return ControllerButton::cycle;
    case EnhancedAction::jump:return ControllerButton::jump;
    case EnhancedAction::shield:return ControllerButton::shield;
    case EnhancedAction::menu:return ControllerButton::menu;
    default:return std::nullopt;
    }
}
}
void EnhancedSdl::externalInput(const ControllerInput& input,bool focused,SDL_Window* window) {
    external_.poll(input,focused&&!safeMode_);
    if(!focused||!input.connected||safeMode_) {externalRepeating_.reset();return;}
    if(external_.pressed(ControllerButton::options)) {togglePanel(window);return;}
    if(!panel_) {
        if(external_.pressed(ControllerButton::view)) {view_=view_==EnhancedView::cockpit?EnhancedView::chase:EnhancedView::cockpit;}
        return;
    }
    if(external_.pressed(ControllerButton::back)||external_.pressed(ControllerButton::menu)) {panelAction(PanelAction::back,window);return;}
    if(panelState_.capturing) {externalRepeating_.reset();return;} // XR bindings belong to the runtime, not SDL pad capture.
    if(external_.pressed(ControllerButton::confirm)) {panelAction(PanelAction::activate,window);return;}
    std::optional<PanelAction> direction;
    for(const auto& item:std::array<std::pair<ControllerButton,PanelAction>,4>{{
        {ControllerButton::forward,PanelAction::up},{ControllerButton::reverse,PanelAction::down},
        {ControllerButton::left,PanelAction::left},{ControllerButton::right,PanelAction::right}}}) {
        if(external_.held(item.first)) {direction=item.second;break;}
    }
    if(!direction) {externalRepeating_.reset();return;}
    const auto now=SDL_GetPerformanceCounter();
    if(externalRepeating_!=direction) {
        externalRepeating_=direction;panelAction(*direction,window);
        externalRepeatAt_=now+repeatDelayMilliseconds*SDL_GetPerformanceFrequency()/1000;return;
    }
    if(now>=externalRepeatAt_) {
        panelAction(*direction,window);externalRepeatAt_=now+repeatIntervalMilliseconds*SDL_GetPerformanceFrequency()/1000;
    }
}
bool EnhancedSdl::held(const EnhancedAction action) const {
    const auto button=externalButton(action);
    return held_[static_cast<std::size_t>(action)]||(!panel_&&button&&external_.held(*button));
}
bool EnhancedSdl::pressed(const EnhancedAction action) const {
    const auto button=externalButton(action);
    return pressed_[static_cast<std::size_t>(action)]||(!panel_&&button&&external_.pressed(*button));
}
SDL_Scancode EnhancedSdl::binding(const EnhancedAction action) const {return keys_[static_cast<std::size_t>(action)];}
bool EnhancedSdl::confirm() const {return (armed_&&buttons_[SDL_CONTROLLER_BUTTON_A].held())||(!panel_&&external_.held(ControllerButton::confirm));}
bool EnhancedSdl::back() const {return (armed_&&buttons_[SDL_CONTROLLER_BUTTON_B].held())||(!panel_&&external_.held(ControllerButton::back));}
bool EnhancedSdl::uiDirection(const EnhancedAction action) const {
    const auto external=externalButton(action);
    if(!panel_&&external&&external_.held(*external)) {return true;}
    if(!armed_) {return false;}
    const int threshold=options_.deadzone*32767/100;
    switch(action) {
    case EnhancedAction::left:return buttons_[SDL_CONTROLLER_BUTTON_DPAD_LEFT].held()||axisX_<-threshold;
    case EnhancedAction::right:return buttons_[SDL_CONTROLLER_BUTTON_DPAD_RIGHT].held()||axisX_>threshold;
    case EnhancedAction::forward:return buttons_[SDL_CONTROLLER_BUTTON_DPAD_UP].held()||axisY_<-threshold;
    case EnhancedAction::reverse:return buttons_[SDL_CONTROLLER_BUTTON_DPAD_DOWN].held()||axisY_>threshold;
    default:return false;
    }
}
void EnhancedSdl::draw(enhancedPanel::Pixels& pixels,const GameplayAssets& assets) {
    std::string notice=message_;
    if(panelState_.capturing) {
        if(capturePendingButton_) {notice="RELEASE BUTTON TO ASSIGN";}
        else if(panelState_.page==enhancedPanel::Page::padButtons&&!controller_) {notice="CONNECT A PAD - ESC CANCELS";}
        else if(notice.empty()) {
            notice=panelState_.page==enhancedPanel::Page::keyboard?"PRESS A KEY - ESC CANCELS":"PRESS BUTTON - BACK+START CANCEL";
        }
    } else if(panelAwaitRelease_&&controller_&&notice.empty()) {notice="RELEASE BUTTONS AND CENTER STICK";}
    painter_.draw(pixels,assets,panelState_,options_,view_,notice);
    if(panelPointer_) {painter_.pointer(pixels,assets,*panelPointer_);}
}
} //namespace stellar7
