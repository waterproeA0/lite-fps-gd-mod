#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

static bool s_slow = false;

static bool on(char const* key) {
    return Mod::get()->getSettingValue<bool>(key);
}

class $modify(CCParticleSystemQuad) {
    void draw() {
        if (PlayLayer::get()) {
            if (on("no-particles") || s_slow) return;
            if (on("cull")) {
                auto pos = this->convertToWorldSpace(CCPointZero);
                auto win = CCDirector::get()->getWinSize();
                constexpr float m = 300.f;
                if (pos.x < -m || pos.y < -m || pos.x > win.width + m || pos.y > win.height + m) return;
            }
        }
        CCParticleSystemQuad::draw();
    }
};

class $modify(CCMotionStreak) {
    void draw() {
        if (PlayLayer::get() && (on("no-trails") || s_slow)) return;
        CCMotionStreak::draw();
    }
};

class $modify(GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (on("no-shake")) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (PlayLayer::get() && on("no-death")) return;
        PlayerObject::playDeathEffect();
    }
};

class $modify(LitePlayLayer, PlayLayer) {
    struct Fields {
        float avg = 0.f;
        float timer = 0.f;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        s_slow = false;
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!on("auto")) {
            s_slow = false;
            return;
        }
        float real = CCDirector::get()->getDeltaTime();
        float limit = 1.f / Mod::get()->getSettingValue<int64_t>("target-fps");
        auto f = m_fields.self();
        f->avg = f->avg == 0.f ? real : f->avg * 0.95f + real * 0.05f;
        f->timer += real;
        // Espera entre cambios para que no parpadee
        if (f->timer < 3.f) return;
        bool slow = s_slow ? f->avg > limit * 1.03f : f->avg > limit * 1.15f;
        if (slow != s_slow) {
            s_slow = slow;
            f->timer = 0.f;
        }
    }
};
