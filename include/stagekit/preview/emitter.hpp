#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "stagekit/formats/particle_style.hpp"

namespace stagekit {

struct Dot {
    int age = -1;
    int life = 1;
    float time = 0;
    Vec3 place;
    Vec3 velocity;
    Vec3 lasting;
    Vec3 speed;
    Vec3 moment;
    float inertia = 1;
    float drag = 1;
    Vec2 scale{1, 1};
    Vec2 fullScale{1, 1};
    float angle = 0;
    float turnSpeed = 0;
    float flicker = 1;
    float alpha = 1;
    unsigned variety = 0;
    bool isChild = false;
    std::size_t texture = 0;
    Color primary{};
    Color secondary{};
};

class Chance {
public:
    [[nodiscard]] float part() { return part_(source_); }
    [[nodiscard]] float around() { return part() * 2 - 1; }
    [[nodiscard]] float half() { return part() - 0.5F; }
    [[nodiscard]] float angle() { return around() * std::numbers::pi_v<float>; }
    [[nodiscard]] Vec3 point() {
        const float x = half();
        const float y = half();
        return {x, y, half()};
    }

private:
    std::minstd_rand source_;
    std::uniform_real_distribution<float> part_{0, 1};
};

class Force {
public:
    Force(const ForceStyle& style, const Vec3& emitter, const Matrix& turned);

    void apply(Dot& dot, Chance& chance) const;

private:
    [[nodiscard]] Vec3 pull(const Dot& dot, Chance& chance) const;
    [[nodiscard]] float fade(float time) const;

    ForceStyle style_;
    Vec3 center_;
    Matrix axes_;
};

class Emitter {
public:
    explicit Emitter(const Particle& particle);

    void step();

    [[nodiscard]] const ParticleStyle& style() const { return style_; }
    [[nodiscard]] const std::vector<Dot>& dots() const { return dots_; }
    [[nodiscard]] const std::vector<Dot>& children() const { return children_; }
    [[nodiscard]] int tick() const { return tick_; }
    [[nodiscard]] Vec3 direction() const { return turned_.direction(style_.emitter.direction); }

private:
    struct Birth {
        Vec3 place;
        Vec3 fromAxis;
    };

    void applyCurves();
    void emit();
    [[nodiscard]] int birthCount();
    [[nodiscard]] Birth birth(int index, int count);
    [[nodiscard]] Birth sphereBirth(int index);
    [[nodiscard]] Birth onSphere(float up, float around);
    [[nodiscard]] float distance(int power);
    [[nodiscard]] Dot newDot(const Birth& birth);
    [[nodiscard]] Dot newChild(const Dot& parent);
    [[nodiscard]] bool age(Dot& dot);
    void push(Dot& dot);
    void change(Dot& dot);
    void changeChild(Dot& dot) const;
    void paint(Dot& dot) const;
    void addChildren(const Dot& parent);

    ParticleStyle style_;
    EmitterStyle now_;
    Matrix turned_;
    Matrix aimed_;
    std::vector<Force> forces_;
    std::vector<Dot> dots_;
    std::vector<Dot> children_;
    Chance chance_;
    float scale_ = 1;
    float owed_ = 0;
    int tick_ = 0;
    int waited_ = 0;
    int paused_ = 0;
};

}  // namespace stagekit
