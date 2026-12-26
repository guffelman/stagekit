#pragma once

#include "body.hpp"

#ifdef __wasm__
#define BODY_EXPORT(name) __attribute__((export_name(#name)))
#else
#define BODY_EXPORT(name)
#endif

extern "C" {
BODY_EXPORT(create) int bodyCreate(int joints);
BODY_EXPORT(release) void bodyRelease(int body);
BODY_EXPORT(parents) int* bodyParents(int body);
BODY_EXPORT(flesh) body::Flesh* bodyFlesh(int body);
BODY_EXPORT(input) body::Matrix* bodyInput(int body);
BODY_EXPORT(output) body::Matrix* bodyOutput(int body);
BODY_EXPORT(step) void bodyStep(int body, float seconds);
BODY_EXPORT(ease) void bodyEase(int body, float seconds);
BODY_EXPORT(lean) void bodyLean(int body, float x, float y, float z, float angleX, float angleY, float angleZ);
BODY_EXPORT(reel) void bodyReel(int body);
BODY_EXPORT(collapse) void bodyCollapse(int body);
BODY_EXPORT(rise) void bodyRise(int body);
BODY_EXPORT(ground) void bodyGround(int body, float x, float y, float z, float upX, float upY, float upZ);
BODY_EXPORT(carry) void bodyCarry(int body, float x, float y, float z, float share, float poise, float tiltX, float tiltY,
                              float tiltZ);
BODY_EXPORT(hit) void bodyHit(int body, float x, float y, float z, float pushX, float pushY, float pushZ);
}
