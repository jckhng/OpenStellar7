#pragma once
#include "stellar7/gameplay.hpp"

namespace stellar7 {
//Ordinary gameplay dispatcher: source163E/1662 and1686/1694 tables.
inline bool isGameplayControl(GameplaySystemAction action) {
    return action>=GameplaySystemAction::zoom && action<=GameplaySystemAction::quit;
}
inline GameplaySystemAction gameplayControlKey(std::uint8_t scan,bool alt,bool control,bool gui,bool repeat) {
    if(repeat || gui) {return GameplaySystemAction::none;}
    if(control) {return !alt&&scan==0x24?GameplaySystemAction::toggleJoystick:GameplaySystemAction::none;}
    if(alt) {
        switch(scan) {
        case 0x1f:return GameplaySystemAction::toggleSounds;
        case 0x32:return GameplaySystemAction::toggleMusic;
        case 0x24:return GameplaySystemAction::toggleJoystick;
        case 0x20:return GameplaySystemAction::toggleMouse;
        case 0x10:return GameplaySystemAction::quit;
        case 0x19:return GameplaySystemAction::pause;
        default:return GameplaySystemAction::none;
        }
    }
    switch(scan) {
    case 0x2c:return GameplaySystemAction::zoom;
    case 0x19:return GameplaySystemAction::pause;
    case 0x3c:return GameplaySystemAction::toggleAudio;
    case 0x01:return GameplaySystemAction::abortMission;
    default:return GameplaySystemAction::none;
    }
}
}
