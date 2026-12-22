
#pragma once

#include "models/speed.hpp"

namespace gdapprox {

struct UfoParams {

    double gravityWeak = -0.086;
    double gravityStrong = -0.129;

    double accelSwitchVy = 1.9163980484008789;

    double flapTargetVy = 7.0;

    double vyMaxPlayerFrame = 8.0;
    double vyMinPlayerFrame = -6.4;
    double yScale = 0.225;
    double dxPerTick = 1.29825;

    static UfoParams normal() { return UfoParams{}; }

    static UfoParams mini() {
        UfoParams p;
        p.gravityWeak = -0.101;
        p.gravityStrong = -0.152;

        p.flapTargetVy = 6.8;

        p.vyMaxPlayerFrame = 9.412;
        p.vyMinPlayerFrame = -7.529;
        return p;
    }

    static UfoParams forSize(bool mini_) { return mini_ ? mini() : normal(); }

    double flapPostVy() const { return flapTargetVy + gravityStrong; }

    UfoParams withSpeed(double playerSpeed) const {
        UfoParams p = *this;
        p.dxPerTick = dxPerTickForSpeed(playerSpeed);
        p.accelSwitchVy = accelSwitchVyForSpeed(playerSpeed);
        return p;
    }
};

}
