#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GameObject.hpp>

using namespace geode::prelude;

static bool s_slow = false;

static bool on(char const* key) {
    return Mod::get()->getSettingValue<bool>(key);
}

// Margen de culling (más generoso = menos pop-in)
static constexpr float CULL_MARGIN = 250.f;

static bool isOffscreen(CCNode* node) {
    if (!node) return true;
    auto pos = node->convertToWorldSpace(CCPointZero);
    auto win = CCDirector::get()->getWinSize();
    return pos.x < -CULL_MARGIN || pos.y < -CULL_MARGIN ||
           pos.x > win.width + CULL_MARGIN || pos.y > win.height + CULL_MARGIN;
}

// ==================== PARTÍCULAS ====================
class $modify(CCParticleSystemQuad) {
    void draw() {
        if (PlayLayer::get()) {
            if (on("no-particles") || s_slow) return;
            if (on("cull") && isOffscreen(this)) return;
        }
        CCParticleSystemQuad::draw();
    }

    // Reduce densidad de partículas (ayuda FPS y velocidad de carga)
    bool initWithTotalParticles(unsigned int numberOfParticles, bool unk) {
        if (on("reduce-particles") && numberOfParticles > 20) {
            numberOfParticles = static_cast<unsigned int>(numberOfParticles * 0.45f);
            if (numberOfParticles < 8) numberOfParticles = 8;
        }
        return CCParticleSystemQuad::initWithTotalParticles(numberOfParticles, unk);
    }
};

// ==================== ESTELAS / TRAILS ====================
class $modify(CCMotionStreak) {
    void draw() {
        if (PlayLayer::get()) {
            if (on("no-trails") || s_slow) return;
            if (on("cull") && isOffscreen(this)) return;
        }
        CCMotionStreak::draw();
    }
};

// ==================== TEMBLOR DE CÁMARA ====================
class $modify(GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (on("no-shake")) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

// ==================== EFECTO DE MUERTE ====================
class $modify(PlayerObject) {
    void playDeathEffect() {
        if (PlayLayer::get() && on("no-death")) return;
        PlayerObject::playDeathEffect();
    }
};

// ==================== GLOW DE OBJETOS ====================
// Usamos m_hasNoGlow (miembro real de GameObject) + removeGlow
class $modify(GameObject) {
    void update(float dt) {
        GameObject::update(dt);
        if (on("no-glow") || s_slow) {
            if (!this->m_hasNoGlow) {
                this->m_hasNoGlow = true;
                this->removeGlow();
            }
        }
    }

    // También al crear/añadir glow
    void addGlow(std::string frame) {
        if (on("no-glow") || s_slow) {
            this->m_hasNoGlow = true;
            return;
        }
        GameObject::addGlow(frame);
    }

    void createGlow(std::string frame) {
        if (on("no-glow") || s_slow) {
            this->m_hasNoGlow = true;
            return;
        }
        GameObject::createGlow(frame);
    }
};

// ==================== PLAYLAYER (carga + auto FPS) ====================
class $modify(LitePlayLayer, PlayLayer) {
    struct Fields {
        float avg = 0.f;
        float timer = 0.f;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        s_slow = false;
        auto f = m_fields.self();
        f->avg = 0.f;
        f->timer = 0.f;

        // Optimización de carga: durante la creación de objetos desactivamos
        // dibujo de partículas/trails para reducir stutter al abrir el nivel
        bool fastLoad = on("fast-load");
        if (fastLoad) {
            s_slow = true;
        }

        bool result = PlayLayer::init(level, dontCreateObjects);

        if (fastLoad) {
            s_slow = false;
        }
        return result;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!on("auto")) {
            s_slow = false;
            return;
        }

        float real = CCDirector::get()->getDeltaTime();
        if (real <= 0.f || real > 0.5f) return;

        int64_t target = Mod::get()->getSettingValue<int64_t>("target-fps");
        if (target < 30) target = 30;
        float limit = 1.f / static_cast<float>(target);

        auto f = m_fields.self();
        f->avg = (f->avg == 0.f) ? real : (f->avg * 0.92f + real * 0.08f);
        f->timer += real;

        // Espera mínima entre cambios para evitar parpadeo
        if (f->timer < 2.5f) return;

        // Histeresis: más fácil activar slow que desactivar
        bool shouldSlow = s_slow
            ? (f->avg > limit * 1.04f)
            : (f->avg > limit * 1.18f);

        if (shouldSlow != s_slow) {
            s_slow = shouldSlow;
            f->timer = 0.f;
        }
    }
};
