#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>

using namespace geode::prelude;

namespace {
    constexpr float FRAME_SAMPLE_MAX = 0.5f;
    // Draw hooks are hot paths. Settings are copied once and refreshed at a
    // low frequency; no Mod::get()/JSON work is done per sprite or particle.
    struct RuntimeSettings {
        std::string profile = "Intelligent";
        bool languageSpanish = false;
        bool cullParticles = false;
        bool cullSprites = false;
        bool cullEditor = false;
        bool noParticles = false;
        bool reduceParticles = false;
        bool noTrails = false;
        bool noShake = false;
        bool noDeath = false;
        bool fastLoad = false;
        bool ultraLowDetail = false;
        bool trimTriggerEffects = true;
        int targetFps = 30;
        int particleQuality = 100;
        int maxParticlesPerSystem = 4096;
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
    std::string s_lastReportedProfile;

    constexpr float SETTINGS_REFRESH_INTERVAL = 0.75f;

    int parseTargetFps(const std::string& value) {
        int parsed = 30;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) return 30;
        return std::clamp(parsed, 24, 120);
    }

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
        // This value drives adaptive quality only. It does not change the
        // platform display refresh rate or remove Android's frame pacing cap.
        const std::string targetFpsStr = mod->getSettingValue<std::string>("target-fps");
        s_cfg.targetFps = parseTargetFps(targetFpsStr);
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

        // Apply preset values when not in Custom mode
        if (s_cfg.profile == "Intelligent") {
            // Low-overhead baseline: do not cull or permanently shrink effects
            // until frame-time pressure actually asks the adaptive system to.
            s_cfg.particleQuality = 100;
            s_cfg.maxParticlesPerSystem = 4096;
            s_cfg.reduceParticles = false;
            s_cfg.noTrails = false;
            s_cfg.cullParticles = false;
            s_cfg.cullSprites = false;
            s_cfg.cullEditor = false;
            s_cfg.enableAdaptive = true;
        } else if (s_cfg.profile == "Balanced") {
            s_cfg.particleQuality = 100;
            s_cfg.maxParticlesPerSystem = 4096;
            s_cfg.reduceParticles = true;
            s_cfg.noTrails = false;
            s_cfg.cullParticles = false;
            s_cfg.cullSprites = false;
            s_cfg.cullEditor = false;
            s_cfg.enableAdaptive = false;
        } else if (s_cfg.profile == "Aggressive") {
            // Aggressive has its own budget; avoid multiplying it by the
            // generic particle-quality setting a second time.
            s_cfg.particleQuality = 100;
            s_cfg.maxParticlesPerSystem = 128;
            s_cfg.reduceParticles = true;
            s_cfg.noTrails = true;
            s_cfg.cullParticles = true;
            s_cfg.cullSprites = true;
            s_cfg.cullEditor = true;
            s_cfg.enableAdaptive = false;
        }
        // Custom mode: use the stored user values without preset overrides.
        s_cfg.targetFps = std::clamp(s_cfg.targetFps, 24, 120);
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

        // Report profile changes once, instead of producing log spam during the
        // periodic settings refresh. This also makes preset activation visible.
        if (s_lastReportedProfile != s_cfg.profile) {
            if (s_cfg.languageSpanish) {
                if (s_cfg.profile == "Intelligent") log::info("Lite FPS: perfil Inteligente activo; ajustes adaptativos por tiempo de frame.");
                else if (s_cfg.profile == "Balanced") log::info("Lite FPS: perfil Equilibrado activo; reducción moderada de partículas nuevas.");
                else if (s_cfg.profile == "Aggressive") log::info("Lite FPS: perfil Agresivo activo; reducción visual fuerte.");
                else log::info("Lite FPS: perfil Personalizado activo; se usan tus opciones individuales.");
            } else {
                if (s_cfg.profile == "Intelligent") log::info("Lite FPS: Intelligent profile active; adaptive frame-time quality.");
                else if (s_cfg.profile == "Balanced") log::info("Lite FPS: Balanced profile active; mild reduction for new particle systems.");
                else if (s_cfg.profile == "Aggressive") log::info("Lite FPS: Aggressive profile active; strong visual reduction.");
                else log::info("Lite FPS: Custom profile active; using individual settings.");
            }
            s_lastReportedProfile = s_cfg.profile;
        }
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

        if (isAggressive()) {
            multiplier *= static_cast<float>(s_cfg.aggressiveParticleBudget) / 100.f;
        } else if (isUldmActive()) {
            multiplier *= 0.08f;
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
        if (s_fastLoading || s_cfg.noParticles || isUldmActive()) return true;
        if (isAggressive()) return (s_renderFrame % 2u) != 0u;
        if (isIntelligent()) {
            if (s_adaptiveTier >= 3) return (s_renderFrame % 3u) != 0u;
            if (s_adaptiveTier >= 2) return (s_renderFrame % 2u) != 0u;
        }
        return false;
    }

    bool shouldTrimTriggerVisuals() {
        return s_cfg.trimTriggerEffects &&
            (isUldmActive() || isAggressive() || (isIntelligent() && s_adaptiveTier >= 2));
    }

    void updateAdaptiveTier(float frameTime) {
        if (!isIntelligent() || !s_cfg.enableAdaptive) { s_adaptiveTier = 0; return; }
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
        const bool tierThrottling = isAggressive() ||
            (isIntelligent() && s_cfg.enableAdaptive && s_adaptiveTier >= 2);
        const bool needsGameplayCheck = s_fastLoading || s_cfg.noParticles ||
            s_cfg.cullParticles || isUldmActive() || tierThrottling;

        // Default/normal path: no scene lookup and no bounds math per particle.
        if (!needsGameplayCheck) {
            CCParticleSystemQuad::draw();
            return;
        }

        if (PlayLayer::get()) {
            if (shouldSkipParticleDraw()) return;
            // Avoid four world-space corner transforms unless particle culling
            // was explicitly enabled by the user.
            if (s_cfg.cullParticles && shouldCullParticle(this)) return;
        }
        CCParticleSystemQuad::draw();
    }

    bool initWithTotalParticles(unsigned int numberOfParticles, bool unk) {
        // Do not shrink a system to one particle for a temporary visual toggle:
        // particle counts are fixed at construction and cannot be restored later.
        const bool shouldReduce = numberOfParticles > 8u &&
            (s_cfg.reduceParticles || s_fastLoading || isAggressive() || isUldmActive() ||
             (isIntelligent() && s_cfg.enableAdaptive && s_adaptiveTier > 0));
        if (shouldReduce) {
            numberOfParticles = std::min(numberOfParticles, static_cast<unsigned int>(s_cfg.maxParticlesPerSystem));
            const float multiplier = getParticleBudgetMultiplier();
            numberOfParticles = std::max(2u, static_cast<unsigned int>(std::floor(numberOfParticles * multiplier)));
        }
        return CCParticleSystemQuad::initWithTotalParticles(numberOfParticles, unk);
    }
};

// Only skips off-screen drawing. It never removes objects from the level,
// changes collision boxes, or prevents editor selection and object updates.
class $modify(LiteFPSSprite, CCSprite) {
    void draw() {
        // Critical fast path: do not query scene state or transform bounds for
        // every sprite when optional culling is disabled (the safe default).
        if (!s_cfg.cullSprites && !s_cfg.cullEditor) {
            CCSprite::draw();
            return;
        }

        const bool inPlay = s_cfg.cullSprites && PlayLayer::get() != nullptr;
        const bool inEditor = s_cfg.cullEditor && LevelEditorLayer::get() != nullptr;
        if (!inPlay && !inEditor) {
            CCSprite::draw();
            return;
        }

        const float scaleX = getScaleX();
        const float scaleY = getScaleY();
        if (scaleX == 0.f || scaleY == 0.f) return;

        const auto size = getContentSize();
        if (size.width <= 0.f || size.height <= 0.f) {
            CCSprite::draw();
            return;
        }

        if (inPlay && isOutsideViewport(this, static_cast<float>(s_cfg.spriteCullMargin))) return;
        if (inEditor && isOutsideViewport(this, static_cast<float>(s_cfg.editorCullMargin))) return;
        CCSprite::draw();
    }
};

class $modify(CCMotionStreak) {
    void draw() {
        const bool trailsDisabled = s_cfg.noTrails || isUldmActive() || isAggressive() ||
            (isIntelligent() && s_cfg.enableAdaptive && s_adaptiveTier >= 2);
        if (!trailsDisabled && !s_cfg.cullParticles) {
            CCMotionStreak::draw();
            return;
        }
        if (PlayLayer::get()) {
            if (trailsDisabled || (s_cfg.cullParticles && shouldCullParticle(this))) return;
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

        auto helpButton = CCMenuItemFont::create(
            s_cfg.languageSpanish ? "AYUDA" : "HELP",
            this, menu_selector(LiteFPSLevelInfoLayer::onOpenInfo)
        );
        if (helpButton) {
            helpButton->setID("lite-fps-help-button");
            helpButton->setScale(0.55f);
            helpButton->setPosition(CCPointMake(0.f, -34.f));
            menu->addChild(helpButton);
        }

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

    void onOpenInfo(CCObject*) {
        refreshSettings();
        const char* title = s_cfg.languageSpanish ? "Lite FPS - Informacion" : "Lite FPS - Information";
        const char* text = s_cfg.languageSpanish
            ? "PERFILES\nInteligente: adapta particulas tras caidas sostenidas.\nEquilibrado: reduce particulas de sistemas nuevos (85% por defecto).\nAgresivo: reduce fuertemente particulas y efectos.\nPersonalizado: usa tus ajustes guardados.\n\nDESLIZADORES\nCalidad/Presupuestos: minimo = menos particulas; maximo = mas detalle y posible mas memoria. Sensibilidad: 100 reacciona antes; 140 despues. Intervalo: 250 ms revisa seguido; 2500 ms mas lento. Margenes: 0 recorta cerca del borde; maximo conserva mas objetos fuera de pantalla.\n\nIDIOMA\nActiva Espanol para esta ayuda y los mensajes. Los textos nativos de Geode siguen bilingues.\n\nFRAME GENERATION\nNo incluida: falta control del render completo y datos de movimiento fiables. Interpolar puede causar estelas, latencia y mas carga."
            : "PROFILES\nIntelligent: adapts particles after sustained slowdowns.\nBalanced: reduces particles in new systems (85% default budget).\nAggressive: strongly reduces particles and effects.\nCustom: uses your saved individual settings.\n\nSLIDERS\nQuality/Budgets: minimum = fewer particles; maximum = more detail and possibly more memory. Sensitivity: 100 reacts sooner; 140 later. Interval: 250 ms checks often; 2500 ms less often. Margins: 0 culls near the edge; maximum keeps more off-screen objects.\n\nLANGUAGE\nEnable Spanish for this help and diagnostic messages. Geode's native setting text remains bilingual.\n\nFRAME GENERATION\nNot included: no full-render control or reliable motion data. Interpolation could add ghosting, latency, and extra load.";
        FLAlertLayer::create(title, text, s_cfg.languageSpanish ? "Cerrar" : "Close")->show();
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

        if (!isIntelligent() || !s_cfg.enableAdaptive) {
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
