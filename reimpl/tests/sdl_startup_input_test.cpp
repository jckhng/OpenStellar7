#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include "playable_startup_resources.hpp"
#include "stellar7/story_scene.hpp"

namespace {
using Clock=std::chrono::steady_clock;
constexpr auto inputInterval=std::chrono::milliseconds(200);
constexpr auto routeTimeout=std::chrono::seconds(30);
Clock::time_point started,nextInput;
SDL_Window* observedWindow=nullptr;
std::string observedTitle;
unsigned menuStep=0,gameplayStep=0,keyEvents=0,gameplayFrames=0;
bool closeDuringStartup=false,focused=false,closeSent=false;
bool menuReady=true,menuKeyHeld=false;
#ifdef STELLAR7_ENHANCED
bool enhancedPanelOpen=false,paused=false,dialogOpen=false,prefsOpen=false;
unsigned shortcutStep=0;
bool usedCannonKey=false;
unsigned briefingStep=0;
bool briefingEntered=false,inspectionActive=false;
#endif
void require(bool value,const char* message) {if(!value) {throw std::runtime_error(message);}}
SDL_Window* hiddenWindow(const char* title,int x,int y,int width,int height,Uint32 flags) {
    observedWindow=SDL_CreateWindow(title,x,y,width,height,(flags&~SDL_WINDOW_SHOWN)|SDL_WINDOW_HIDDEN);
    return observedWindow;
}
void titleChanged(SDL_Window* window,const char* text) {
    if(observedTitle!=text) {std::cout<<"title="<<text<<std::endl;}
    observedWindow=window;observedTitle=text;SDL_SetWindowTitle(window,text);
}
void windowEvent(Uint8 kind) {
    SDL_Event event{};event.type=SDL_WINDOWEVENT;event.window.windowID=SDL_GetWindowID(observedWindow);
    event.window.event=kind;require(SDL_PushEvent(&event)==1,"window event rejected");
}
void tap(SDL_Scancode scan,Uint16 modifiers=KMOD_NONE) {
    SDL_Event event{};event.type=SDL_KEYDOWN;event.key.windowID=SDL_GetWindowID(observedWindow);
    event.key.state=SDL_PRESSED;event.key.keysym.scancode=scan;event.key.keysym.mod=modifiers;
    require(SDL_PushEvent(&event)==1,"keydown rejected");
    event.type=SDL_KEYUP;event.key.state=SDL_RELEASED;
    require(SDL_PushEvent(&event)==1,"keyup rejected");
}
}
#define SDL_CreateWindow hiddenWindow
#define SDL_SetWindowTitle titleChanged
#ifdef STELLAR7_ENHANCED
#include "enhanced_sdl.hpp"
#include "briefing_inspector.hpp"
#endif
namespace {
#ifdef STELLAR7_ENHANCED
void briefingMouse(Uint32 type, int x, int y, Uint8 button=SDL_BUTTON_LEFT) {
    int width=0,height=0;
    SDL_GetWindowSize(observedWindow,&width,&height);
    SDL_Event event{};
    event.type=type;
    if (type==SDL_MOUSEMOTION) {
        event.motion.x=x*width/320;
        event.motion.y=y*height/200;
    } else if (type==SDL_MOUSEWHEEL) {
        event.wheel.y=1;
    } else {
        event.button.x=x*width/320;
        event.button.y=y*height/200;
        event.button.button=button;
        event.button.clicks=1;
    }
    require(SDL_PushEvent(&event)==1,"briefing mouse event rejected");
}
bool exerciseBriefing() {
    switch (briefingStep) {
    case 0:tap(SDL_SCANCODE_RETURN);break;
    case 1:if (!briefingEntered) { return true; } tap(SDL_SCANCODE_PAGEDOWN);break;
    case 2:
        if (!inspectionActive || observedTitle.find("PgUp/PgDn: Browse")==std::string::npos) { return true; }
        briefingMouse(SDL_MOUSEBUTTONDOWN,160,80);
        briefingMouse(SDL_MOUSEMOTION,190,90);
        break;
    case 3:
        briefingMouse(SDL_MOUSEBUTTONUP,248,172);
        briefingMouse(SDL_MOUSEBUTTONDOWN,160,80,SDL_BUTTON_RIGHT);
        briefingMouse(SDL_MOUSEMOTION,175,78);
        break;
    case 4:
        briefingMouse(SDL_MOUSEBUTTONUP,67,172,SDL_BUTTON_RIGHT);
        briefingMouse(SDL_MOUSEBUTTONDOWN,275,40);
        briefingMouse(SDL_MOUSEBUTTONUP,275,40);
        break;
    case 5:
        briefingMouse(SDL_MOUSEWHEEL,0,0);
        tap(SDL_SCANCODE_SPACE);
        break;
    case 6:tap(SDL_SCANCODE_ESCAPE);break;
    case 7:tap(SDL_SCANCODE_TAB);break;
    case 8:tap(SDL_SCANCODE_TAB);break;
    case 9:tap(SDL_SCANCODE_PAGEUP);break;
    case 10:if (inspectionActive) { return true; } tap(SDL_SCANCODE_LEFT);break;
    case 11:tap(SDL_SCANCODE_RETURN);break;
    case 12:
        if (briefingEntered) { return true; }
        // EXIT restores Begin. Repeat the original down/up route from there.
        menuStep=0;
        break;
    default:return false;
    }
    ++briefingStep;
    return true;
}
bool exerciseShortcuts() {
    switch(shortcutStep) {
    case 0:tap(SDL_SCANCODE_F12);break;
    case 1:if(!enhancedPanelOpen) {return false;}tap(SDL_SCANCODE_F12);break;
    case 2:if(enhancedPanelOpen) {return false;}tap(SDL_SCANCODE_Z);break;
    case 3:tap(SDL_SCANCODE_D,KMOD_ALT);break;
    case 4:tap(SDL_SCANCODE_P);break;
    case 5:if(!paused) {return false;}tap(SDL_SCANCODE_P);break;
    case 6:if(paused) {return false;}tap(SDL_SCANCODE_ESCAPE);break;
    case 7:if(!dialogOpen) {return false;}tap(SDL_SCANCODE_ESCAPE);break;
    case 8:if(dialogOpen) {return false;}tap(SDL_SCANCODE_Q);break;
    case 9:if(!dialogOpen) {return false;}tap(SDL_SCANCODE_RETURN);break;
    case 10:if(dialogOpen) {return false;}tap(SDL_SCANCODE_F10);break;
    case 11:if(!prefsOpen) {return false;}tap(SDL_SCANCODE_ESCAPE);break;
    case 12:if(prefsOpen) {return false;}tap(SDL_SCANCODE_S);break;
    default:return usedCannonKey;
    }
    ++shortcutStep;
    return false;
}
class ObservedEnhancedSdl : public stellar7::EnhancedSdl {
public:
    using stellar7::EnhancedSdl::EnhancedSdl;
    bool key(const SDL_KeyboardEvent& event,SDL_Window* window) {
        const bool handled=stellar7::EnhancedSdl::key(event,window);
        enhancedPanelOpen=this->panelOpen();
        return handled;
    }
};
#endif
int observedPoll(SDL_Event* event) {
    const auto now=Clock::now();
    require(now-started<routeTimeout,("startup input route timed out: menu_step="+std::to_string(menuStep)+" keys="+std::to_string(keyEvents)).c_str());
    require(SDL_WasInit(SDL_INIT_JOYSTICK|SDL_INIT_GAMECONTROLLER)==0,"safe startup initialized controllers");
    require((SDL_GetWindowFlags(observedWindow)&SDL_WINDOW_HIDDEN)!=0,"test exposed a desktop window");
    if(!focused) {
        windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);focused=true;
        nextInput=now+inputInterval;
    }
    if(!closeSent && now>=nextInput) {
        nextInput=now+inputInterval;
        if(closeDuringStartup) {windowEvent(SDL_WINDOWEVENT_CLOSE);closeSent=true;}
        else if(gameplayFrames>=2) {
            if(gameplayStep==0) {windowEvent(SDL_WINDOWEVENT_FOCUS_LOST);tap(SDL_SCANCODE_ESCAPE);}
            else if(gameplayStep==1) {windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);}
            else {
#ifdef STELLAR7_ENHANCED
                if(!exerciseShortcuts()) {return SDL_PollEvent(event);}
#endif
                windowEvent(SDL_WINDOWEVENT_CLOSE);closeSent=true;
            }
            ++gameplayStep;
        } else if(observedTitle.find("Arrows: Select | Enter: Activate")!=std::string::npos
            || observedTitle.find("PgUp/PgDn: Browse")!=std::string::npos) {
#ifdef STELLAR7_ENHANCED
            if (menuStep==1 && menuReady && exerciseBriefing()) { return SDL_PollEvent(event); }
#endif
            if(!menuReady || menuStep>=3) {return SDL_PollEvent(event);}
            menuReady=false;
            if(menuStep==0) {tap(SDL_SCANCODE_DOWN);}
            else if(menuStep==1) {tap(SDL_SCANCODE_UP);}
            else if(menuStep==2) {tap(SDL_SCANCODE_RETURN);}
            ++menuStep;
        } else if(menuStep==0) {tap(SDL_SCANCODE_ESCAPE);}
    }
    const auto result=SDL_PollEvent(event);
    if(result && event->type==SDL_KEYDOWN) {++keyEvents;}
    return result;
}
class ObservedFrontend : public stellar7::RecoveredFrontend {
public:
    using stellar7::RecoveredFrontend::RecoveredFrontend;
    stellar7::NativeSessionDelivery advanceStartup(stellar7::NativeMenuInput input,const stellar7::NativeDeliverySink& sink) {
        const bool menu=startup().phase()==stellar7::NativeStartupPhase::awaitingMenuDecision;
        const auto result=stellar7::RecoveredFrontend::advanceStartup(input,sink);
        if(menu) {
#ifdef STELLAR7_ENHANCED
            const auto& scene=frame().presentation;
            briefingEntered=scene && scene->briefing;
            inspectionActive=briefingEntered && scene->briefing->page==1;
            if (briefingStep>=3 && briefingStep<=9) {
                require(inspectionActive,"inspection changed page or activated a hidden button");
                const auto inspecting=input.briefing==stellar7::BriefingAction::inspecting;
                require(inspecting==(briefingStep!=7 && briefingStep!=9),"wrong mouse or keyboard inspection state");
            }
#endif
            if(input.down) {require(startup().menu().selection()==1,"Down did not select Briefing");}
            if(input.up) {require(startup().menu().selection()==0,"Up did not return to Begin");}
            // Do not send the next key until the recovered release gate has polled.
            if(input.up||input.down||input.confirm) {menuKeyHeld=true;}
            else if(menuKeyHeld) {menuKeyHeld=false;menuReady=true;}
        }
        return result;
    }
    stellar7::NativeSessionDelivery advanceGameplay(const stellar7::GameplayInput& input,
        const stellar7::ContinueKeyboardPacket& keys,const stellar7::NameEntryInput& name,const stellar7::NativeDeliverySink& sink) {
        if(gameplayStep<2) {
            require(!input.exit && input.systemAction!=stellar7::GameplaySystemAction::abortMission,"unfocused Escape leaked into gameplay");
        }
#ifdef STELLAR7_ENHANCED
        using Action=stellar7::GameplaySystemAction;
        if(input.systemAction==Action::superPrimary) {
            require(!input.reverse,"S also reversed the Raven");
            usedCannonKey=true;
        }
        if(input.systemAction==Action::toggleMouse) {require(!input.right,"Alt+D also steered right");}
        if(input.systemAction==Action::abortMission) {require(shortcutStep==7,"Escape routed to the wrong action");}
        if(input.systemAction==Action::quit) {require(shortcutStep==9,"Q routed to the wrong action");}
#endif
        const auto result=stellar7::RecoveredFrontend::advanceGameplay(input,keys,name,sink);
#ifdef STELLAR7_ENHANCED
        paused=session()->gameplayPaused();
        dialogOpen=session()->gameplayControlDialogActive();
        prefsOpen=session()->menuBackAvailable()&&!dialogOpen;
        if(input.systemAction==Action::zoom) {require(session()->model().mainViewScale()==512,"Z did not zoom");}
#endif
        const auto phase=session()->model().phase();
        if(phase==stellar7::GameplayPhase::playable || phase==stellar7::GameplayPhase::level1) {++gameplayFrames;}
        return result;
    }
};
}
#ifdef STELLAR7_ENHANCED
#define EnhancedSdl ObservedEnhancedSdl
#endif
#define RecoveredFrontend ObservedFrontend
#define SDL_PollEvent observedPoll
// Exercise the production host loop with SDL's real event queue and audio clock.
// Only window visibility, observations and synthetic event injection differ.
#include "frontend_sdl.cpp"
#undef EnhancedSdl
#undef RecoveredFrontend
#undef SDL_CreateWindow
#undef SDL_SetWindowTitle
#undef SDL_PollEvent

#ifdef STELLAR7_ENHANCED
namespace {
void checkOptionsPages(const stellar7::GameplayAssets& assets) {
    using namespace stellar7;
    using namespace stellar7::enhancedPanel;
    Painter painter;
    EnhancedOptions options;
    Pixels frame{};
    options.bindings[0].key="Keypad Enter";
    for(const auto page:{Page::home,Page::display,Page::camera,Page::effects,Page::audio,
                         Page::keyboard,Page::gamepad,Page::padButtons}) {
        const auto last=page==Page::home?speed:backIndex(page);
        for(std::size_t focus=0;focus<=last;++focus) {
            const auto previous=frame;
            painter.draw(frame,assets,{page,focus},options,EnhancedView::cockpit,"");
            require(frame!=previous,"F12 selection had no visible change");
        }
    }
    painter.draw(frame,assets,{Page::camera},options,EnhancedView::cockpit,"");
    const auto cockpit=frame;
    painter.draw(frame,assets,{Page::camera},options,EnhancedView::chase,"");
    require(frame!=cockpit,"F12 cached the wrong view");
    const auto chase=frame;
    painter.pointer(frame,assets,{120,90});
    require(frame!=chase,"F12 pointer missing");
    painter.draw(frame,assets,{Page::camera},options,EnhancedView::chase,"");
    require(frame==chase,"F12 cache retained pointer trails");
}
}
#endif

int main(int argc,char** argv) {
    try {
        const char* videoDriver="dummy";
#if defined(STELLAR7_ENHANCED) && defined(_WIN32)
        if(argc==3 && std::string(argv[2])=="--windows-software") {
            videoDriver="windows";
            require(std::getenv("STELLAR7_HOST_RENDERER")
                && std::string(std::getenv("STELLAR7_HOST_RENDERER"))=="software","software renderer required");
        } else
#endif
        {require(argc==2,"resource directory required");}
        require(SDL_getenv("SDL_VIDEODRIVER")
            && std::string(SDL_getenv("SDL_VIDEODRIVER"))==videoDriver,"unexpected video driver");
        require(SDL_getenv("SDL_AUDIODRIVER") && std::string(SDL_getenv("SDL_AUDIODRIVER"))=="dummy","dummy audio required");
#ifdef STELLAR7_ENHANCED
        const bool safe=stellar7::enhancedSafeMode();
        require(safe||!stellar7::enhancedControllersEnabled(),"test must disable physical controllers");
#else
        require(stellar7::hostSafeMode(),"safe mode required");
        require(std::getenv("STELLAR7_HOST_CONTROLLERS") && std::string(std::getenv("STELLAR7_HOST_CONTROLLERS"))=="1","controller override required");
#endif
        const std::filesystem::path root(argv[1]);
        auto assets=naturalRoute::assets(root);
        assets.storyScenes=std::make_shared<const stellar7::StorySceneAssets>(stellar7::decodeStorySceneAssets(
            naturalRoute::read(root/"SCENEB1.RES"),naturalRoute::read(root/"SCENEA.RES"),
            {naturalRoute::read(root/"SCENEB2.RES"),naturalRoute::read(root/"SCENEB3.RES"),naturalRoute::read(root/"SCENEB5.RES")},
            naturalRoute::read(root/"SCENEC.RES"),naturalRoute::read(root/"VOICE.RES"),
            naturalRoute::read(root/"DRAXON.RES"),naturalRoute::read(root/"SCENEE.RES")));
        assets.attractVoiceAvailable=true;
        const auto art=stellar7::decodeNativeStartupAssets(naturalRoute::read(root/"STELART.RES"));
        const auto vga=stellar7::decodeTaggedPayloads(naturalRoute::read(root/"STELLAR.RES"),{'V','G','A',':'});
        stellar7::GameplayRunOptions options;
#ifdef STELLAR7_ENHANCED
        checkOptionsPages(assets);
        options.menuFeatures=stellar7::NativeMenuFeatures::enhancedMenus;
        options.nativeOptionsPath=std::filesystem::current_path()/"test-output"
            /(safe?"enhanced-shortcuts-safe":"enhanced-shortcuts-normal")/"enhanced.cfg";
        std::filesystem::create_directories(options.nativeOptionsPath.parent_path());
        auto legacyOptions=stellar7::EnhancedOptions{};
        legacyOptions.bindings[static_cast<std::size_t>(stellar7::EnhancedAction::reverse)].key="S";
        legacyOptions.bindings[static_cast<std::size_t>(stellar7::EnhancedAction::superPrimary)].key="X";
        legacyOptions.bindings[static_cast<std::size_t>(stellar7::EnhancedAction::menu)].key="Escape";
        stellar7::EnhancedOptionsStore(options.nativeOptionsPath).save(legacyOptions);
#else
        options.menuFeatures=stellar7::NativeMenuFeatures::releaseMenus;
#endif
        for(const bool earlyClose:{true,false}) {
            closeDuringStartup=earlyClose;focused=false;closeSent=false;observedTitle.clear();
#ifdef STELLAR7_ENHANCED
            enhancedPanelOpen=paused=dialogOpen=prefsOpen=usedCannonKey=false;shortcutStep=0;observedWindow=nullptr;
#endif
            menuStep=0;gameplayStep=0;keyEvents=0;gameplayFrames=0;menuReady=true;menuKeyHeld=false;started=Clock::now();nextInput=started;
            const auto status=stellar7::runSdlPlayableNativeEntry(assets,art,stellar7::decodeFrameCopyProfile(vga.at(0)),options);
            require(status==0 && closeSent,"window close did not exit normally");
            if(!earlyClose) {require(menuStep==3 && gameplayStep==3 && gameplayFrames>=2 && keyEvents>=4,"keyboard route missed menu/Begin/focus/close");}
#ifdef STELLAR7_ENHANCED
            if(!earlyClose) {require(briefingStep==13,"Enhanced briefing route incomplete");}
            if(!earlyClose) {require(shortcutStep==13 && !enhancedPanelOpen && !dialogOpen && !prefsOpen,"Enhanced shortcut route incomplete");}
#endif
            std::cout<<(earlyClose?"startup close":"intro/menu/Begin/focus/close")<<" PASS seconds="
                <<std::chrono::duration<double>(Clock::now()-started).count()<<" key_events="<<keyEvents<<'\n';
        }
        return 0;
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
