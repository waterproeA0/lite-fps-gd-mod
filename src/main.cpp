#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

using namespace geode::prelude;

namespace {
    // Values read from Geode settings are cached. Draw hooks can run thousands
    // of times per frame, so they must not query Mod::get() for every sprite.
    struct RuntimeSettings {
        std::string profile = "Intelligent";
        bool languageSpanish = true;
        bool cullParticles = true;
        bool cullSprites = true;
        bool noParticles = false;
        bool reduceParticles = true;
        bool noTrails = false;
        bool noShake = false;
        bool noDeath = false;
        bool fastLoad = true;
        int targetFps = 60;
        int resolutionScale = 100;
        int loadParticleBudget = 20;
        int particleQuality = 100;
        int particleCullMargin = 300;
        int spriteCullMargin = 128;
        int adaptiveThreshold = 112;
        bool enableAdaptive = true;
        int aggressiveParticleBudget = 30;
        int balancedParticleBudget = 75;
        int intelligentParticleBudget = 50;
        int adaptiveCheckInterval = 1500;
    };

    RuntimeSettings s_cfg;
    bool s_fastLoading = false;
    bool s_adaptiveLow = false;
    float s_originalContentScale = 1.f;
    bool s_contentScaleCaptured = false;

    constexpr float FRAME_SAMPLE_MAX = 0.5f;
    constexpr float SETTINGS_REFRESH_INTERVAL = 0.5f;

    void refreshSettings() {
        auto mod = Mod::get();
        s_cfg.profile = mod->getSettingValue<std::string>("profile");
        s_cfg.languageSpanish = mod->getSettingValue<bool>("language-spanish");
        s_cfg.cullParticles = mod->getSettingValue<bool>("cull");
        s_cfg.cullSprites = mod->getSettingValue<bool>("cull-sprites");
        s_cfg.noParticles = mod->getSettingValue<bool>("no-particles");
        s_cfg.reduceParticles = mod->getSettingValue<bool>("reduce-particles");
        s_cfg.noTrails = mod->getSettingValue<bool>("no-trails");
        s_cfg.noShake = mod->getSettingValue<bool>("no-shake");
        s_cfg.noDeath = mod->getSettingValue<bool>("no-death");
        s_cfg.fastLoad = mod->getSettingValue<bool>("fast-load");
        s_cfg.targetFps = static_cast<int>(mod->getSettingValue<int64_t>("target-fps"));
        s_cfg.resolutionScale = static_cast<int>(mod->getSettingValue<int64_t>("resolution-scale"));
        s_cfg.loadParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("load-particle-budget"));
        s_cfg.particleQuality = static_cast<int>(mod->getSettingValue<int64_t>("particle-quality"));
        s_cfg.particleCullMargin = static_cast<int>(mod->getSettingValue<int64_t>("cull-particle-margin"));
        s_cfg.spriteCullMargin = static_cast<int>(mod->getSettingValue<int64_t>("cull-sprite-margin"));
        s_cfg.adaptiveThreshold = static_cast<int>(mod->getSettingValue<int64_t>("adaptive-threshold"));
        s_cfg.enableAdaptive = mod->getSettingValue<bool>("enable-adaptive");
        s_cfg.aggressiveParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("aggressive-particle-budget"));
        s_cfg.balancedParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("balanced-particle-budget"));
        s_cfg.intelligentParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("intelligent-particle-budget"));
        s_cfg.adaptiveCheckInterval = static_cast<int>(mod->getSettingValue<int64_t>("adaptive-check-interval"));

        s_cfg.targetFps = std::clamp(s_cfg.targetFps, 30, 240);
        s_cfg.resolutionScale = std::clamp(s_cfg.resolutionScale, 40, 100);
        s_cfg.loadParticleBudget = std::clamp(s_cfg.loadParticleBudget, 10, 60);
        s_cfg.particleQuality = std::clamp(s_cfg.particleQuality, 30, 100);
        s_cfg.particleCullMargin = std::clamp(s_cfg.particleCullMargin, 0, 1000);
        s_cfg.spriteCullMargin = std::clamp(s_cfg.spriteCullMargin, 0, 600);
        s_cfg.adaptiveThreshold = std::clamp(s_cfg.adaptiveThreshold, 102, 150);
        s_cfg.aggressiveParticleBudget = std::clamp(s_cfg.aggressiveParticleBudget, 10, 60);
        s_cfg.balancedParticleBudget = std::clamp(s_cfg.balancedParticleBudget, 30, 100);
        s_cfg.intelligentParticleBudget = std::clamp(s_cfg.intelligentParticleBudget, 10, 80);
        s_cfg.adaptiveCheckInterval = std::clamp(s_cfg.adaptiveCheckInterval, 500, 5000);
    }

    bool isAggressive() {
        return s_cfg.profile == "Aggressive";
    }

    bool isIntelligent() {
        return s_cfg.profile == "Intelligent";
    }

    bool isBalanced() {
        return s_cfg.profile == "Balanced";
    }

    bool shouldReduceVisuals() {
        return isAggressive() || (isIntelligent() && s_adaptiveLow);
    }

    bool shouldDisableParticles() {
        // Do not let the presets silently hide every particle. Their particle
        // budgets are applied to systems when they are initialized; the
        // explicit user switch is the only runtime full-disable option.
        return s_cfg.noParticles;
    }

    bool shouldDisableTrails() {
        return s_cfg.noTrails || shouldReduceVisuals();
    }

    // Test the transformed corners, not just a node's anchor point. This keeps
    // large, scaled and rotated sprites visible while they overlap the viewport.
    bool isOutsideViewport(CCNode* node, float margin) {
        if (!node) return true;

        auto director = CCDirector::get();
        if (!director) return false;

        const auto size = node->getContentSize();
        const auto origin = node->convertToWorldSpace(CCPointZero);
        if (size.width <= 0.f || size.height <= 0.f) {
            const auto win = director->getWinSize();
            return origin.x < -margin || origin.y < -margin ||
                   origin.x > win.width + margin || origin.y > win.height + margin;
        }

        const CCPoint localCorners[4] = {
            CCPointMake(0.f, 0.f),
            CCPointMake(size.width, 0.f),
            CCPointMake(0.f, size.height),
            CCPointMake(size.width, size.height)
        };

        float minX = std::numeric_limits<float>::max();
        float minY = std::numeric_limits<float>::max();
        float maxX = std::numeric_limits<float>::lowest();
        float maxY = std::numeric_limits<float>::lowest();

        for (auto const& corner : localCorners) {
            const auto world = node->convertToWorldSpace(corner);
            minX = std::min(minX, world.x);
            minY = std::min(minY, world.y);
            maxX = std::max(maxX, world.x);
            maxY = std::max(maxY, world.y);
        }

        const auto win = director->getWinSize();
        return maxX < -margin || maxY < -margin ||
               minX > win.width + margin || minY > win.height + margin;
    }

    bool shouldCullParticle(CCNode* node) {
        return s_cfg.cullParticles && isOutsideViewport(node, static_cast<float>(s_cfg.particleCullMargin));
    }

    // Cocos2d content scale is not native framebuffer downscaling. It remains
    // opt-in and can be restored to 100% if it causes layout/asset issues.
    void applyExperimentalContentScale() {
        auto director = CCDirector::get();
        if (!director) return;

        if (!s_contentScaleCaptured) {
            const float current = director->getContentScaleFactor();
            if (current > 0.f) s_originalContentScale = current;
            s_contentScaleCaptured = true;
        }

        director->setContentScaleFactor(
            s_originalContentScale * (static_cast<float>(s_cfg.resolutionScale) / 100.f)
        );
    }

    float getParticleBudgetMultiplier() {
        float multiplier = 1.f;

        // Loading reduction is independent from the selected gameplay profile.
        if (s_fastLoading) {
            multiplier *= static_cast<float>(s_cfg.loadParticleBudget) / 100.f;
        }

        if (s_cfg.reduceParticles) {
            float profileMultiplier = 1.f;
            if (isAggressive()) {
                profileMultiplier = static_cast<float>(s_cfg.aggressiveParticleBudget) / 100.f;
            } else if (isBalanced()) {
                profileMultiplier = static_cast<float>(s_cfg.balancedParticleBudget) / 100.f;
            } else if (isIntelligent() && s_adaptiveLow) {
                profileMultiplier = static_cast<float>(s_cfg.intelligentParticleBudget) / 100.f;
            }
            multiplier *= profileMultiplier;
            multiplier *= static_cast<float>(s_cfg.particleQuality) / 100.f;
        }

        return std::clamp(multiplier, 0.05f, 1.f);
    }
}

// Particle systems: lower their allocated capacity during level creation and
// skip their draw call when the emitter is safely outside the camera view.
class $modify(CCParticleSystemQuad) {
    void draw() {
        if (s_fastLoading) return;
        if (PlayLayer::get()) {
            if (shouldDisableParticles() || shouldCullParticle(this)) return;
        }
        CCParticleSystemQuad::draw();
    }

    bool initWithTotalParticles(unsigned int numberOfParticles, bool unk) {
        if (numberOfParticles > 8u) {
            const float multiplier = getParticleBudgetMultiplier();
            if (multiplier < 0.999f) {
                const auto reduced = static_cast<unsigned int>(
                    static_cast<float>(numberOfParticles) * multiplier
                );
                numberOfParticles = std::max(4u, reduced);
            }
        }
        return CCParticleSystemQuad::initWithTotalParticles(numberOfParticles, unk);
    }
};

// General sprite culling is restricted to gameplay and has a generous margin.
// It affects rendering only: updates, collision checks and object logic continue.
class $modify(LiteFPSSprite, CCSprite) {
    void draw() {
        if (s_fastLoading) return;
        if (PlayLayer::get()) {
            const auto size = getContentSize();
            // These cases provably have no sprite area to submit.
            if (getScaleX() == 0.f || getScaleY() == 0.f ||
                size.width <= 0.f || size.height <= 0.f) {
                return;
            }

            // Optional fast-out for unbatched sprites (HUD, effects and some
            // modded content). Most normal level objects are batched by GD.
            if (!s_fastLoading && s_cfg.cullSprites &&
                isOutsideViewport(this, static_cast<float>(s_cfg.spriteCullMargin))) {
                return;
            }
        }
        CCSprite::draw();
    }
};

class $modify(CCMotionStreak) {
    void draw() {
        if (s_fastLoading) return;
        if (PlayLayer::get()) {
            if (shouldDisableTrails() || shouldCullParticle(this)) return;
        }
        CCMotionStreak::draw();
    }
};

class $modify(GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (s_cfg.noShake || shouldReduceVisuals()) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (PlayLayer::get() && (s_cfg.noDeath || shouldReduceVisuals())) return;
        PlayerObject::playDeathEffect();
    }
};

class $modify(LiteFPSPlayLayer, PlayLayer) {
    struct Fields {
        float averageFrameTime = 0.f;
        float decisionTimer = 0.f;
        float settingsRefreshTimer = 0.f;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        refreshSettings();
        s_adaptiveLow = false;
        s_fastLoading = s_cfg.fastLoad;

        auto fields = m_fields.self();
        fields->averageFrameTime = 0.f;
        fields->decisionTimer = 0.f;
        fields->settingsRefreshTimer = 0.f;

        const auto start = std::chrono::steady_clock::now();
        applyExperimentalContentScale();
        const bool result = PlayLayer::init(level, dontCreateObjects);
        s_fastLoading = false;

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
        if (s_cfg.languageSpanish) {
            log::info("Lite FPS: inicialización del nivel: {} ms (el tiempo depende del nivel y del dispositivo).", elapsed);
        } else {
            log::info("Lite FPS: level initialization: {} ms (time depends on level and device).", elapsed);
        }
        return result;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto fields = m_fields.self();
        fields->settingsRefreshTimer += std::max(0.f, dt);
        if (fields->settingsRefreshTimer >= SETTINGS_REFRESH_INTERVAL) {
            fields->settingsRefreshTimer = 0.f;
            refreshSettings();
        }

        if (!isIntelligent() || !s_cfg.enableAdaptive) {
            s_adaptiveLow = false;
            fields->averageFrameTime = 0.f;
            fields->decisionTimer = 0.f;
            return;
        }

        auto director = CCDirector::get();
        float sample = director ? director->getDeltaTime() : dt;
        if (sample <= 0.f || sample > FRAME_SAMPLE_MAX) sample = dt;
        if (sample <= 0.f || sample > FRAME_SAMPLE_MAX) return;

        fields->averageFrameTime = fields->averageFrameTime == 0.f
            ? sample
            : fields->averageFrameTime * 0.90f + sample * 0.10f;
        fields->decisionTimer += sample;

        if (fields->decisionTimer < static_cast<float>(s_cfg.adaptiveCheckInterval) / 1000.f) return;

        const float targetFrameTime = 1.f / static_cast<float>(s_cfg.targetFps);
        const float adaptiveThreshold = static_cast<float>(s_cfg.adaptiveThreshold) / 100.f;
        if (!s_adaptiveLow && fields->averageFrameTime > targetFrameTime * adaptiveThreshold) {
            s_adaptiveLow = true;
            fields->decisionTimer = 0.f;
        } else if (s_adaptiveLow && fields->averageFrameTime < targetFrameTime * 0.88f) {
            s_adaptiveLow = false;
            fields->decisionTimer = 0.f;
        } else {
            fields->decisionTimer = 0.f;
        }
    }
};
