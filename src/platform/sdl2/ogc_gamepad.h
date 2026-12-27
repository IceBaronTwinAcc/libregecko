#pragma once

#include "gex/game/input_bindings.h"

#include <cstdint>

namespace gex::sdl {

enum class OgcControllerKind { None, GameCube, Remote, Nunchuk, Classic };

struct OgcController {
    OgcControllerKind kind{};
    unsigned slot{};

    int profile() const {
        if (kind == OgcControllerKind::GameCube)
            return GEX_CONTROLLER_GAMECUBE;
        if (kind == OgcControllerKind::Classic)
            return GEX_CONTROLLER_WII_CLASSIC;
        return GEX_CONTROLLER_WII_NUNCHUK;
    }

    const char *mapping() const {
        switch (kind) {
        case OgcControllerKind::GameCube:
            return "a:b0,b:b2,x:b1,y:b3,rightshoulder:b6,start:b7,"
                   "lefttrigger:+a4,righttrigger:+a5,leftx:a0,lefty:a1,"
                   "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,";
        case OgcControllerKind::Remote:
            return "a:b3,leftshoulder:b0,lefttrigger:b2,righttrigger:b1,"
                   "start:b5,back:b4,guide:b6,dpup:h0.2,dpdown:h0.8,dpleft:h0.1,dpright:h0.4,";
        case OgcControllerKind::Nunchuk:
            return "a:b0,leftshoulder:b8,lefttrigger:b7,righttrigger:b1,"
                   "start:b5,back:b4,guide:b6,leftx:a0,lefty:a1,"
                   "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,";
        case OgcControllerKind::Classic:
            return "a:b1,b:b0,x:b10,y:b9,leftshoulder:b13,rightshoulder:b14,"
                   "lefttrigger:b11,righttrigger:b12,start:b5,back:b4,guide:b6,"
                   "leftx:a0,lefty:a1,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,";
        default:
            return nullptr;
        }
    }
};

inline OgcController ogc_controller(std::uint16_t vendor, std::uint16_t product) {
    // The devkitPro driver encodes the physical slot and expansion in its synthetic product ID.
    if (vendor != 0x057e)
        return {};
    const unsigned family = product >> 8, expansion = product & 255;
    if (family >= 1 && family <= 4 && expansion == 0)
        return {OgcControllerKind::GameCube, family - 1};
    if (family >= 5 && family <= 8) {
        if (expansion == 1)
            return {OgcControllerKind::Remote, family - 5};
        if (expansion == 2)
            return {OgcControllerKind::Nunchuk, family - 5};
        if (expansion == 3)
            return {OgcControllerKind::Classic, family - 5};
    }
    return {};
}

} // namespace gex::sdl
