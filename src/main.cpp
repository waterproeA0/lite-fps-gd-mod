#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include "common/platform.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>

using namespace geode::prelude;

namespace {
    // Keep long frame-times: otherwise a 1 FPS scene (>0.5 s/frame) is rejected
    // and Intelligent never escalates its quality tier under the worst load.
    constexpr float FRAME_SAMPLE_MAX = 1.5f;
    // Draw hooks are hot paths. Settings are copied once and refreshed at a
    // low frequency; no Mod::get()/JSON work is done per sprite or particle.
    struct RuntimeSettings {
        std::string profile = "Intelligent";
        bool languageSpanish = false;
        bool frameInterpolationLab = false;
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
        int targetFps = 60;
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
        bool smoothFrameEnabled = true;
        bool smoothFrameDiagnostics = false;
        bool triggerDiagnostics = false;
    };

    RuntimeSettings s_cfg;
    bool s_fastLoading = false;
    int s_adaptiveTier = 0; // 0=full, 1=light, 2=strong, 3=maximum
    float s_overBudgetTime = 0.f;
    float s_recoveryTime = 0.f;
    uint64_t s_renderFrame = 0;
    std::string s_lastReportedProfile;
    bool s_frameLabWarningAcknowledged = false;

    enum class TriggerMetricID : std::size_t { Move, MoveStep, Rotate, TransformScale, Area, Count };
    struct TriggerMetric {
        uint64_t calls = 0;
        uint64_t totalNanoseconds = 0;
        uint64_t maxNanoseconds = 0;
    };
    std::array<TriggerMetric, static_cast<std::size_t>(TriggerMetricID::Count)> s_triggerMetrics{};

    void resetTriggerMetrics() {
        for (auto& metric : s_triggerMetrics) metric = {};
    }

    template <typename Fn>
    void profileTrigger(TriggerMetricID id, Fn&& originalCall) {
        // Diagnostics are opt-in. When disabled, the hook is a single branch
        // and calls the original Geometry Dash implementation unchanged.
        if (!s_cfg.triggerDiagnostics || !PlayLayer::get()) {
            originalCall();
            return;
        }
        const auto start = std::chrono::steady_clock::now();
        originalCall();
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
        auto& metric = s_triggerMetrics[static_cast<std::size_t>(id)];
        const auto safeElapsed = static_cast<uint64_t>(std::max<std::int64_t>(0, static_cast<std::int64_t>(elapsed)));
        // Saturating counters keep long sessions from wrapping and producing
        // misleading negative-looking diagnostics after integer overflow.
        if (metric.calls != std::numeric_limits<uint64_t>::max()) ++metric.calls;
        const auto remaining = std::numeric_limits<uint64_t>::max() - metric.totalNanoseconds;
        metric.totalNanoseconds += std::min(safeElapsed, remaining);
        metric.maxNanoseconds = std::max(metric.maxNanoseconds, safeElapsed);
    }

    void reportTriggerMetrics() {
        static constexpr const char* names[] = {
            "Move pass", "Move step (nested inside Move)", "Rotate pass",
            "Transform/Scale pass", "Area actions pass"
        };
        bool reportedAny = false;
        for (std::size_t i = 0; i < s_triggerMetrics.size(); ++i) {
            const auto& metric = s_triggerMetrics[i];
            if (metric.calls == 0) continue;
            const double averageUs = static_cast<double>(metric.totalNanoseconds) /
                static_cast<double>(metric.calls) / 1000.0;
            const double maximumUs = static_cast<double>(metric.maxNanoseconds) / 1000.0;
            log::info("Trigger profiler [{}]: avg {:.2f} us | max {:.2f} us | calls {}",
                names[i], averageUs, maximumUs, metric.calls);
            reportedAny = true;
        }
        if (!reportedAny) log::info("Trigger profiler: no Move/Rotate/Transform/Area calls in this sample window.");
        log::info("Trigger profiler is observational only; Pulse processing is managed separately and is not included in this build.");
        resetTriggerMetrics();
    }

    constexpr float SETTINGS_REFRESH_INTERVAL = 0.75f;

    int parseTargetFps(const std::string& value) {
        int parsed = 60;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) return 60;
        return std::clamp(parsed, 24, 120);
    }

    bool isIntelligent() { return s_cfg.profile == "Intelligent"; }
    bool isAggressive() { return s_cfg.profile == "Aggressive"; }
    bool isBalanced() { return s_cfg.profile == "Balanced"; }
    bool isUldmActive() { return s_cfg.ultraLowDetail; }

    void refreshSettings() {
        auto mod = Mod::get();
        s_cfg.profile = mod->getSettingValue<std::string>("profile");
        s_cfg.languageSpanish = mod->getSettingValue<std::string>("ui-language") == "Spanish";
        s_cfg.frameInterpolationLab = mod->getSettingValue<bool>("frame-interpolation-lab");
        if (!s_cfg.frameInterpolationLab) s_frameLabWarningAcknowledged = false;
        s_cfg.smoothFrameEnabled = mod->getSettingValue<bool>("smoothframe-enabled");
        s_cfg.smoothFrameDiagnostics = mod->getSettingValue<bool>("smoothframe-diagnostics");
        s_cfg.triggerDiagnostics = mod->getSettingValue<bool>("trigger-diagnostics");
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
            // Under extreme object counts, per-sprite world-space bounds checks
            // can cost more CPU than they save. Aggressive instead throttles
            // particle draw calls and avoids those per-node transform checks.
            s_cfg.cullParticles = false;
            s_cfg.cullSprites = false;
            s_cfg.cullEditor = false;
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

    // Sustained-pressure controller. It never changes simulation timing; it only
    // adjusts optional visual particle work. Escalation is faster than recovery
    // to avoid oscillating quality around the target frame time.
    void updateAdaptiveTier(float frameTime, float dt) {
        if (!isIntelligent() || !s_cfg.enableAdaptive || !s_cfg.smoothFrameEnabled) {
            s_adaptiveTier = 0;
            s_overBudgetTime = 0.f;
            s_recoveryTime = 0.f;
            return;
        }

        const float target = 1.f / static_cast<float>(s_cfg.targetFps);
        const float sensitivity = static_cast<float>(s_cfg.adaptiveThreshold) / 106.f;
        const float ratio = frameTime / target;
        const float escalation[3] = {1.05f, 1.14f, 1.25f};
        const float recovery = 0.84f;
        const float requiredPressure[3] = {0.40f, 0.55f, 0.70f};

        if (ratio > escalation[s_adaptiveTier < 3 ? s_adaptiveTier : 2] * sensitivity) {
            s_overBudgetTime += dt;
            s_recoveryTime = 0.f;
            if (s_adaptiveTier < 3 && s_overBudgetTime >= requiredPressure[s_adaptiveTier]) {
                ++s_adaptiveTier;
                s_overBudgetTime = 0.f;
            }
        } else if (ratio < recovery) {
            s_recoveryTime += dt;
            s_overBudgetTime = 0.f;
            if (s_adaptiveTier > 0 && s_recoveryTime >= 1.75f) {
                --s_adaptiveTier;
                s_recoveryTime = 0.f;
            }
        } else {
            // Dead band prevents tier flapping when performance is near target.
            s_overBudgetTime = std::max(0.f, s_overBudgetTime - dt * 0.5f);
            s_recoveryTime = 0.f;
        }
    }
}

void showFrameLabWarning() {
    const bool spanish = s_cfg.languageSpanish;
    const char* title = spanish ? "Frame Lab experimental" : "Experimental Frame Lab";
    const char* body = spanish
        ? "FASE TEMPRANA DE DESARROLLO\n\nEsta opcion solo recopila datos ligeros sobre la cadencia y la variacion de los frames para investigar una futura interpolacion. TODAVIA NO genera ni inserta frames intermedios y no promete mas fluidez ni FPS.\n\nNo modifica fisica, controles, triggers ni audio. Puede desactivarse en cualquier momento. Un generador real necesitara capturar el frame final, estimar movimiento y controlar la presentacion grafica; todavia no esta implementado."
        : "EARLY DEVELOPMENT STAGE\n\nThis option only collects lightweight frame-cadence and jitter data for future interpolation research. It does NOT generate or insert intermediate frames and does not promise smoother visuals or higher FPS.\n\nIt does not change physics, input, triggers, or audio. You can disable it at any time. A real generator will need final-frame capture, motion estimation, and graphics-presentation control; those parts are not implemented yet.";
    auto alert = FLAlertLayer::create(title, body, spanish ? "Entendido" : "I Understand");
    if (alert) alert->show();
    s_frameLabWarningAcknowledged = true;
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
    void processMoveActions() {
        profileTrigger(TriggerMetricID::Move, [&] { GJBaseGameLayer::processMoveActions(); });
    }

    void processMoveActionsStep(float dt, bool visibleFrame) {
        // Nested measurement: this is a subset of the Move pass, not extra cost
        // to add to the Move total. It helps locate work inside Move processing.
        profileTrigger(TriggerMetricID::MoveStep, [&] {
            GJBaseGameLayer::processMoveActionsStep(dt, visibleFrame);
        });
    }

    void processRotationActions() {
        profileTrigger(TriggerMetricID::Rotate, [&] { GJBaseGameLayer::processRotationActions(); });
    }

    void processTransformActions(bool visibleFrame) {
        profileTrigger(TriggerMetricID::TransformScale, [&] {
            GJBaseGameLayer::processTransformActions(visibleFrame);
        });
    }

    void processAreaActions(float dt, bool visibleFrame) {
        profileTrigger(TriggerMetricID::Area, [&] {
            GJBaseGameLayer::processAreaActions(dt, visibleFrame);
        });
    }

    void shakeCamera(float duration, float strength, float interval) {
        // Keep trigger execution intact; this hook trims only the camera-shake
        // visual side-effect when the user explicitly enables a reduction mode.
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

// A compact, category-based control panel inspired by clean tracker menus.
// All controls here write to the same persistent Geode settings as the main config.
class $modify(LiteFPSLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool isGauntletSpecial) {
        if (!LevelInfoLayer::init(level, isGauntletSpecial)) return false;
        refreshSettings();
        if (!level || level->m_levelID.value() <= 0) return true;

        auto menu = CCMenu::create();
        if (!menu) return true;
        menu->setID("lite-fps-control-panel");

        auto panel = CCLayerColor::create(ccColor4B{10, 14, 24, 218}, 166.f, 260.f);
        if (panel) {
            panel->setID("lite-fps-panel-background");
            panel->setPosition(CCPointMake(-83.f, -130.f));
            menu->addChild(panel, -10);
        }

        auto heading = CCLabelBMFont::create("LITE FPS", "bigFont.fnt");
        if (heading) {
            heading->setScale(0.48f);
            heading->setPosition(CCPointMake(0.f, 112.f));
            menu->addChild(heading);
        }
        auto subheading = CCLabelBMFont::create(s_cfg.languageSpanish ? "CONTROLES DE RENDIMIENTO" : "PERFORMANCE CONTROL", "bigFont.fnt");
        if (subheading) {
            subheading->setScale(0.25f);
            subheading->setPosition(CCPointMake(0.f, 94.f));
            menu->addChild(subheading);
        }

        auto uldmToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(LiteFPSLevelInfoLayer::onToggleUldm), 0.62f
        );
        if (uldmToggle) {
            uldmToggle->setID("lite-fps-ultra-low-detail-toggle");
            uldmToggle->toggle(s_cfg.ultraLowDetail);
            uldmToggle->setPosition(CCPointMake(-58.f, 70.f));
            menu->addChild(uldmToggle);
        }
        auto uldmLabel = CCLabelBMFont::create(s_cfg.languageSpanish ? "DETALLE ULTRA BAJO" : "ULTRA LOW DETAIL", "bigFont.fnt");
        if (uldmLabel) {
            uldmLabel->setScale(0.28f);
            uldmLabel->setAnchorPoint(CCPointMake(0.f, 0.5f));
            uldmLabel->setPosition(CCPointMake(-39.f, 70.f));
            menu->addChild(uldmLabel);
        }
        auto topDivider = CCLayerColor::create(ccColor4B{70, 82, 105, 180}, 132.f, 1.f);
        if (topDivider) {
            topDivider->setPosition(CCPointMake(-66.f, 56.f));
            menu->addChild(topDivider);
        }

        const char* pageNamesEN[] = {"OVERVIEW", "TRIGGER PERFORMANCE", "VISUALS & MEMORY", "SMOOTHFRAME", "FRAME LAB"};
        const char* pageNamesES[] = {"RESUMEN", "RENDIMIENTO DE TRIGGERS", "VISUAL Y MEMORIA", "SMOOTHFRAME", "FRAME LAB"};
        const float pageY[] = {42.f, 22.f, 2.f, -18.f, -38.f};
        for (int page = 0; page < 5; ++page) {
            auto pageButton = CCMenuItemFont::create(
                s_cfg.languageSpanish ? pageNamesES[page] : pageNamesEN[page],
                this, menu_selector(LiteFPSLevelInfoLayer::onOpenInfoPage)
            );
            if (pageButton) {
                pageButton->setID(fmt::format("lite-fps-help-page-{}", page + 1));
                pageButton->setTag(page + 1);
                pageButton->setScale(0.33f);
                pageButton->setPosition(CCPointMake(0.f, pageY[page]));
                menu->addChild(pageButton);
            }
        }

        auto bottomDivider = CCLayerColor::create(ccColor4B{70, 82, 105, 180}, 132.f, 1.f);
        if (bottomDivider) {
            bottomDivider->setPosition(CCPointMake(-66.f, -52.f));
            menu->addChild(bottomDivider);
        }

        auto frameLabToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(LiteFPSLevelInfoLayer::onToggleFrameLab), 0.58f
        );
        if (frameLabToggle) {
            frameLabToggle->setID("lite-fps-frame-lab-toggle");
            frameLabToggle->toggle(s_cfg.frameInterpolationLab);
            frameLabToggle->setPosition(CCPointMake(-58.f, -68.f));
            menu->addChild(frameLabToggle);
        }
        auto frameLabLabel = CCLabelBMFont::create(s_cfg.languageSpanish ? "LAB EXPERIMENTAL" : "EXPERIMENTAL LAB", "bigFont.fnt");
        if (frameLabLabel) {
            frameLabLabel->setScale(0.28f);
            frameLabLabel->setAnchorPoint(CCPointMake(0.f, 0.5f));
            frameLabLabel->setPosition(CCPointMake(-39.f, -68.f));
            menu->addChild(frameLabLabel);
        }

        auto triggerToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(LiteFPSLevelInfoLayer::onToggleTriggerDiagnostics), 0.58f
        );
        if (triggerToggle) {
            triggerToggle->setID("lite-fps-trigger-diagnostics-toggle");
            triggerToggle->toggle(s_cfg.triggerDiagnostics);
            triggerToggle->setPosition(CCPointMake(-58.f, -91.f));
            menu->addChild(triggerToggle);
        }
        auto triggerLabel = CCLabelBMFont::create(s_cfg.languageSpanish ? "MEDIR TRIGGERS" : "PROFILE TRIGGERS", "bigFont.fnt");
        if (triggerLabel) {
            triggerLabel->setScale(0.27f);
            triggerLabel->setAnchorPoint(CCPointMake(0.f, 0.5f));
            triggerLabel->setPosition(CCPointMake(-39.f, -91.f));
            menu->addChild(triggerLabel);
        }

        auto settingsButton = CCMenuItemFont::create(
            s_cfg.languageSpanish ? "AJUSTES DE GEODE" : "GEODE SETTINGS",
            this, menu_selector(LiteFPSLevelInfoLayer::onOpenSettings)
        );
        if (settingsButton) {
            settingsButton->setID("lite-fps-open-settings");
            settingsButton->setScale(0.38f);
            settingsButton->setPosition(CCPointMake(0.f, -116.f));
            menu->addChild(settingsButton);
        }

        auto director = CCDirector::get();
        if (director) {
            const auto win = director->getWinSize();
            menu->setPosition(CCPointMake(win.width - 91.f, win.height * 0.60f));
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

    void onToggleFrameLab(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);
        if (!toggle) return;
        const bool enabled = toggle->isToggled();
        Mod::get()->setSettingValue<bool>("frame-interpolation-lab", enabled);
        s_cfg.frameInterpolationLab = enabled;
        if (enabled) {
            showFrameLabWarning();
        } else {
            s_frameLabWarningAcknowledged = false;
        }
    }

    void onToggleTriggerDiagnostics(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);
        if (!toggle) return;
        const bool enabled = toggle->isToggled();
        Mod::get()->setSettingValue<bool>("trigger-diagnostics", enabled);
        s_cfg.triggerDiagnostics = enabled;
        resetTriggerMetrics();
        log::info("Trigger diagnostics {}. No trigger logic is replaced or skipped.", enabled ? "enabled" : "disabled");
    }

    void onOpenInfoPage(CCObject* sender) {
        refreshSettings();
        auto item = typeinfo_cast<CCMenuItem*>(sender);
        const int page = item ? std::clamp(item->getTag(), 1, 5) : 1;
        const bool es = s_cfg.languageSpanish;

        const char* title = es
            ? (page == 1 ? "Lite FPS - Resumen" : page == 2 ? "Lite FPS - Triggers" : page == 3 ? "Lite FPS - Visual y memoria" : page == 4 ? "Lite FPS - SmoothFrame" : "Lite FPS - Frame Lab")
            : (page == 1 ? "Lite FPS - Overview" : page == 2 ? "Lite FPS - Trigger Performance" : page == 3 ? "Lite FPS - Visuals and Memory" : page == 4 ? "Lite FPS - SmoothFrame" : "Lite FPS - Frame Lab");

        const char* pageText = nullptr;
        if (es && page == 1) {
            pageText =
                "PERFILES Y FUNCIONAMIENTO\n\n"
                "INTELLIGENT: mide el tiempo de actualizacion y reduce gradualmente parte del trabajo visual opcional cuando la carga se mantiene alta.\n\n"
                "BALANCED: reduce la capacidad de sistemas de particulas nuevos. Los sistemas ya creados no se redimensionan.\n\n"
                "AGGRESSIVE: aplica una reduccion visual mas fuerte y omite parte del dibujo de particulas. Puede cambiar mas la apariencia.\n\n"
                "CUSTOM: utiliza tus opciones individuales.\n\n"
                "IMPORTANTE: estos perfiles no reducen el numero total de objetos ni sustituyen el sistema original de triggers de Geometry Dash.";
        } else if (es && page == 2) {
            pageText =
                "MEDICION DEL PROCESAMIENTO DE TRIGGERS\n\n"
                "MOVE: mide el tiempo de la pasada original que aplica movimientos a grupos.\n\n"
                "ROTATE: mide el procesamiento original de rotaciones.\n\n"
                "TRANSFORM / SCALE: mide la pasada original de transformaciones, incluidas las operaciones de escala procesadas ahi.\n\n"
                "AREA: mide la pasada original de efectos de area.\n\n"
                "PULSE: se procesa por otra ruta del gestor de efectos y aun no esta incluido en este perfilador.\n\n"
                "Esta herramienta solo mide CPU y registra promedio, maximo y llamadas. NO reemplaza, omite ni reordena triggers. Se activa por separado y esta desactivada por defecto. Para optimizar de verdad, primero necesitamos comparar niveles reales y comprobar resultados frame a frame.";
        } else if (es && page == 3) {
            pageText =
                "OPCIONES VISUALES Y MEMORIA\n\n"
                "PARTICULAS: puedes ocultarlas, reducir la capacidad de sistemas nuevos o recortar sistemas fuera de pantalla. El recorte necesita calculos extra.\n\n"
                "SPRITES: el recorte solo afecta sprites compatibles y puede costar CPU en niveles con muchisimos objetos. Esta desactivado por defecto.\n\n"
                "FAST LOAD: reduce la capacidad de particulas creadas durante la carga; no evita leer objetos ni cargar texturas.\n\n"
                "TRAILS / SHAKE / DEATH FX: ocultan efectos visuales, pero no alteran colisiones, muerte, triggers ni fisica.\n\n"
                "Consejo: cambia una opcion a la vez y comprueba que no desaparezcan efectos importantes del nivel.";
        } else if (es && page == 4) {
            pageText =
                "SMOOTHFRAME Y ESTABILIDAD\n\n"
                "SMOOTHFRAME ADAPTIVE: observa la duracion de las actualizaciones y ajusta solo trabajo opcional de particulas cuando detecta carga sostenida.\n\n"
                "60 FPS = 16.67 ms por actualizacion como referencia. Target FPS no desbloquea FPS ni cambia los Hz de pantalla.\n\n"
                "DIAGNOSTICS: muestra promedio, minimo, maximo y jitter de los intervalos observados. Son datos del delta de actualizacion del juego, no una medicion directa del refresco fisico del panel.";
        } else if (es) {
            pageText =
                "FRAME LAB - FUNCION EXPERIMENTAL\n\n"
                "ESTADO: fase temprana. Recopila estadisticas ligeras de intervalos de actualizacion para investigar futuras tecnicas de interpolacion.\n\n"
                "NO captura la imagen final de la pantalla, no calcula vectores de movimiento y NO genera frames intermedios. Tampoco aumenta los FPS reales ni promete menor latencia.\n\n"
                "ROADMAP: validar captura GLES, estudiar estimacion de movimiento, medir coste de GPU/RAM y latencia, y solo entonces probar interpolacion real.";
        } else if (page == 1) {
            pageText =
                "PROFILES AND HOW IT WORKS\n\n"
                "INTELLIGENT: measures update delta and gradually reduces optional particle work when high load is sustained.\n\n"
                "BALANCED: reduces the capacity of newly created particle systems. Existing systems are not resized.\n\n"
                "AGGRESSIVE: applies stronger visual reduction and skips some particle drawing. The level may look different.\n\n"
                "CUSTOM: uses your individual settings.\n\n"
                "IMPORTANT: presets do not reduce total object count or replace Geometry Dash's original trigger system.";
        } else if (page == 2) {
            pageText =
                "TRIGGER PROCESSING PROFILER\n\n"
                "MOVE: times the original group-movement processing pass.\n\n"
                "ROTATE: times the original rotation-processing pass.\n\n"
                "TRANSFORM / SCALE: times the original transform pass, including scale operations handled there.\n\n"
                "AREA: times the original area-effects pass.\n\n"
                "PULSE: runs through a separate effect-manager path and is not included in this profiler yet.\n\n"
                "This tool records CPU time, average, maximum, and call count. It does NOT replace, skip, or reorder triggers. It is opt-in and OFF by default. Real optimization requires profiling representative levels and frame-by-frame equivalence tests.";
        } else if (page == 3) {
            pageText =
                "VISUAL AND MEMORY OPTIONS\n\n"
                "PARTICLES: hide them, reduce the capacity of new systems, or cull systems outside the screen. Culling requires extra bounds calculations.\n\n"
                "SPRITES: culling affects eligible sprites only and may cost CPU in levels with thousands of objects. It is OFF by default.\n\n"
                "FAST LOAD: reduces capacity for particle systems created during level initialization; it cannot skip object parsing or texture loading.\n\n"
                "TRAILS / SHAKE / DEATH FX: hide visual effects but do not change collisions, death, triggers, or physics.\n\n"
                "Tip: change one option at a time and check that important level effects remain visible.";
        } else if (page == 4) {
            pageText =
                "SMOOTHFRAME AND STABILITY\n\n"
                "SMOOTHFRAME ADAPTIVE: samples game update intervals and adjusts optional particle work only after sustained pressure. Recovery is gradual.\n\n"
                "60 FPS = 16.67 ms per update as a reference. Target FPS does not unlock FPS or change display refresh rate.\n\n"
                "DIAGNOSTICS: reports average, minimum, maximum, and jitter of observed update intervals. This is not a direct measurement of the panel's physical presentation cadence.";
        } else {
            pageText =
                "FRAME LAB - EXPERIMENTAL FEATURE\n\n"
                "STATUS: early development. It collects lightweight statistics from game update intervals for future interpolation research.\n\n"
                "IT DOES NOT capture the final screen image, calculate motion vectors, or generate intermediate frames. It does not increase real FPS or promise lower latency.\n\n"
                "ROADMAP: validate GLES capture, investigate motion estimation, measure GPU/RAM cost and latency, and only then test real interpolation.";
        }
        FLAlertLayer::create(title, pageText, es ? "Cerrar" : "Close")->show();
    }

    void onOpenSettings(CCObject*) {
        geode::openSettingsPopup(Mod::get());
    }
};

class $modify(LiteFPSPlayLayer, PlayLayer) {
    struct Fields {
        float averageFrameTime = 0.f;
        float adaptiveTimer = 0.f;
        float settingsRefreshTimer = 0.f;
        float diagnosticsTimer = 0.f;
        float minFrameTime = 0.f;
        float maxFrameTime = 0.f;
        float frameTimeSum = 0.f;
        float frameTimeJitterSum = 0.f;
        float previousFrameTime = 0.f;
        float triggerDiagnosticsTimer = 0.f;
        std::array<float, 120> frameTimeWindow{};
        uint32_t frameTimeWindowCount = 0;
        uint32_t frameTimeWindowCursor = 0;
        uint32_t measuredFrames = 0;
        bool frameLabWarningShown = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        refreshSettings();
        s_adaptiveTier = 0;
        s_overBudgetTime = 0.f;
        s_recoveryTime = 0.f;
        s_renderFrame = 0;
        s_fastLoading = s_cfg.fastLoad;

        auto fields = m_fields.self();
        fields->averageFrameTime = 0.f;
        fields->adaptiveTimer = 0.f;
        fields->settingsRefreshTimer = 0.f;
        fields->diagnosticsTimer = 0.f;
        fields->minFrameTime = 0.f;
        fields->maxFrameTime = 0.f;
        fields->frameTimeSum = 0.f;
        fields->frameTimeJitterSum = 0.f;
        fields->previousFrameTime = 0.f;
        fields->triggerDiagnosticsTimer = 0.f;
        fields->frameTimeWindow.fill(0.f);
        fields->frameTimeWindowCount = 0;
        fields->frameTimeWindowCursor = 0;
        fields->measuredFrames = 0;
        fields->frameLabWarningShown = s_frameLabWarningAcknowledged;
        resetTriggerMetrics();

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
            // Keep the diagnostics window intact across settings refreshes;
            // otherwise its 5-second reporting interval could never complete.
            refreshSettings();
        }

        auto director = CCDirector::get();
        float sample = director ? director->getDeltaTime() : dt;
        if (!std::isfinite(sample) || sample <= 0.f) sample = dt;
        if (!std::isfinite(sample) || sample <= 0.f) return;
        // A frame taking ~1 second is exactly the case the adaptive mode must
        // react to (e.g. a very heavy level). Clamp pauses/stalls, do not drop
        // all slow samples above 500 ms.
        sample = std::clamp(sample, 0.001f, FRAME_SAMPLE_MAX);

        // SmoothFrame diagnostics and Frame Lab share one small cadence sampler.
        // Frame Lab only records timing data; it does not synthesize or present frames.
        const bool collectFrameData =
            (s_cfg.smoothFrameEnabled && s_cfg.smoothFrameDiagnostics) || s_cfg.frameInterpolationLab;
        if (collectFrameData) {
            if (fields->measuredFrames == 0) {
                fields->minFrameTime = sample;
                fields->maxFrameTime = sample;
            } else {
                fields->minFrameTime = std::min(fields->minFrameTime, sample);
                fields->maxFrameTime = std::max(fields->maxFrameTime, sample);
                fields->frameTimeJitterSum += std::abs(sample - fields->previousFrameTime);
            }
            fields->previousFrameTime = sample;
            fields->frameTimeSum += sample;
            // Ring buffer: constant-time sampling with no per-frame shifting.
            const auto windowSize = static_cast<uint32_t>(fields->frameTimeWindow.size());
            fields->frameTimeWindow[fields->frameTimeWindowCursor] = sample;
            fields->frameTimeWindowCursor = (fields->frameTimeWindowCursor + 1) % windowSize;
            fields->frameTimeWindowCount = std::min(fields->frameTimeWindowCount + 1, windowSize);
            ++fields->measuredFrames;
            fields->diagnosticsTimer += sample;
            if (fields->diagnosticsTimer >= 5.f && fields->measuredFrames > 1) {
                const float avg = fields->frameTimeSum / static_cast<float>(fields->measuredFrames);
                const float avgFps = avg > 0.f ? 1.f / avg : 0.f;
                const float jitterMs = (fields->frameTimeJitterSum / static_cast<float>(fields->measuredFrames - 1)) * 1000.f;
                std::array<float, 120> sortedWindow = fields->frameTimeWindow;
                std::sort(sortedWindow.begin(), sortedWindow.begin() + fields->frameTimeWindowCount);
                const auto percentileIndex = [count = fields->frameTimeWindowCount](float percentile) {
                    if (count <= 1) return std::size_t{0};
                    return static_cast<std::size_t>(std::ceil((static_cast<float>(count) - 1.f) * percentile));
                };
                const float p50Ms = sortedWindow[percentileIndex(0.50f)] * 1000.f;
                const float p95Ms = sortedWindow[percentileIndex(0.95f)] * 1000.f;
                if (s_cfg.smoothFrameEnabled && s_cfg.smoothFrameDiagnostics) {
                    log::info("SmoothFrame update-delta: reciprocal {:.1f} FPS | avg {:.2f} ms | p50 {:.2f} ms | p95 {:.2f} ms | min {:.2f} ms | max {:.2f} ms | jitter {:.2f} ms | samples {}. Not a physical display-presentation measurement.",
                        avgFps, avg * 1000.f, p50Ms, p95Ms, fields->minFrameTime * 1000.f, fields->maxFrameTime * 1000.f, jitterMs, fields->measuredFrames);
                }
                if (s_cfg.frameInterpolationLab) {
                    log::info("Frame Lab [EXPERIMENTAL]: update-delta reciprocal {:.1f} FPS | avg {:.2f} ms | p50 {:.2f} ms | p95 {:.2f} ms | jitter {:.2f} ms | samples {} | synthetic frames OFF. Final-frame capture, motion estimation, and presentation integration are not implemented.",
                        avgFps, avg * 1000.f, p50Ms, p95Ms, jitterMs, fields->measuredFrames);
                }
                fields->diagnosticsTimer = 0.f;
                fields->frameTimeSum = 0.f;
                fields->frameTimeJitterSum = 0.f;
                fields->minFrameTime = sample;
                fields->maxFrameTime = sample;
                fields->measuredFrames = 1;
                fields->frameTimeWindow.fill(0.f);
                fields->frameTimeWindow[0] = sample;
                fields->frameTimeWindowCount = 1;
                fields->frameTimeWindowCursor = 1;
            }
        } else {
            fields->diagnosticsTimer = 0.f;
            fields->frameTimeSum = 0.f;
            fields->frameTimeJitterSum = 0.f;
            fields->measuredFrames = 0;
            fields->frameTimeWindow.fill(0.f);
            fields->frameTimeWindowCount = 0;
        fields->frameTimeWindowCursor = 0;
        }

        if (s_cfg.triggerDiagnostics) {
            fields->triggerDiagnosticsTimer += sample;
            if (fields->triggerDiagnosticsTimer >= 5.f) {
                reportTriggerMetrics();
                fields->triggerDiagnosticsTimer = 0.f;
            }
        } else {
            fields->triggerDiagnosticsTimer = 0.f;
            resetTriggerMetrics();
        }

        if (!s_cfg.frameInterpolationLab) {
            fields->frameLabWarningShown = false;
            s_frameLabWarningAcknowledged = false;
        } else if (!fields->frameLabWarningShown) {
            showFrameLabWarning();
            fields->frameLabWarningShown = true;
        }

        fields->averageFrameTime = fields->averageFrameTime <= 0.f
            ? sample
            : fields->averageFrameTime * 0.86f + sample * 0.14f;
        fields->adaptiveTimer += sample;

        if (!isIntelligent() || !s_cfg.enableAdaptive || !s_cfg.smoothFrameEnabled) {
            s_adaptiveTier = 0;
            s_overBudgetTime = 0.f;
            s_recoveryTime = 0.f;
            fields->averageFrameTime = 0.f;
            fields->adaptiveTimer = 0.f;
            return;
        }
        updateAdaptiveTier(fields->averageFrameTime, sample);
    }
};
