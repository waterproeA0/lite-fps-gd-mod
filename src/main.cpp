#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr float FRAME_SAMPLE_MAX = 0.5f;
    // Draw hooks are hot paths. Settings are copied once and refreshed at a
    // low frequency; no Mod::get()/JSON work is done per sprite or particle.
    struct RuntimeSettings {
        std::string profile = "Intelligent";
        bool languageSpanish = false;
        bool cullParticles = true;
        bool cullSprites = true;
        bool cullEditor = true;
        bool noParticles = false;
        bool reduceParticles = true;
        bool noTrails = false;
        bool noShake = false;
        bool noDeath = false;
        bool fastLoad = true;
        bool ultraLowDetail = false;
        bool trimTriggerEffects = true;
        int targetFps = 30;
        bool unlockFps = false;
        int particleQuality = 85;
        int maxParticlesPerSystem = 512;
        int loadParticleBudget = 15;
        int particleCullMargin = 220;
        int spriteCullMargin = 96;
        int editorCullMargin = 64;
        int adaptiveThreshold = 106;
        int adaptiveCheckInterval = 650;
        int aggressiveParticleBudget = 18;
        int balancedParticleBudget = 65;
        int intelligentTier1Budget = 75;
        int intelligentTier2Budget = 50;
        int intelligentTier3Budget = 28;
        bool enableAdaptive = true;
    };

    RuntimeSettings s_cfg;
    bool s_fastLoading = false;
    int s_adaptiveTier = 0; // 0=full, 1=light, 2=strong, 3=maximum
    uint64_t s_renderFrame = 0;

    // Tracking for Custom mode detection
    std::string s_lastProfile = "Intelligent";
    int s_lastTargetFps = 24;
    int s_lastParticleQuality = 85;
    int s_lastMaxParticles = 512;
    bool s_lastReduceParticles = true;
    bool s_lastNoTrails = false;
    bool s_lastCullParticles = true;
    bool s_lastCullSprites = true;
    bool s_lastEnableAdaptive = true;
    bool s_lastUltraLowDetail = false;
    bool s_lastUnlockFps = false;

    constexpr float SETTINGS_REFRESH_INTERVAL = 0.75f;

    bool isIntelligent() { return s_cfg.profile == "Intelligent"; }
    bool isAggressive() { return s_cfg.profile == "Aggressive"; }
    bool isBalanced() { return s_cfg.profile == "Balanced"; }
    bool isUldmActive() { return s_cfg.ultraLowDetail; }

    void refreshSettings() {
        auto mod = Mod::get();
        s_cfg.profile = mod->getSettingValue<std::string>("profile");
        s_cfg.languageSpanish = mod->getSettingValue<bool>("language");
        s_cfg.cullParticles = mod->getSettingValue<bool>("cull-particles");
        s_cfg.cullSprites = mod->getSettingValue<bool>("cull-sprites");
        s_cfg.cullEditor = mod->getSettingValue<bool>("cull-editor");
        s_cfg.noParticles = mod->getSettingValue<bool>("no-particles");
        s_cfg.reduceParticles = mod->getSettingValue<bool>("reduce-particles");
        s_cfg.noTrails = mod->getSettingValue<bool>("no-trails");
        s_cfg.noShake = mod->getSettingValue<bool>("no-shake");
        s_cfg.noDeath = mod->getSettingValue<bool>("no-death");
        s_cfg.fastLoad = mod->getSettingValue<bool>("fast-load");
        s_cfg.ultraLowDetail = mod->getSettingValue<bool>("ultra-low-detail");
        s_cfg.trimTriggerEffects = mod->getSettingValue<bool>("trim-trigger-effects");
        const std::string targetFpsStr = mod->getSettingValue<std::string>("target-fps");
        if (targetFpsStr == "Unlock") {
            s_cfg.unlockFps = true;
            s_cfg.targetFps = 0;
        } else {
            s_cfg.unlockFps = false;
            s_cfg.targetFps = std::stoi(targetFpsStr);
        }
        s_cfg.particleQuality = static_cast<int>(mod->getSettingValue<int64_t>("particle-quality"));
        s_cfg.maxParticlesPerSystem = static_cast<int>(mod->getSettingValue<int64_t>("max-particles"));
        s_cfg.loadParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("load-particle-budget"));
        s_cfg.particleCullMargin = static_cast<int>(mod->getSettingValue<int64_t>("particle-margin"));
        s_cfg.spriteCullMargin = static_cast<int>(mod->getSettingValue<int64_t>("sprite-margin"));
        s_cfg.editorCullMargin = static_cast<int>(mod->getSettingValue<int64_t>("editor-margin"));
        s_cfg.adaptiveThreshold = static_cast<int>(mod->getSettingValue<int64_t>("adaptive-sensitivity"));
        s_cfg.adaptiveCheckInterval = static_cast<int>(mod->getSettingValue<int64_t>("adaptive-interval"));
        s_cfg.aggressiveParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("budget-aggressive"));
        s_cfg.balancedParticleBudget = static_cast<int>(mod->getSettingValue<int64_t>("budget-balanced"));
        s_cfg.intelligentTier1Budget = static_cast<int>(mod->getSettingValue<int64_t>("budget-intelligent-1"));
        s_cfg.intelligentTier2Budget = static_cast<int>(mod->getSettingValue<int64_t>("budget-intelligent-2"));
        s_cfg.intelligentTier3Budget = static_cast<int>(mod->getSettingValue<int64_t>("budget-intelligent-3"));

        if (s_cfg.profile != "Intelligent" && s_cfg.profile != "Balanced" && s_cfg.profile != "Aggressive" && s_cfg.profile != "Custom")
            s_cfg.profile = "Intelligent";

        // Detect if user manually changed a setting while in a preset mode
        // If so, switch to Custom
        if (s_lastProfile != \"Custom\" && s_lastProfile == s_cfg.profile) {
            bool changed = false;
            if (s_cfg.targetFps != s_lastTargetFps) changed = true;
            if (s_cfg.particleQuality != s_lastParticleQuality) changed = true;
            if (s_cfg.maxParticlesPerSystem != s_lastMaxParticles) changed = true;
            if (s_cfg.reduceParticles != s_lastReduceParticles) changed = true;
            if (s_cfg.noTrails != s_lastNoTrails) changed = true;
            if (s_cfg.cullParticles != s_lastCullParticles) changed = true;
            if (s_cfg.cullSprites != s_lastCullSprites) changed = true;
            if (s_cfg.enableAdaptive != s_lastEnableAdaptive) changed = true;
            if (s_cfg.ultraLowDetail != s_lastUltraLowDetail) changed = true;
            if (s_cfg.unlockFps != s_lastUnlockFps) changed = true;
            if (changed) {
                s_cfg.profile = \"Custom\";
                mod->setSettingValue<std::string>(\"profile\", \"Custom\");
            }
        }

        // Apply preset values when not in Custom mode
        if (s_cfg.profile == "Intelligent") {
            s_cfg.targetFps = 30;
            s_cfg.particleQuality = 85;
            s_cfg.maxParticlesPerSystem = 512;
            s_cfg.reduceParticles = true;
            s_cfg.noTrails = false;
            s_cfg.cullParticles = true;
            s_cfg.cullSprites = true;
            s_cfg.enableAdaptive = true;
        } else if (s_cfg.profile == "Balanced") {
            s_cfg.targetFps = 60;
            s_cfg.particleQuality = 100;
            s_cfg.maxParticlesPerSystem = 1024;
            s_cfg.reduceParticles = true;
            s_cfg.noTrails = false;
            s_cfg.cullParticles = true;
            s_cfg.cullSprites = true;
            s_cfg.enableAdaptive = false;
        } else if (s_cfg.profile == "Aggressive") {
            s_cfg.targetFps = 30;
            s_cfg.particleQuality = 40;
            s_cfg.maxParticlesPerSystem = 128;
            s_cfg.reduceParticles = true;
            s_cfg.noTrails = true;
            s_cfg.cullParticles = true;
            s_cfg.cullSprites = true;
            s_cfg.enableAdaptive = false;
            s_cfg.ultraLowDetail = true;
        }
        // Custom mode: use user-set values (no override)
        if (!s_cfg.unlockFps) {
            s_cfg.targetFps = std::clamp(s_cfg.targetFps, 20, 360);
        }
        s_cfg.particleQuality = std::clamp(s_cfg.particleQuality, 30, 100);
        s_cfg.maxParticlesPerSystem = std::clamp(s_cfg.maxParticlesPerSystem, 32, 4096);
        s_cfg.loadParticleBudget = std::clamp(s_cfg.loadParticleBudget, 5, 60);
        s_cfg.particleCullMargin = std::clamp(s_cfg.particleCullMargin, 0, 800);
        s_cfg.spriteCullMargin = std::clamp(s_cfg.spriteCullMargin, 0, 500);
        s_cfg.editorCullMargin = std::clamp(s_cfg.editorCullMargin, 0, 300);
        s_cfg.adaptiveThreshold = std::clamp(s_cfg.adaptiveThreshold, 100, 140);
        s_cfg.adaptiveCheckInterval = std::clamp(s_cfg.adaptiveCheckInterval, 250, 2500);
        s_cfg.aggressiveParticleBudget = std::clamp(s_cfg.aggressiveParticleBudget, 5, 50);
        s_cfg.balancedParticleBudget = std::clamp(s_cfg.balancedParticleBudget, 30, 100);
        s_cfg.intelligentTier1Budget = std::clamp(s_cfg.intelligentTier1Budget, 40, 100);
        s_cfg.intelligentTier2Budget = std::clamp(s_cfg.intelligentTier2Budget, 20, 90);
        s_cfg.intelligentTier3Budget = std::clamp(s_cfg.intelligentTier3Budget, 10, 70);

        // Update tracking variables for Custom mode detection
        s_lastProfile = s_cfg.profile;
        s_lastTargetFps = s_cfg.targetFps;
        s_lastParticleQuality = s_cfg.particleQuality;
        s_lastMaxParticles = s_cfg.maxParticlesPerSystem;
        s_lastReduceParticles = s_cfg.reduceParticles;
        s_lastNoTrails = s_cfg.noTrails;
        s_lastCullParticles = s_cfg.cullParticles;
        s_lastCullSprites = s_cfg.cullSprites;
        s_lastEnableAdaptive = s_cfg.enableAdaptive;
        s_lastUltraLowDetail = s_cfg.ultraLowDetail;
        s_lastUnlockFps = s_cfg.unlockFps;
    }

    bool isOutsideViewport(CCNode* node, float margin) {
        if (!node) return true;
        auto director = CCDirector::get();
        if (!director) return false;

        const auto size = node->getContentSize();
        const auto win = director->getWinSize();
        if (size.width <= 0.f || size.height <= 0.f) {
            const auto p = node->convertToWorldSpace(CCPointZero);
            return p.x < -margin || p.y < -margin ||
                   p.x > win.width + margin || p.y > win.height + margin;
        }

        // All four transformed corners are checked so rotated/scaled effects
        // are never culled merely because their anchor point left the screen.
        const CCPoint corners[4] = {
            CCPointMake(0.f, 0.f), CCPointMake(size.width, 0.f),
            CCPointMake(0.f, size.height), CCPointMake(size.width, size.height)
        };
        float minX = std::numeric_limits<float>::max();
        float minY = std::numeric_limits<float>::max();
        float maxX = std::numeric_limits<float>::lowest();
        float maxY = std::numeric_limits<float>::lowest();
        for (auto const& corner : corners) {
            const auto p = node->convertToWorldSpace(corner);
            minX = std::min(minX, p.x); minY = std::min(minY, p.y);
            maxX = std::max(maxX, p.x); maxY = std::max(maxY, p.y);
        }
        return maxX < -margin || maxY < -margin ||
               minX > win.width + margin || minY > win.height + margin;
    }

    bool shouldCullParticle(CCNode* node) {
        return s_cfg.cullParticles && isOutsideViewport(node, static_cast<float>(s_cfg.particleCullMargin));
    }

    float getParticleBudgetMultiplier() {
        float multiplier = 1.f;
        if (s_fastLoading) multiplier *= static_cast<float>(s_cfg.loadParticleBudget) / 100.f;

        if (isUldmActive()) {
            multiplier *= 0.08f;
        } else if (isAggressive()) {
            multiplier *= static_cast<float>(s_cfg.aggressiveParticleBudget) / 100.f;
        } else if (isBalanced()) {
            multiplier *= static_cast<float>(s_cfg.balancedParticleBudget) / 100.f;
        } else if (isIntelligent()) {
            if (s_adaptiveTier == 1) multiplier *= static_cast<float>(s_cfg.intelligentTier1Budget) / 100.f;
            if (s_adaptiveTier == 2) multiplier *= static_cast<float>(s_cfg.intelligentTier2Budget) / 100.f;
            if (s_adaptiveTier >= 3) multiplier *= static_cast<float>(s_cfg.intelligentTier3Budget) / 100.f;
        }
        if (s_cfg.reduceParticles || s_fastLoading || isUldmActive() || isAggressive() || (isIntelligent() && s_adaptiveTier > 0))
            multiplier *= static_cast<float>(s_cfg.particleQuality) / 100.f;
        return std::clamp(multiplier, 0.03f, 1.f);
    }

    bool shouldSkipParticleDraw() {
        if (s_fastLoading || !PlayLayer::get()) return s_fastLoading;
        if (s_cfg.noParticles || isUldmActive()) return true;
        if (isAggressive()) return (s_renderFrame % 2u) != 0u;
        if (isIntelligent()) {
            if (s_adaptiveTier >= 3) return (s_renderFrame % 3u) != 0u;
            if (s_adaptiveTier >= 2) return (s_renderFrame % 2u) != 0u;
        }
        return false;
    }

    bool shouldDisableTrails() {
        return s_cfg.noTrails || isUldmActive() || isAggressive() ||
               (isIntelligent() && s_adaptiveTier >= 2);
    }

    bool shouldTrimTriggerVisuals() {
        return s_cfg.trimTriggerEffects &&
            (isUldmActive() || isAggressive() || (isIntelligent() && s_adaptiveTier >= 2));
    }

    void updateAdaptiveTier(float frameTime) {
        if (!isIntelligent() || s_cfg.unlockFps) { s_adaptiveTier = 0; return; }
        const float target = 1.f / static_cast<float>(s_cfg.targetFps);
        const float sensitivity = static_cast<float>(s_cfg.adaptiveThreshold) / 106.f;
        const float ratio = frameTime / target;
        const float up[3] = {1.06f, 1.20f, 1.42f};
        const float down[3] = {0.91f, 0.84f, 0.76f};

        if (s_adaptiveTier < 3 && ratio > up[s_adaptiveTier] * sensitivity) {
            ++s_adaptiveTier;
        } else if (s_adaptiveTier > 0 && ratio < down[s_adaptiveTier - 1]) {
            --s_adaptiveTier;
        }
    }
}

// Particle memory is lowered when systems are created. Existing systems are
// frame-throttled at draw time; their gameplay updates remain untouched.
class $modify(CCParticleSystemQuad) {
    void draw() {
        if (PlayLayer::get()) {
            if (shouldSkipParticleDraw() || shouldCullParticle(this)) return;
        }
        CCParticleSystemQuad::draw();
    }

    bool initWithTotalParticles(unsigned int numberOfParticles, bool unk) {
        if (isUldmActive() || s_cfg.noParticles) {
            numberOfParticles = 1u;
        } else if (numberOfParticles > 8u) {
            numberOfParticles = std::min(numberOfParticles, static_cast<unsigned int>(s_cfg.maxParticlesPerSystem));
            if (s_cfg.reduceParticles || s_fastLoading || isAggressive() || (isIntelligent() && s_adaptiveTier > 0)) {
                const float multiplier = getParticleBudgetMultiplier();
                numberOfParticles = std::max(2u, static_cast<unsigned int>(std::floor(numberOfParticles * multiplier)));
            }
        }
        return CCParticleSystemQuad::initWithTotalParticles(numberOfParticles, unk);
    }
};

// Only skips off-screen drawing. It never removes objects from the level,
// changes collision boxes, or prevents editor selection and object updates.
class $modify(LiteFPSSprite, CCSprite) {
    void draw() {
        if (getScaleX() == 0.f || getScaleY() == 0.f) return;
        const auto size = getContentSize();
        if (size.width <= 0.f || size.height <= 0.f) return;

        const bool inPlay = PlayLayer::get() != nullptr;
        const bool inEditor = LevelEditorLayer::get() != nullptr;
        if (inPlay && s_cfg.cullSprites &&
            isOutsideViewport(this, static_cast<float>(s_cfg.spriteCullMargin))) return;
        if (inEditor && s_cfg.cullEditor && s_cfg.cullSprites &&
            isOutsideViewport(this, static_cast<float>(s_cfg.editorCullMargin))) return;
        CCSprite::draw();
    }
};

class $modify(CCMotionStreak) {
    void draw() {
        if (PlayLayer::get()) {
            if (shouldDisableTrails() || shouldCullParticle(this)) return;
        }
        CCMotionStreak::draw();
    }
};

class $modify(GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        // Keep Move/Rotate/Pulse/Area trigger execution intact; this hook trims
        // only the camera-shake visual side-effect when performance is low.
        if (s_cfg.noShake || shouldTrimTriggerVisuals()) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (PlayLayer::get() && (s_cfg.noDeath || isUldmActive() || isAggressive())) return;
        PlayerObject::playDeathEffect();
    }
};

// Adds a small ULDM toggle to the online level-info page, next to the level
// controls. It writes the same persistent option used by the mod settings.
class $modify(LiteFPSLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool isGauntletSpecial) {
        if (!LevelInfoLayer::init(level, isGauntletSpecial)) return false;
        refreshSettings();
        if (!level || level->m_levelID.value() <= 0) return true;

        auto menu = CCMenu::create();
        if (!menu) return true;
        menu->setID("lite-fps-ultra-low-detail-menu");

        auto toggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(LiteFPSLevelInfoLayer::onToggleUldm), 0.65f
        );
        if (!toggle) return true;
        toggle->setID("lite-fps-ultra-low-detail-toggle");
        toggle->toggle(s_cfg.ultraLowDetail);
        toggle->setPosition(CCPointMake(0.f, 0.f));
        menu->addChild(toggle);

        auto label = CCLabelBMFont::create("ULDM", "bigFont.fnt");
        if (label) {
            label->setScale(0.36f);
            label->setAnchorPoint(CCPointMake(1.f, 0.5f));
            label->setPosition(CCPointMake(-16.f, 0.f));
            menu->addChild(label);
        }

        auto director = CCDirector::get();
        if (director) {
            const auto win = director->getWinSize();
            menu->setPosition(CCPointMake(win.width - 48.f, win.height * 0.58f));
            this->addChild(menu, 100);
        }
        return true;
    }

    void onToggleUldm(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);
        if (!toggle) return;
        const bool enabled = toggle->isToggled();
        Mod::get()->setSettingValue<bool>("ultra-low-detail", enabled);
        s_cfg.ultraLowDetail = enabled;
    }
};

class $modify(LiteFPSPlayLayer, PlayLayer) {
    struct Fields {
        float averageFrameTime = 0.f;
        float adaptiveTimer = 0.f;
        float settingsRefreshTimer = 0.f;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        refreshSettings();
        s_adaptiveTier = 0;
        s_renderFrame = 0;
        s_fastLoading = s_cfg.fastLoad;

        auto fields = m_fields.self();
        fields->averageFrameTime = 0.f;
        fields->adaptiveTimer = 0.f;
        fields->settingsRefreshTimer = 0.f;

        const auto start = std::chrono::steady_clock::now();
        const bool result = PlayLayer::init(level, dontCreateObjects);
        s_fastLoading = false;

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
        if (s_cfg.languageSpanish) {
            log::info("Lite FPS: carga del nivel = {} ms. El resultado depende del nivel y del dispositivo.", elapsed);
        } else {
            log::info("Lite FPS: level load = {} ms. Results depend on the level and device.", elapsed);
        }
        return result;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        ++s_renderFrame;

        auto fields = m_fields.self();
        fields->settingsRefreshTimer += std::max(0.f, dt);
        if (fields->settingsRefreshTimer >= SETTINGS_REFRESH_INTERVAL) {
            fields->settingsRefreshTimer = 0.f;
            refreshSettings();
        }

        auto director = CCDirector::get();
        float sample = director ? director->getDeltaTime() : dt;
        if (sample <= 0.f || sample > FRAME_SAMPLE_MAX) sample = dt;
        if (sample <= 0.f || sample > FRAME_SAMPLE_MAX) return;

        fields->averageFrameTime = fields->averageFrameTime <= 0.f
            ? sample
            : fields->averageFrameTime * 0.86f + sample * 0.14f;
        fields->adaptiveTimer += sample;

        if (!isIntelligent()) {
            s_adaptiveTier = 0;
            fields->averageFrameTime = 0.f;
            fields->adaptiveTimer = 0.f;
            return;
        }
        if (fields->adaptiveTimer >= static_cast<float>(s_cfg.adaptiveCheckInterval) / 1000.f) {
            updateAdaptiveTier(fields->averageFrameTime);
            fields->adaptiveTimer = 0.f;
        }
    }
};
