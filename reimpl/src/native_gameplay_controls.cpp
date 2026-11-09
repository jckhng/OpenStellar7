#include "stellar7/native_session.hpp"
#include "stellar7/ui_text_work.hpp"
#include "stellar7/ui_fill_work.hpp"
#include "stellar7/ui_panel_work.hpp"
#include "stellar7/continue_work.hpp"
#include "playable_joystick.hpp"
#include "playable_pointer.hpp"
#include <stdexcept>
#include <utility>

namespace stellar7 {
namespace {
constexpr std::size_t mouseOption=0,joystickOption=1,musicOption=2,soundsOption=3;
constexpr std::int64_t controlFlipHorizon=240000;
constexpr Viewport screen{0,319,0,199};
constexpr std::int16_t buttonLeft=100,yesTop=63,noTop=99,continueTop=68;
constexpr std::int16_t buttonRight=217,yesHeight=30,noHeight=33;
constexpr std::int16_t widgetCenterX=161,upperCursorOffset=11,lowerCursorOffset=19;
}

void NativeGameplaySession::applyGameplayControl(GameplaySystemAction action) {
    if(!audio_->menuResources_ || !audio_->workPhase_) {throw std::invalid_argument("gameplay control lost retained settings/device phase");}
    auto& configuration=audio_->menuResources_->configuration;
    switch(action) {
    case GameplaySystemAction::zoom:model_.togglePlayableZoom();return;
    case GameplaySystemAction::toggleSounds:configuration.options[soundsOption]^=1;return;
    case GameplaySystemAction::toggleMusic:configuration.options[musicOption]^=1;break;
    case GameplaySystemAction::toggleAudio: {
        //8870: both OFF when either was ON; both ON only from both OFF.
        const auto enabled=configuration.options[musicOption]==0 && configuration.options[soundsOption]==0;
        configuration.options[musicOption]=configuration.options[soundsOption]=enabled?1:0;break;
    }
    case GameplaySystemAction::toggleMouse:
        if(audio_->pointerCapability_==NativePointerCapability::portablePointer) {configuration.options[mouseOption]^=1;}
        return;
    case GameplaySystemAction::toggleJoystick:
        if(audio_->joystick_) {
            if(configuration.options[joystickOption]!=0) {audio_->joystick_->disable();configuration.options[joystickOption]=0;}
            else {configuration.options[joystickOption]=audio_->joystick_->enable(joystickCounterSample(audio_->joystickSample_))?1:0;}
        }
        return;
    case GameplaySystemAction::pause:
    case GameplaySystemAction::abortMission:
    case GameplaySystemAction::quit:
        controlDialog_=action;controlDialogFresh_=true;controlArmed_=false;controlYes_=action==GameplaySystemAction::pause;controlPressed_.reset();
        controlSavedPages_=*pixels_;controlSavedPageRoles_=pages_;return;
    default:throw std::invalid_argument("unsupported gameplay control");
    }
    audio_->synchronizePlayableMusic(*audio_->workPhase_);
}

NativeSessionDelivery NativeGameplaySession::advanceGameplayControlDialog(const GameplayInput& requested,const std::size_t budget) {
    auto input=requested;
    const auto controls=audio_->joystickMenuInput({input.forward,input.reverse,input.confirm||input.fire,
        input.left,input.right,input.exit,input.pointer});
    input.forward=controls.up;input.reverse=controls.down;input.left=controls.left;input.right=controls.right;input.confirm=controls.confirm;
    if(!gameplayControlDialogActive() || !controlSavedPages_ || !controlSavedPageRoles_
        || !audio_->workPhase_ || budget==0 || budget>10000 || input.systemAction!=GameplaySystemAction::none) {
        throw std::invalid_argument("gameplay control dialog requires retained modal input");
    }
    NativeSessionDelivery delivery;delivery.firstSample=elapsedSamples();
    const bool pause=gameplayPaused();
    bool close=false,accept=false;
    const bool pointerEnabled=audio_->playablePointerEnabled()&&input.pointer;
    const bool pointerCancelled=(input.pointer&&input.pointer->phase==NativePointerPhase::cancel)
        ||audio_->takeJoystickCancellation();
    const bool pointerHeld=pointerEnabled&&!pointerCancelled&&(input.pointer->primary||input.pointer->secondary);
    std::optional<bool> pointerHit;
    if(pointerEnabled&&!pointerCancelled) {
        const auto p=input.pointer->position;
        const auto top=pause?continueTop:yesTop;
        if(p.x>=buttonLeft&&p.x<buttonRight&&p.y>=top&&p.y<top+yesHeight) {pointerHit=true;}
        else if(!pause&&p.x>=buttonLeft&&p.x<buttonRight&&p.y>=noTop&&p.y<noTop+noHeight) {pointerHit=false;}
    }
    const bool held=input.confirm||input.fire||input.exit||input.left||input.right||input.forward||input.reverse||pointerHeld;
    bool centerPointer=std::exchange(controlDialogFresh_,false);
    if(centerPointer) {
        //Do not arm on the synthetic opening poll: the initiating key must be released.
    } else if(pointerCancelled) {
        controlPressed_.reset();controlArmed_=false;
    } else if(!held) {
        if(controlPressed_) {close=true;accept=*controlPressed_;}
        controlArmed_=true;
    } else if(controlArmed_) {
        controlArmed_=false;
        if(input.exit) {close=true;}
        else if(input.forward||input.reverse) {
            if(!pause) {controlYes_=!controlYes_;centerPointer=true;}
        }
        else if(pointerHeld&&pointerHit) {controlYes_=*pointerHit;controlPressed_=*pointerHit;}
        else if(input.confirm||input.fire) {controlPressed_=pause||controlYes_;}
    }
    *pixels_=*controlSavedPages_;pages_=*controlSavedPageRoles_;
    if(close) {
        const auto action=controlDialog_;
        controlDialog_=GameplaySystemAction::none;controlPressed_.reset();controlSavedPages_.reset();controlSavedPageRoles_.reset();
        if(accept&&action==GameplaySystemAction::quit) {delivery.exitRequested=true;return delivery;}
        if(accept&&action==GameplaySystemAction::abortMission) {
            model_.abortPlayableMission();return advancePlayableTitle({},budget);
        }
    } else {
        pages_.beginModal();
        const auto back=pages_.backPage(),front=pages_.frontPage();
        pixels_->apply(std::vector<IndexedPageEffect>{RadarPageCopy{front,back,{0,0},320,200}});
        const auto& art=assets_.artGroups.at(0);
        const auto top=static_cast<std::int16_t>(pause?35:30);
        const UiPanelColors colors{{147,141,135,128,135,141,147},147,135,128};
        pixels_->apply(dialogPanelPageEffects(art.at(12),{64,top,193,static_cast<std::uint16_t>(pause?100:110)},back));
        pixels_->apply(uiFillOperations({78,static_cast<std::int16_t>(top+10),165,16},156,back).effects);
        pixels_->apply(uiBevelOperations({78,static_cast<std::int16_t>(top+10),165,16},colors,back).effects);
        const auto text=[&](std::string_view value,int y,std::uint8_t color) {
            const auto width=uiTextWidthOperations(assets_.titleFont,UiFontLayout::fixed,value).width;
            pixels_->apply(uiTextOperations(assets_.titleFont,UiFontLayout::fixed,value,
                {static_cast<std::int16_t>(160-width/2),static_cast<std::int16_t>(y)},color,back,screen).effects);
        };
        text(pause?"GAME PAUSED":controlDialog_==GameplaySystemAction::quit?"QUIT TO DOS?":"EXIT THIS MISSION?",top+15,128);
        const auto button=[&](std::string_view label,int y,bool yes) {
            const auto frame=yes?17U:19U;
            pixels_->apply(uiBitmapOperations(art.at(frame),{buttonLeft,static_cast<std::int16_t>(y)},screen,back).effects);
            if(controlPressed_&&*controlPressed_==yes) {
                if(yes) {pixels_->apply(uiBitmapOperations(art.at(22),{120,static_cast<std::int16_t>(y+5)},screen,back).effects);}
                else {pixels_->apply(continueVerticalBitmapOperations(art.at(22),{120,static_cast<std::int16_t>(y+12)},screen,back).effects);}
            }
            text(label,y+(yes?7:15),128);
        };
        button(pause?"CONTINUE":"YES",pause?continueTop:yesTop,true);
        if(!pause) {button("NO",noTop,false);}
        // The cursor hotspot follows the center of the reused Continue widget.
        const ProjectedPoint selected{widgetCenterX,static_cast<std::int16_t>(controlYes_
            ?(pause?continueTop:yesTop)+upperCursorOffset:noTop+lowerCursorOffset)};
        const auto cursor=pointerEnabled&&!pointerCancelled&&!centerPointer
            ?sourcePointerPosition(input.pointer->position):selected;
        if(centerPointer&&audio_->playablePointerEnabled()) {delivery.pointerPosition=selected;}
        pixels_->apply(uiBitmapOperations(art.at(0),cursor,screen,back).effects);
        pixels_->apply(std::vector<IndexedPageEffect>{RadarPageCopy{back,front,{0,0},320,200}});
    }
    //The world and allocation owners stay frozen; the shared device clock keeps running.
    auto flipped=clock_.renderPageFlip(*audio_->workPhase_,{PageFlipSynchronization::enabled,pages_.frontPage(),pages_.backPage(),
        0x3d4,PageFlipLayout::recoveredStartup,PageFlipWaitDomain::retainedProgram},controlFlipHorizon);
    delivery.samples=std::move(flipped.work.audio.samples);audio_->workPhase_=flipped.work.timing.phase;
    frame_.pixels=*retainedPagePixels(NativePageRole::front);
    delivery.presentations.push_back({elapsedSamples(),frame_});
    return delivery;
}
}
