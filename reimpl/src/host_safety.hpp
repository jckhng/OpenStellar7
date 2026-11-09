#pragma once
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace stellar7 {
inline bool hostSafeMode() {
    const auto* value=std::getenv("STELLAR7_SAFE_MODE");
    if(value) {return std::strcmp(value,"0")!=0;}
#ifdef _WIN32
    // Contain the reported desktop lockup until hardware startup is qualified.
    return true;
#else
    return false;
#endif
}
inline bool hostControllersEnabled() {
    if(hostSafeMode()) {return false;}
    const auto* value=std::getenv("STELLAR7_HOST_CONTROLLERS");
    if(!value) {return true;}
    if(std::strcmp(value,"0")==0) {return false;}
    if(std::strcmp(value,"1")==0) {return true;}
    throw std::invalid_argument("STELLAR7_HOST_CONTROLLERS requires 0 or 1");
}
}
