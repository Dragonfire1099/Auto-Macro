
#pragma once
#include "dp/selfshadow.hpp"

#include <cmath>
#include <utility>

namespace dp {
namespace gdcol {

struct PlayerSlot {
    Mem img;
    RingTouches rt;
    FlatSet<int> usedRings, gate, ever;
    std::vector<int> fireOrder;
    SelfShadow::EverRule everRule;
    bool holding[4] = {false, false, false, false};
    float dashRot = 0.0f, dashElapsed = 0.0f, dashSpinRate = 0.0f;
    bool dashOn = false, dashFirstDone = false;
    bool speedDirty = false;
    float pendingSpeed = 1.0f;
    Mem atButtons{0}, atEntry{0}, atExit{0};
    SelfShadow::StepPoint ptButtons, ptEntry;
    PlayerSlot() {}
};

inline void swapPlayer(SelfShadow& sh, PlayerSlot& s) {
    sh.p2Phase = !sh.p2Phase; sh.activatedChanged();
    std::swap(sh.img.b, s.img.b);
    std::swap(sh.rt, s.rt);
    std::swap(sh.usedRings, s.usedRings);
    std::swap(sh.fireOrder, s.fireOrder);
    std::swap(sh.gate, s.gate);
    std::swap(sh.ever, s.ever);
    std::swap(sh.everRule, s.everRule);
    for (int k = 0; k < 4; ++k) std::swap(sh.holding[k], s.holding[k]);
    std::swap(sh.dashRot, s.dashRot); std::swap(sh.dashElapsed, s.dashElapsed); std::swap(sh.dashSpinRate, s.dashSpinRate);
    std::swap(sh.dashOn, s.dashOn); std::swap(sh.dashFirstDone, s.dashFirstDone);
    std::swap(sh.speedDirty, s.speedDirty); std::swap(sh.pendingSpeed, s.pendingSpeed);
    std::swap(sh.atButtons.b, s.atButtons.b); std::swap(sh.atEntry.b, s.atEntry.b); std::swap(sh.atExit.b, s.atExit.b);
    std::swap(sh.ptButtons, s.ptButtons); std::swap(sh.ptEntry, s.ptEntry);
}

inline void copyAttributes(Mem& d, const Mem& s, const Layer& L, int& unsupported) {
    Ctx c(d);
    c.L = L;
    d.u8(0x7e9, 1);
    d.f64(po::Time, s.f64(po::Time));
    d.f32(0xa98, s.f32(0xa98)); d.f32(0xa9c, s.f32(0xa9c));
    setPosition(d, s.f32(po::PosX), s.f32(po::PosY));
    d.f32(0xa00, s.f32(0xa00)); d.f32(0xa04, s.f32(0xa04));
    playerFlipGravity(c, s.u8(po::Upside), true);
    setLeftward(d, s.u8(po::Leftward));
    toggleMode(c, kShip, s.u8(kShip) != 0);
    toggleMode(c, kUfo, s.u8(kUfo) != 0);
    toggleMode(c, kBall, s.u8(kBall) != 0);
    toggleMode(c, kWave, s.u8(kWave) != 0);
    toggleMode(c, kRobot, s.u8(kRobot) != 0);
    toggleMode(c, kSpider, s.u8(kSpider) != 0);
    toggleMode(c, kSwing, s.u8(kSwing) != 0);
    upd::updateTimeMod(d, s.f32(0x9fc));
    togglePlayerScale(c, s.f32(0x9f8) != 1.0f);
    setYVelocity(d, s.f64(po::Vy));
    d.u8(0x7e9, 0);
    d.u8(0x98d, s.u8(0x98d));
    d.u8(0x98e, s.u8(0x98e));
    unsupported += c.unsupported;
}

class DualShadow {
public:
    SelfShadow* sh = nullptr;
    PlayerSlot two;
    bool active = false;
    bool twoPlayer = false;
    bool own2 = false;
    uint8_t press2 = 0, release2 = 0;
    bool ghost2 = false;
    bool unlink = false;
    bool unlinkOpt = false;
    bool born = false;
    bool ended = false;
    int endedIn = 0;
    bool everBorn = false;
    int inPass = 1;
    int unsupported = 0;
    std::vector<uint8_t> tmpl;
    DualHooks hooks;

    DualShadow() {
        hooks.self = this;
        hooks.flip = [](void* s, Ctx& c, uint8_t up, bool p3) { static_cast<DualShadow*>(s)->partnerFlip(c, up, p3); };
        hooks.willSwitch = [](void* s, Ctx& c, int type) { static_cast<DualShadow*>(s)->willSwitch(c, type); };
        hooks.portal = [](void* s, Ctx& c, bool on) { static_cast<DualShadow*>(s)->portal(c, on); };
        tmpl.assign(tmpl::kImageBytes, 0);
        auto hv = [](char ch) { return ch <= '9' ? ch - '0' : (ch | 0x20) - 'a' + 10; };
        for (size_t i = 0; i < tmpl::kImageBytes; ++i) tmpl[i] = (uint8_t)(hv(tmpl::kImageHex[2 * i]) * 16 + hv(tmpl::kImageHex[2 * i + 1]));
        freshen(tmpl);
        two.img.b = tmpl;
    }

    static void freshen(std::vector<uint8_t>& b) {
        Mem m; m.b = b;
        for (size_t o : {(size_t)0xae4, (size_t)0xaec, (size_t)0xaf0, (size_t)0xaf4, (size_t)0xaf8, (size_t)0xb7c, (size_t)0xb80, (size_t)0xb84, (size_t)0xb88, (size_t)0xb90, (size_t)0x9d0}) m.i32(o, 0);
        m.i32(0x690, -1);
        for (size_t o = 0x358; o < 0x368; o += 4) m.i32(o, 0);
        m.u8(0x671, 0);
        m.i32(0xac4, 0); m.f32(0xae0, 0.0f);
        m.f64(0xa18, 0.0);
        m.u8(0xa30, 0); m.u8(0x7f0, 0); m.u8(0xb40, 0); m.u8(0xb41, 0);
        m.u8(0xaa0, 1);
        m.f32(0xc44, 0.0f);
        b = m.b;
    }

    void seedTwo(const std::vector<uint8_t>& img) { two.img.b = img; everBorn = true; active = true; }

    void head(const SelfIn& in1, SelfOut& o1, SelfOut& o2) {
        sh->dualH = &hooks;
        inPass = 1;
        const double lt0 = sh->layerTime; const int fs0 = sh->frameSteps, pf0 = sh->prevFrameSteps;
        sh->stepHead(in1, o1);
        if (!active) return;
        const double lt1 = sh->layerTime; const int fs1 = sh->frameSteps, pf1 = sh->prevFrameSteps;
        SelfIn in2 = stepIn(in1);
        if (twoPlayer && own2) { in2.press1 = press2; in2.release1 = release2; }
        else { in2.press1 = in1.press1; in2.release1 = in1.release1; }
        in2.ctrl = in1.ctrl2;
        swapPlayer(*sh, two); inPass = 2;
        sh->layerTime = lt0; sh->frameSteps = fs0; sh->prevFrameSteps = pf0;
        sh->stepHead(in2, o2);
        swapPlayer(*sh, two); inPass = 1;
        sh->layerTime = lt1; sh->frameSteps = fs1; sh->prevFrameSteps = pf1;
    }

    void tail(const SelfIn& in1, SelfOut& o1, SelfOut& o2) {
        sh->dualH = &hooks;
        born = false; ended = false;
        const bool wasActive = active;
        std::memcpy(two.img.b.data() + 0x9d8, sh->img.b.data() + 0x9d8, 16);
        inPass = 1;
        sh->stepTail(in1, o1);
        if (wasActive && active) {
            SelfIn in2 = stepIn(in1);
            auto wp = std::move(sh->worldPhase);
            sh->worldPhase = nullptr;
            swapPlayer(*sh, two); inPass = 2;
            sh->stepTail(in2, o2);
            swapPlayer(*sh, two); inPass = 1;
            sh->worldPhase = std::move(wp);
            if (ended && endedIn == 2) {

                Mem& d = sh->img;
                d.f32(0xa00, d.f32(po::PosX));
                d.f32(0xa04, d.f32(po::PosY));
                if (in1.end >= 0 ? in1.end != 0 : in1.tick % sh->frameLen == sh->frameEndMod) { d.f32(0xa98, d.f32(po::PosX)); d.f32(0xa9c, d.f32(po::PosY)); }
            }
        } else if (born) {

            Mem& d = two.img;
            d.f32(0xa10, d.f32(0x38));
            upd::updateRotation(d, in1.dt);
            d.f32(0xa00, d.f32(po::PosX));
            d.f32(0xa04, d.f32(po::PosY));
            if (in1.end >= 0 ? in1.end != 0 : in1.tick % sh->frameLen == sh->frameEndMod) { d.f32(0xa98, d.f32(po::PosX)); d.f32(0xa9c, d.f32(po::PosY)); }
        }

        if (sh->speedDirty && !two.speedDirty) { two.speedDirty = true; two.pendingSpeed = sh->pendingSpeed; }
        else if (two.speedDirty && !sh->speedDirty) { sh->speedDirty = true; sh->pendingSpeed = two.pendingSpeed; }
        if (active && !born && !o1.died && !o2.died) repel();
        if (o2.died && !ghost2) o1.died = true;
        o1.unsupported += unsupported;
        if (unsupported) o1.unsupportedBy[1104] += unsupported;
        unsupported = 0;
    }

private:
    static SelfIn stepIn(const SelfIn& in1) {
        SelfIn in2;
        in2.tick = in1.tick; in2.dt = in1.dt; in2.head = in1.head; in2.end = in1.end; in2.recordGameEvents = in1.recordGameEvents;
        return in2;
    }
    static bool sameModes(const Mem& a, const Mem& b) {
        for (size_t f : {(size_t)kShip, (size_t)kBall, (size_t)kUfo, (size_t)kSpider, (size_t)kRobot, (size_t)kSwing}) if (a.u8(f) != b.u8(f)) return false;
        return true;
    }

    void partnerFlip(Ctx& c, uint8_t up, bool p3) {
        if (!active || unlink || twoPlayer) return;
        Mem& O = two.img;
        if (!sameModes(c.P, O)) return;
        Ctx co(O);
        co.L = c.L;
        playerFlipGravity(co, up ? 0 : 1, p3);
        unsupported += co.unsupported;
    }

    void willSwitch(Ctx& c, int type) {
        if (!active || twoPlayer || unlink) return;
        const Mem& O = two.img;
        bool same = false;
        switch (type) {
        case 5: same = O.u8(kShip) != 0; break;
        case 6: same = !O.u8(kShip) && !O.u8(kUfo) && !O.u8(kWave) && !O.u8(kSwing) && !O.u8(kBall) && !O.u8(kRobot) && !O.u8(kSpider); break;
        case 0x10: same = O.u8(kBall) != 0; break;
        case 0x13: same = O.u8(kUfo) != 0; break;
        case 0x1b: same = O.u8(kRobot) != 0; break;
        case 0x21: same = O.u8(kSpider) != 0; break;
        case 0x29: same = O.u8(kSwing) != 0; break;
        default: break;
        }
        if (same) playerFlipGravity(c, O.u8(po::Upside) ? 0 : 1, true);
    }

    void portal(Ctx& c, bool on) {
        if (on == active) return;
        if (on) {
            Mem& d = two.img;
            if (!everBorn) { d.b = tmpl; everBorn = true; }
            const Mem& p1 = c.P;
            copyAttributes(d, p1, c.L, unsupported);
            Ctx cd(d);
            cd.L = c.L;

            if (!unlinkOpt) { playerFlipGravity(cd, p1.u8(po::Upside) ? 0 : 1, true); setYVelocity(d, -p1.f64(po::Vy)); }
            else { playerFlipGravity(cd, p1.u8(po::Upside), true); setYVelocity(d, p1.f64(po::Vy)); }
            unsupported += cd.unsupported;
            d.u8(po::G, 0);
            d.u8(po::G2, 0);
            if (d.u8(kWave)) d.u8(0x5a0, 0);
            d.u8(0xaa1, 1);
            if (g_fixGravityBug != 0) d.u8(0x561, 1);
            two.holding[1] = two.holding[2] = two.holding[3] = false;
            if (twoPlayer) {

                if (!d.u8(bo::InputsLocked)) two.holding[1] = false;
                if (!d.u8(bo::ControlsDisabled)) {
                    d.u8(0x98d, 0); d.u8(0x98e, 0); d.u8(0x9a4, 1);
                    if (d.u8(bo::Dashing)) { Ctx ce(d); ce.L = c.L; upd::stopDashing(ce); two.dashOn = false; unsupported += ce.unsupported; }
                }
            }
            active = true; born = true;
            return;
        }

        if (inPass == 2) {
            Mem& p1 = two.img;
            copyAttributes(p1, c.P, c.L, unsupported);
            if (c.P.u8(kWave) && p1.u8(kWave)) upd::setRot(p1, upd::getRot(c.P));
            for (int k = 1; k <= 3; ++k) sh->holding[k] = false;
        } else {
            if (c.P.u8(kWave)) ++unsupported;
            for (int k = 1; k <= 3; ++k) two.holding[k] = false;
        }
        two.img.u8(0xaa1, 0);
        active = false; ended = true; endedIn = inPass;
    }

    void repel() {
        Mem& A = sh->img;
        Mem& B = two.img;
        if (twoPlayer || !A.u8(kBall) || !B.u8(kBall) || A.u8(po::Upside) != B.u8(po::Upside)) return;
        const float r = A.f32(0x9f8) * 30.0f * 0.5f + B.f32(0x9f8) * 30.0f * 0.5f + 5.0f;
        if (!(std::fabs(A.f32(po::PosY) - B.f32(po::PosY)) < r)) return;
        Mem* t = nullptr;
        if (A.u8(po::G2)) t = &B;
        else if (B.u8(po::G2)) t = &A;
        if (!t) return;
        Ctx ct(*t);
        ct.L = sh->L;
        playerFlipGravity(ct, t->u8(po::Upside) ? 0 : 1, true);
        setYVelocity(*t, t->u8(po::Upside) ? 2.0 : -2.0);
        unsupported += ct.unsupported;
    }
};

}
}
