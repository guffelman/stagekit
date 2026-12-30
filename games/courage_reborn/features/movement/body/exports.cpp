#include "exports.hpp"

namespace {

body::Body s_bodies[body::kMaxBodies];

}  // namespace

int bodyCreate(int joints) {
    if (joints < 1 || joints > body::kMaxJoints) {
        return -1;
    }
    for (int index = 0; index < body::kMaxBodies; ++index) {
        if (!s_bodies[index].used()) {
            s_bodies[index].start(joints);
            return index;
        }
    }
    return -1;
}

void bodyRelease(int body) { s_bodies[body].stop(); }
int* bodyParents(int body) { return s_bodies[body].parents(); }
body::Flesh* bodyFlesh(int body) { return s_bodies[body].flesh(); }
body::Matrix* bodyInput(int body) { return s_bodies[body].input(); }
body::Matrix* bodyOutput(int body) { return s_bodies[body].output(); }
void bodyStep(int body, float seconds) { s_bodies[body].step(seconds); }
void bodyEase(int body, float seconds) { s_bodies[body].ease(seconds); }
void bodyLean(int body, float x, float y, float z, float angleX, float angleY, float angleZ) {
    s_bodies[body].lean({x, y, z}, {angleX, angleY, angleZ});
}
void bodyReel(int body) { s_bodies[body].reel(); }
void bodyCollapse(int body) { s_bodies[body].collapse(); }
void bodyRise(int body) { s_bodies[body].rise(); }
void bodyGround(int body, float x, float y, float z, float upX, float upY, float upZ) {
    s_bodies[body].setGround({x, y, z}, {upX, upY, upZ});
}
void bodyHit(int body, float x, float y, float z, float pushX, float pushY, float pushZ) {
    s_bodies[body].hit({{x, y, z}, {pushX, pushY, pushZ}});
}
void bodyCarry(int body, float x, float y, float z, float share, float poise, float tiltX,
               float tiltY, float tiltZ) {
    s_bodies[body].carry({x, y, z}, share, poise, {tiltX, tiltY, tiltZ});
}
