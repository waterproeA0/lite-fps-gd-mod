#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJEffectManager.hpp>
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
    std::string s_lastAppliedProfile;
    bool s_frameLabWarningAcknowledged = false;

    enum class TriggerMetricID : std::size_t {
        Move, Rotate, TransformScale, Area,
        Follow, AdvancedFollow, DynamicActions, AreaEffects,
        ColorUpdate, EffectManagerUpdate, SpawnTriggers,
        Count
    };
    struct TriggerMetric {
        uint64_t calls = 0;       // all observed calls in the sample window
        uint64_t samples = 0;     // calls actually timed after per-category sampling
        uint64_t totalNanoseconds = 0;
        uint64_t maxNanoseconds = 0;
    };
    // Call-based sampling works in both PlayLayer and LevelEditorLayer. Normal
    // passes time one in four calls; high-frequency per-object color updates
    // time one in thirty-two calls to limit instrumentation cost.
    constexpr uint64_t TRIGGER_PROFILE_CALL_MASK = 0x3u;
    constexpr uint64_t TRIGGER_PROFILE_COLOR_CALL_MASK = 0x1Fu;

    void saturatingIncrement(uint64_t& value) {
        if (value != std::numeric_limits<uint64_t>::max()) ++value;
    }
    std::array<TriggerMetric, static_cast<std::size_t>(TriggerMetricID::Count)> s_triggerMetrics{};

    void resetTriggerMetrics() {
        for (auto& metric : s_triggerMetrics) metric = {};
    }

    template <typename Fn>
    inline void profileTrigger(TriggerMetricID id, Fn&& originalCall, bool sparseCalls = false) {
        // Hot-path optimization: do not query PlayLayer or touch the clock when
        // diagnostics are disabled. The original engine function is called
        // directly, with no trigger-state changes or altered timing.
        if (!s_cfg.triggerDiagnostics) {
            originalCall();
            return;
        }

        auto& metric = s_triggerMetrics[static_cast<std::size_t>(id)];
        saturatingIncrement(metric.calls);

        // Use per-category call sampling rather than a PlayLayer frame counter:
        // editor previews and gameplay therefore share the same predictable
        // profiler overhead. Per-object color updates get a sparser 1-in-32 rate.
        const auto sampleMask = sparseCalls ? TRIGGER_PROFILE_COLOR_CALL_MASK : TRIGGER_PROFILE_CALL_MASK;
        if ((metric.calls & sampleMask) != 1u) {
            originalCall();
            return;
        }

        const auto start = std::chrono::steady_clock::now();
        originalCall();
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
        const auto safeElapsed = static_cast<uint64_t>(std::max<std::int64_t>(0, static_cast<std::int64_t>(elapsed)));
        saturatingIncrement(metric.samples);
        const auto remaining = std::numeric_limits<uint64_t>::max() - metric.totalNanoseconds;
        metric.totalNanoseconds += std::min(safeElapsed, remaining);
        metric.maxNanoseconds = std::max(metric.maxNanoseconds, safeElapsed);
    }

    void reportTriggerMetrics() {
        static constexpr const char* names[] = {
            "Move pass", "Rotate pass", "Transform/Scale pass", "Area actions pass",
            "Follow pass", "Advanced Follow pass", "Dynamic object actions",
            "Area-effects subpass (overlaps Area)", "Base-layer color update (1-in-32 call sample)",
            "Effect-manager update (may overlap color/opacity/pulse work)", "Spawn-trigger update"
        };
        bool reportedAny = false;
        for (std::size_t i = 0; i < s_triggerMetrics.size(); ++i) {
            const auto& metric = s_triggerMetrics[i];
            if (metric.calls == 0) continue;
            const double averageUs = metric.samples > 0
                ? static_cast<double>(metric.totalNanoseconds) / static_cast<double>(metric.samples) / 1000.0
                : 0.0;
            const double maximumUs = static_cast<double>(metric.maxNanoseconds) / 1000.0;
            const double sampleRate = metric.calls > 0
                ? 100.0 * static_cast<double>(metric.samples) / static_cast<double>(metric.calls)
                : 0.0;
            log::info("Trigger profiler [{}]: sampled avg {:.2f} us | sampled max {:.2f} us | calls {} | timed {} ({:.1f}%)",
                names[i], averageUs, maximumUs, metric.calls, metric.samples, sampleRate);
            reportedAny = true;
        }
        if (!reportedAny) log::info("Trigger profiler: no trigger/effect processing calls in this sample window.");
        log::info("Trigger profiler: normal passes time 1-in-4 calls; per-object color updates time 1-in-32 calls. This sampling works in gameplay and editor. Area-effects timing overlaps the Area pass; the manager row can overlap color/opacity/pulse work. Do not sum overlapping rows.");
        resetTriggerMetrics();
    }

    constexpr float SETTINGS_REFRESH_INTERVAL = 0.75f;

    int parseTargetFps(const std::string& value) {
        int parsed = 60;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) return 60;
        return std::clamp(parsed, 24, 120);
    }

    // Presets must update both the live runtime snapshot and Geode's stored
    // settings. Previously only s_cfg was overridden, so the configuration
    // page kept showing stale values and switching to Custom was confusing.
    void applyProfilePresetToSettings(const std::string& profile) {
        auto mod = Mod::get();
        auto setBool = [&](const char* key, bool value) {
            mod->setSettingValue<bool>(key, value);
        };
        auto setInt = [&](const char* key, int64_t value) {
            mod->setSettingValue<int64_t>(key, value);
        };

        if (profile == "Custom") return; // Keep user-owned values intact.

        // Shared safe baseline for every non-Custom preset.
        setBool("cull-particles", false);
        setBool("cull-sprites", false);
        setBool("cull-editor", false);
        setBool("no-particles", false);
        setBool("no-shake", false);
        setBool("no-death", false);
        setBool("fast-load", false);
        setInt("particle-quality", 100);
        setInt("max-particles", 4096);

        if (profile == "Vanilla") {
            setBool("smoothframe-enabled", false);
            setBool("ultra-low-detail", false);
            setBool("reduce-particles", false);
            setBool("no-trails", false);
            setBool("trim-trigger-effects", false);
        } else if (profile == "Intelligent") {
            setBool("smoothframe-enabled", true);
            setBool("ultra-low-detail", false);
            setBool("reduce-particles", false);
            setBool("no-trails", false);
            setBool("trim-trigger-effects", true);
        } else if (profile == "Balanced") {
            setBool("smoothframe-enabled", false);
            setBool("ultra-low-detail", false);
            setBool("reduce-particles", true);
            setBool("no-trails", false);
            setBool("trim-trigger-effects", false);
        } else if (profile == "Aggressive") {
            setBool("smoothframe-enabled", false);
            setBool("ultra-low-detail", false);
            setBool("reduce-particles", true);
            setBool("no-trails", true);
            setBool("trim-trigger-effects", true);
            setInt("max-particles", 128);
        }
    }

    bool profilePresetWasModified(const std::string& profile, Mod* mod) {
        auto flag = [&](const char* key) { return mod->getSettingValue<bool>(key); };
        auto number = [&](const char* key) { return mod->getSettingValue<int64_t>(key); };
        const bool commonVisualsOff = !flag("cull-particles") && !flag("cull-sprites") &&
            !flag("cull-editor") && !flag("no-particles") && !flag("no-shake") &&
            !flag("no-death") && !flag("fast-load") && number("particle-quality") == 100;
        if (profile == "Vanilla") {
            return !commonVisualsOff || flag("smoothframe-enabled") || flag("ultra-low-detail") ||
                flag("reduce-particles") || flag("no-trails") || flag("trim-trigger-effects") ||
                number("max-particles") != 4096;
        }
        if (profile == "Intelligent") {
            return !commonVisualsOff || !flag("smoothframe-enabled") || flag("ultra-low-detail") ||
                flag("reduce-particles") || flag("no-trails") || !flag("trim-trigger-effects") ||
                number("max-particles") != 4096;
        }
        if (profile == "Balanced") {
            return !commonVisualsOff || flag("smoothframe-enabled") || flag("ultra-low-detail") ||
                !flag("reduce-particles") || flag("no-trails") || flag("trim-trigger-effects") ||
                number("max-particles") != 4096;
        }
        if (profile == "Aggressive") {
            return !commonVisualsOff || flag("smoothframe-enabled") || flag("ultra-low-detail") ||
                !flag("reduce-particles") || !flag("no-trails") || !flag("trim-trigger-effects") ||
                number("max-particles") != 128;
        }
        return false;
    }

    bool isIntelligent() { return s_cfg.profile == "Intelligent"; }
    bool isAggressive() { return s_cfg.profile == "Aggressive"; }
    bool isBalanced() { return s_cfg.profile == "Balanced"; }
    bool isUldmActive() { return s_cfg.ultraLowDetail; }

    void refreshSettings() {
        auto mod = Mod::get();
        s_cfg.profile = mod->getSettingValue<std::string>("profile");
        if (s_cfg.profile != s_lastAppliedProfile) {
            applyProfilePresetToSettings(s_cfg.profile);
            s_lastAppliedProfile = s_cfg.profile;
        } else if (s_cfg.profile != "Custom" && profilePresetWasModified(s_cfg.profile, mod)) {
            // Settings changed directly from Geode's settings page: preserve
            // that manual change by leaving the preset and entering Custom.
            s_cfg.profile = "Custom";
            s_lastAppliedProfile = "Custom";
            mod->setSettingValue<std::string>("profile", "Custom");
            log::info("Lite FPS: manual settings override detected; switched profile to Custom.");
        }
        // Presets are committed once per profile transition. The normal
        // refresh path below now reads the real stored values back from Geode.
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

        if (s_cfg.profile != "Vanilla" && s_cfg.profile != "Intelligent" && s_cfg.profile != "Balanced" && s_cfg.profile != "Aggressive" && s_cfg.profile != "Custom")
            s_cfg.profile = "Intelligent";

        // Vanilla Fidelity is the private-test baseline: keep the original
        // game's visual workload and adaptive behavior. Diagnostics may still
        // be enabled because they observe timing without changing gameplay.
        if (s_cfg.profile == "Vanilla") {
            s_cfg.enableAdaptive = false;
            s_cfg.smoothFrameEnabled = false;
            s_cfg.ultraLowDetail = false;
            s_cfg.cullParticles = false;
            s_cfg.cullSprites = false;
            s_cfg.cullEditor = false;
            s_cfg.noParticles = false;
            s_cfg.reduceParticles = false;
            s_cfg.noTrails = false;
            s_cfg.noShake = false;
            s_cfg.noDeath = false;
            s_cfg.fastLoad = false;
            s_cfg.trimTriggerEffects = false;
            s_cfg.particleQuality = 100;
            s_cfg.maxParticlesPerSystem = 4096;
        }
        // Apply preset values when not in Custom mode
        else if (s_cfg.profile == "Intelligent") {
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
                if (s_cfg.profile == "Vanilla") log::info("Lite FPS: Vanilla Fidelity activo; no se aplican recortes ni reducciones visuales.");
                else if (s_cfg.profile == "Intelligent") log::info("Lite FPS: perfil Inteligente activo; ajustes adaptativos por tiempo de frame.");
                else if (s_cfg.profile == "Balanced") log::info("Lite FPS: perfil Equilibrado activo; reducción moderada de partículas nuevas.");
                else if (s_cfg.profile == "Aggressive") log::info("Lite FPS: perfil Agresivo activo; reducción visual fuerte.");
                else log::info("Lite FPS: perfil Personalizado activo; se usan tus opciones individuales.");
            } else {
                if (s_cfg.profile == "Vanilla") log::info("Lite FPS: Vanilla Fidelity active; visual culling and reductions are disabled.");
                else if (s_cfg.profile == "Intelligent") log::info("Lite FPS: Intelligent profile active; adaptive frame-time quality.");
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
        ? "LABORATORIO DE MEDICION EXPERIMENTAL\n\nFrame Lab analiza intervalos de actualizacion, percentiles p50/p95/p99, jitter, porcentaje dentro del presupuesto objetivo y picos de retraso. La estimacion 1% low se deriva del p99; no es una lectura directa del contador FPS de la pantalla.\n\nNO genera frames intermedios. No mide directamente la presentacion fisica del panel ni el tiempo GPU. Tampoco modifica fisica, controles, triggers o audio. La captura GLES, estimacion de movimiento y composicion de frames siguen pendientes."
        : "EXPERIMENTAL MEASUREMENT MODE\n\nFrame Lab analyzes update intervals, p50/p95/p99 percentiles, jitter, time within the configured frame budget, and long-delay spikes. Its 1% low estimate is derived from p99; it is not a direct reading of the display FPS counter.\n\nIt does NOT generate or insert intermediate frames. It does not directly measure physical panel presentation or GPU time, and it does not change physics, input, triggers, or audio. GLES capture, motion estimation, and frame compositing are still unimplemented.";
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

    void processAreaEffects(std::vector<EnterEffectInstance>* effects, GJAreaActionType type, float dt, bool visibleFrame) {
        profileTrigger(TriggerMetricID::AreaEffects, [&] {
            GJBaseGameLayer::processAreaEffects(effects, type, dt, visibleFrame);
        });
    }

    void processFollowActions() {
        profileTrigger(TriggerMetricID::Follow, [&] { GJBaseGameLayer::processFollowActions(); });
    }

    void processAdvancedFollowActions(float dt) {
        profileTrigger(TriggerMetricID::AdvancedFollow, [&] {
            GJBaseGameLayer::processAdvancedFollowActions(dt);
        });
    }

    void processDynamicObjectActions(int type, float dt) {
        profileTrigger(TriggerMetricID::DynamicActions, [&] {
            GJBaseGameLayer::processDynamicObjectActions(type, dt);
        });
    }

    void updateColor(cocos2d::ccColor3B& color, float fadeTime, int colorID, bool blending,
                     float opacity, cocos2d::ccHSVValue& copyHSV, int colorIDToCopy,
                     bool copyOpacity, EffectGameObject* callerObject, int unk1, int unk2) {
        profileTrigger(TriggerMetricID::ColorUpdate, [&] {
            GJBaseGameLayer::updateColor(color, fadeTime, colorID, blending, opacity,
                                         copyHSV, colorIDToCopy, copyOpacity, callerObject, unk1, unk2);
        }, true);
    }

    void shakeCamera(float duration, float strength, float interval) {
        // Keep trigger execution intact; this hook trims only the camera-shake
        // visual side-effect when the user explicitly enables a reduction mode.
        if (s_cfg.noShake || shouldTrimTriggerVisuals()) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};

class $modify(GJEffectManager) {
    void updateEffects(float dt) {
        profileTrigger(TriggerMetricID::EffectManagerUpdate, [&] {
            GJEffectManager::updateEffects(dt);
        });
    }

    void updateSpawnTriggers(float dt) {
        profileTrigger(TriggerMetricID::SpawnTriggers, [&] {
            GJEffectManager::updateSpawnTriggers(dt);
        });
    }
};

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (PlayLayer::get() && (s_cfg.noDeath || isUldmActive() || isAggressive())) return;
        PlayerObject::playDeathEffect();
    }
};

// Private-test guidebook: a paginated, parchment-style manual with direct
// controls. Every control writes to Geode's persistent setting store.
class LiteFPSGuidebookPopup : public geode::Popup {
    int m_page = 0;
    CCLabelBMFont* m_pageTitle = nullptr;
    CCLabelBMFont* m_body = nullptr;
    CCLabelBMFont* m_pageCount = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    CCMenu* m_controlMenu = nullptr;
    CCMenu* m_navigationMenu = nullptr;

    void addBookButton(std::string const& text, int tag, float x, float y, float scale = 0.34f) {
#if !LFB_BUILD_IOS
    auto item = CCMenuItemFont::create(text.c_str(), this, menu_selector(LiteFPSGuidebookPopup::onControl));
    if (!item) return;
    item->setTag(tag);
    item->setScale(scale);
    item->setPosition(CCPointMake(x, y));
    m_controlMenu->addChild(item);
#endif
}

    void rebuildControls() {
        if (!m_controlMenu) return;
        m_controlMenu->removeAllChildrenWithCleanup(true);
        auto mod = Mod::get();
        if (m_page == 0) {
            addBookButton("TOGGLE SMOOTHFRAME", 1, 0.f, 62.f, 0.37f);
            addBookButton("OPEN PERFORMANCE SETTINGS", 2, 0.f, 38.f, 0.32f);
        } else if (m_page == 1) {
            addBookButton("TARGET FPS", 3, 0.f, 62.f, 0.36f);
            addBookButton("- FPS", 4, -72.f, 38.f, 0.34f);
            addBookButton("+ FPS", 5, 72.f, 38.f, 0.34f);
            addBookButton("SENSITIVITY", 6, 0.f, 14.f, 0.34f);
            addBookButton("-", 7, -72.f, -10.f, 0.38f);
            addBookButton("+", 8, 72.f, -10.f, 0.38f);
        } else if (m_page == 2) {
            addBookButton("TOGGLE TRIGGER PROFILER", 9, 0.f, 54.f, 0.36f);
            addBookButton("HOW TO READ TRIGGER LOG", 10, 0.f, 28.f, 0.31f);
        } else if (m_page == 3) {
            addBookButton("TOGGLE ULTRA LOW DETAIL", 11, 0.f, 65.f, 0.34f);
            addBookButton("TOGGLE CULL PARTICLES", 12, 0.f, 40.f, 0.34f);
            addBookButton("TOGGLE CULL SPRITES", 13, 0.f, 15.f, 0.34f);
            addBookButton("TOGGLE NO PARTICLES", 14, 0.f, -10.f, 0.34f);
        } else if (m_page == 4) {
            addBookButton("TOGGLE SMOOTHFRAME LOGS", 15, 0.f, 56.f, 0.34f);
            addBookButton("TOGGLE FRAME LAB", 16, 0.f, 30.f, 0.34f);
        } else if (m_page == 5) {
            addBookButton("TOGGLE FAST LOAD", 17, 0.f, 62.f, 0.35f);
            addBookButton("TOGGLE NO TRAILS", 18, 0.f, 38.f, 0.35f);
            addBookButton("MAX PARTICLES", 19, 0.f, 14.f, 0.34f);
            addBookButton("-", 20, -72.f, -10.f, 0.38f);
            addBookButton("+", 21, 72.f, -10.f, 0.38f);
        } else {
            addBookButton("CURRENT PROFILE", 22, 0.f, 54.f, 0.36f);
            addBookButton("NEXT PROFILE", 23, 0.f, 29.f, 0.34f);
            addBookButton("RESTORE VANILLA FIDELITY", 24, 0.f, 3.f, 0.31f);
            addBookButton("OPEN GEODE SETTINGS", 25, 0.f, -23.f, 0.31f);
        }
    }

    void updateStatusLine() {
        if (!m_statusLabel) return;
        auto mod = Mod::get();
        std::string status;
        switch (m_page) {
            case 0: status = fmt::format("SmoothFrame: {}", s_cfg.smoothFrameEnabled ? "ON" : "OFF"); break;
            case 1: status = fmt::format("Target: {} FPS  |  Sensitivity: {}", mod->getSettingValue<std::string>("target-fps"), mod->getSettingValue<int64_t>("adaptive-sensitivity")); break;
            case 2: status = fmt::format("Trigger profiler: {}", s_cfg.triggerDiagnostics ? "ON" : "OFF"); break;
            case 3: status = fmt::format("ULDM {}  |  Particles {}  |  Sprites {}", s_cfg.ultraLowDetail ? "ON" : "OFF", s_cfg.cullParticles ? "ON" : "OFF", s_cfg.cullSprites ? "ON" : "OFF"); break;
            case 4: status = fmt::format("Smooth logs {}  |  FPS Generator Lab {}", s_cfg.smoothFrameDiagnostics ? "ON" : "OFF", s_cfg.frameInterpolationLab ? "ON" : "OFF"); break;
            case 5: status = fmt::format("Fast Load {}  |  No Trails {}  |  Max: {}", s_cfg.fastLoad ? "ON" : "OFF", s_cfg.noTrails ? "ON" : "OFF", s_cfg.maxParticlesPerSystem); break;
            default: status = fmt::format("Profile: {}", mod->getSettingValue<std::string>("profile")); break;
        }
        m_statusLabel->setString(status.c_str());
    }

    void updatePage() {
        refreshSettings();
        static const char* titlesEN[] = {
            "SMOOTHFRAME ADAPTIVE", "ADAPTIVE TARGET", "TRIGGER PERFORMANCE",
            "VISUALS & CULLING", "FPS GENERATOR LAB", "LOADING & MEMORY", "TEST PROFILES"
        };
        static const char* titlesES[] = {
            "SMOOTHFRAME ADAPTIVE", "OBJETIVO ADAPTATIVO", "RENDIMIENTO DE TRIGGERS",
            "VISUAL Y RECORTE", "FPS GENERATOR LAB", "CARGA Y MEMORIA", "PERFILES DE PRUEBA"
        };
        static const char* pagesEN[] = {
            "SMOOTHFRAME ADAPTIVE:\nsamples game update intervals\nand adjusts optional particle\nwork only after sustained\npressure. Recovery is gradual.\n\n60 FPS = 16.67 ms per update.\nTarget FPS does not unlock FPS\nor change display refresh rate.",
            "TARGET FPS is a reference for\nSmoothFrame's adaptive quality.\nIt does NOT change Geometry Dash's\nframe cap or Android refresh rate.\n\nSensitivity controls how long\nslow frames must persist before\noptional visual work is reduced.\nHigher sensitivity reacts later.",
            "MOVE / ROTATE / TRANSFORM-SCALE\nAREA / FOLLOW / ADVANCED FOLLOW\nDYNAMIC ACTIONS / SPAWN are tracked.\nColor updates use sparse sampling.\nThe effect-manager row covers\ncolor, opacity/fade and pulse work.\n\nArea Effects and Effect Manager\nrows include nested work. Do not\nadd nested timings together.\nOriginal trigger code still runs.",
            "These options affect drawing or\nnew particle-system capacity.\nCulling can cost CPU and may cause\nedge pop-in. No Particles, Trails,\nand ULDM change visual output.\n\nFor vanilla-equivalent tests, keep\nthese options OFF and use the\nVanilla Fidelity profile.",
            "FRAME LAB records update cadence:\np50/p95/p99, jitter, target-budget\nadherence, 1.5x/2x spikes and\npauses of at least 100 ms.\n\n1% low is estimated from p99.\nIt does not measure panel scanout\nor GPU time and does not generate\nintermediate frames.",
            "FAST LOAD reduces capacity for\nnew particle systems during level\ninitialization. Max Particles limits\nnew systems when a reduction mode\nis active. Existing systems are not\nresized. This does not reduce level\nobject parsing or texture loading.",
            "VANILLA FIDELITY disables the\nmod's visual reductions and adaptive\nparticle changes. Diagnostics may\nremain enabled because they observe\nwithout changing game behavior.\n\nUse Custom or another profile to\ntest optional performance features.\nThis is a private test build."
        };
        static const char* pagesES[] = {
            "SMOOTHFRAME ADAPTIVE:\nobserva los intervalos de\nactualizacion del juego y ajusta\ntrabajo opcional de particulas\nsolo tras carga sostenida.\nLa recuperacion es gradual.\n\n60 FPS = 16.67 ms por actualizacion.\nTarget FPS no desbloquea FPS ni\ncambia los Hz de pantalla.",
            "TARGET FPS es una referencia\npara la calidad adaptativa de\nSmoothFrame. NO cambia el limite\nde FPS del juego ni los Hz de\nAndroid.\n\nSensitivity controla cuanto debe\ndurar una bajada antes de reducir\ntrabajo visual opcional. Un valor\nmayor tarda mas en reaccionar.",
            "MOVE / ROTATE / TRANSFORM-SCALE\nAREA / FOLLOW / ADVANCED FOLLOW\nDYNAMIC ACTIONS / SPAWN se miden.\nColor usa muestreo reducido.\nEffect Manager agrupa color,\nopacidad/fade y pulse.\n\nArea Effects y Effect Manager\nincluyen trabajo anidado. No sumes\nesos tiempos entre si. El codigo\noriginal de triggers sigue activo.",
            "Estas opciones afectan el dibujo\no la capacidad de particulas nuevas.\nEl culling puede costar CPU y crear\naparicion tardia en los bordes.\nNo Particles, Trails y ULDM cambian\nla apariencia.\n\nPara pruebas equivalentes a vanilla,\nusa Vanilla Fidelity.",
            "FRAME LAB registra intervalos:\np50/p95/p99, jitter, porcentaje\ndentro del objetivo, picos 1.5x/2x\ny pausas de al menos 100 ms.\n\n1% low se estima desde p99. No mide\nel panel ni el tiempo GPU, tampoco\ngenera frames intermedios.",
            "FAST LOAD reduce la capacidad de\nsistemas de particulas nuevos\ndurante la carga. Max Particles\nlimita sistemas nuevos cuando hay\nreduccion activa. Los sistemas ya\ncreados no se redimensionan. No\nreduce lectura de objetos ni texturas.",
            "VANILLA FIDELITY desactiva las\nreducciones visuales y los cambios\nadaptativos de particulas del mod.\nLos diagnósticos pueden seguir\nactivos porque solo observan.\n\nUsa Custom u otro perfil para\nprobar funciones opcionales. Esta\nes una version privada de pruebas."
        };
        auto const& titles = s_cfg.languageSpanish ? titlesES : titlesEN;
        auto const& pages = s_cfg.languageSpanish ? pagesES : pagesEN;
        if (m_pageTitle) m_pageTitle->setString(titles[m_page]);
        if (m_body) m_body->setString(pages[m_page]);
        if (m_pageCount) m_pageCount->setString(fmt::format("{} / 7", m_page + 1).c_str());
        updateStatusLine();
        rebuildControls();
    }

    void makeVanillaFidelity() {
        auto mod = Mod::get();
        mod->setSettingValue<std::string>("profile", "Vanilla");
        const char* keys[] = {
            "ultra-low-detail", "cull-particles", "cull-sprites", "cull-editor",
            "no-particles", "reduce-particles", "no-trails", "no-shake",
            "no-death", "fast-load", "trim-trigger-effects", "smoothframe-enabled"
        };
        for (auto key : keys) mod->setSettingValue<bool>(key, false);
        mod->setSettingValue<int64_t>("particle-quality", 100);
        mod->setSettingValue<int64_t>("max-particles", 4096);
        refreshSettings();
    }

    void onPrevious(CCObject*) { m_page = std::max(0, m_page - 1); updatePage(); }
    void onNext(CCObject*) { m_page = std::min(6, m_page + 1); updatePage(); }

    void onControl(CCObject* sender) {
        auto item = typeinfo_cast<CCMenuItem*>(sender);
        if (!item) return;
        auto mod = Mod::get();
        const int tag = item->getTag();
        auto enableCustomForGameplayOptions = [&] {
            if (mod->getSettingValue<std::string>("profile") != "Custom")
                mod->setSettingValue<std::string>("profile", "Custom");
        };
        switch (tag) {
            case 1:
                enableCustomForGameplayOptions();
                mod->setSettingValue<bool>("smoothframe-enabled", !s_cfg.smoothFrameEnabled);
                break;
            case 2: case 3: case 6: geode::openSettingsPopup(mod); return;
            case 4: case 5: {
                static const int fpsValues[] = {24, 30, 45, 60, 90, 120};
                auto value = mod->getSettingValue<std::string>("target-fps");
                int current = 60;
                try { current = std::stoi(value); } catch (...) {}
                int index = 3;
                for (int i = 0; i < 6; ++i) if (fpsValues[i] == current) index = i;
                index = std::clamp(index + (tag == 5 ? 1 : -1), 0, 5);
                mod->setSettingValue<std::string>("target-fps", std::to_string(fpsValues[index]));
                break;
            }
            case 7: case 8: {
                auto value = mod->getSettingValue<int64_t>("adaptive-sensitivity");
                value = std::clamp<int64_t>(value + (tag == 8 ? 2 : -2), 100, 140);
                mod->setSettingValue<int64_t>("adaptive-sensitivity", value);
                break;
            }
            case 9:
                mod->setSettingValue<bool>("trigger-diagnostics", !mod->getSettingValue<bool>("trigger-diagnostics"));
                resetTriggerMetrics();
                break;
            case 10:
                log::info("Lite FPS private test: trigger profiler reports in the Geode log every 5 seconds while enabled.");
                break;
            case 11: case 12: case 13: case 14: case 17: case 18: {
                enableCustomForGameplayOptions();
                const char* key = tag == 11 ? "ultra-low-detail" : tag == 12 ? "cull-particles" :
                    tag == 13 ? "cull-sprites" : tag == 14 ? "no-particles" :
                    tag == 17 ? "fast-load" : "no-trails";
                const bool current = tag == 11 ? s_cfg.ultraLowDetail : tag == 12 ? s_cfg.cullParticles :
                    tag == 13 ? s_cfg.cullSprites : tag == 14 ? s_cfg.noParticles :
                    tag == 17 ? s_cfg.fastLoad : s_cfg.noTrails;
                mod->setSettingValue<bool>(key, !current);
                break;
            }
            case 15:
                mod->setSettingValue<bool>("smoothframe-diagnostics", !mod->getSettingValue<bool>("smoothframe-diagnostics"));
                break;
            case 16:
                mod->setSettingValue<bool>("frame-interpolation-lab", !mod->getSettingValue<bool>("frame-interpolation-lab"));
                s_frameLabWarningAcknowledged = false;
                break;
            case 20: case 21: {
                enableCustomForGameplayOptions();
                auto value = static_cast<int64_t>(s_cfg.maxParticlesPerSystem);
                value = std::clamp<int64_t>(value + (tag == 21 ? 256 : -256), 32, 4096);
                mod->setSettingValue<int64_t>("max-particles", value);
                break;
            }
            case 19: case 22: geode::openSettingsPopup(mod); return;
            case 23: {
                static const char* profiles[] = {"Vanilla", "Intelligent", "Balanced", "Aggressive", "Custom"};
                auto current = mod->getSettingValue<std::string>("profile");
                int index = 0;
                for (int i = 0; i < 5; ++i) if (current == profiles[i]) index = i;
                mod->setSettingValue<std::string>("profile", profiles[(index + 1) % 5]);
                break;
            }
            case 24: makeVanillaFidelity(); break;
            case 25: geode::openSettingsPopup(mod); return;
            default: break;
        }
        refreshSettings();
        updateStatusLine();
    }

    bool init() {
        if (!Popup::init(330.f, 264.f)) return false;
        this->setTitle("LITE FPS | FIELD GUIDE");
        auto paper = CCLayerColor::create(ccColor4B{225, 207, 163, 255}, 300.f, 206.f);
        if (paper) {
            paper->setPosition(CCPointMake(15.f, 32.f));
            m_mainLayer->addChild(paper, -1);
        }
        auto seam = CCLayerColor::create(ccColor4B{135, 103, 62, 190}, 1.f, 184.f);
        if (seam) {
            seam->setPosition(CCPointMake(164.5f, 43.f));
            m_mainLayer->addChild(seam, 0);
        }
        m_pageTitle = CCLabelBMFont::create("", "bigFont.fnt");
        if (m_pageTitle) {
            m_pageTitle->setScale(0.36f);
            m_pageTitle->setColor(ccColor3B{68, 48, 30});
            m_pageTitle->setPosition(CCPointMake(165.f, 222.f));
            m_mainLayer->addChild(m_pageTitle, 2);
        }
        m_body = CCLabelBMFont::create("", "bigFont.fnt");
        if (m_body) {
            m_body->setScale(0.25f);
            m_body->setColor(ccColor3B{56, 43, 28});
            m_body->setAnchorPoint(CCPointMake(0.f, 1.f));
            m_body->setPosition(CCPointMake(29.f, 195.f));
            m_mainLayer->addChild(m_body, 2);
        }
        m_statusLabel = CCLabelBMFont::create("", "bigFont.fnt");
        if (m_statusLabel) {
            m_statusLabel->setScale(0.27f);
            m_statusLabel->setColor(ccColor3B{68, 48, 30});
            m_statusLabel->setPosition(CCPointMake(165.f, 84.f));
            m_mainLayer->addChild(m_statusLabel, 4);
        }
        m_controlMenu = CCMenu::create();
        if (m_controlMenu) {
            m_controlMenu->setPosition(CCPointMake(165.f, 0.f));
            m_mainLayer->addChild(m_controlMenu, 5);
        }
        m_navigationMenu = CCMenu::create();
        if (m_navigationMenu) {
            m_navigationMenu->setPosition(CCPointZero);
        m_mainLayer->addChild(m_navigationMenu, 6);
#if !LFB_BUILD_IOS
        auto previous = CCMenuItemFont::create("< PREV", this, menu_selector(LiteFPSGuidebookPopup::onPrevious));
        auto next = CCMenuItemFont::create("NEXT >", this, menu_selector(LiteFPSGuidebookPopup::onNext));
        if (previous) { previous->setScale(0.34f); previous->setPosition(CCPointMake(66.f, 18.f)); m_navigationMenu->addChild(previous); }
        if (next) { next->setScale(0.34f); next->setPosition(CCPointMake(264.f, 18.f)); m_navigationMenu->addChild(next); }
#endif
        }
        m_pageCount = CCLabelBMFont::create("1 / 7", "bigFont.fnt");
        if (m_pageCount) {
            m_pageCount->setScale(0.32f);
            m_pageCount->setColor(ccColor3B{68, 48, 30});
            m_pageCount->setPosition(CCPointMake(165.f, 18.f));
            m_mainLayer->addChild(m_pageCount, 6);
        }
        updatePage();
        return true;
    }

public:
    static LiteFPSGuidebookPopup* create() {
        auto ret = new LiteFPSGuidebookPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// A compact in-level panel. Detailed documentation and practical controls now
// live together in the paginated guidebook rather than separate alert boxes.
class $modify(LiteFPSLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool isGauntletSpecial) {
        if (!LevelInfoLayer::init(level, isGauntletSpecial)) return false;
        refreshSettings();
        if (!level || level->m_levelID.value() <= 0) return true;

        auto menu = CCMenu::create();
        if (!menu) return true;
        menu->setID("lite-fps-control-panel");
        auto panel = CCLayerColor::create(ccColor4B{10, 14, 24, 218}, 166.f, 220.f);
        if (panel) { panel->setPosition(CCPointMake(-83.f, -110.f)); menu->addChild(panel, -10); }

        auto heading = CCLabelBMFont::create("LITE FPS", "bigFont.fnt");
        if (heading) { heading->setScale(0.48f); heading->setPosition(CCPointMake(0.f, 91.f)); menu->addChild(heading); }
        auto subheading = CCLabelBMFont::create("PRIVATE TEST BUILD", "bigFont.fnt");
        if (subheading) { subheading->setScale(0.23f); subheading->setPosition(CCPointMake(0.f, 72.f)); menu->addChild(subheading); }

        auto uldmToggle = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(LiteFPSLevelInfoLayer::onToggleUldm), 0.62f);
        if (uldmToggle) {
            uldmToggle->setID("lite-fps-ultra-low-detail-toggle");
            uldmToggle->toggle(s_cfg.ultraLowDetail);
            uldmToggle->setPosition(CCPointMake(-58.f, 48.f));
            menu->addChild(uldmToggle);
        }
        auto uldmLabel = CCLabelBMFont::create("ULTRA LOW DETAIL", "bigFont.fnt");
        if (uldmLabel) { uldmLabel->setScale(0.27f); uldmLabel->setAnchorPoint(CCPointMake(0.f, 0.5f)); uldmLabel->setPosition(CCPointMake(-39.f, 48.f)); menu->addChild(uldmLabel); }

#if !LFB_BUILD_IOS
        auto guide = CCMenuItemFont::create("OPEN GUIDEBOOK", this, menu_selector(LiteFPSLevelInfoLayer::onOpenGuidebook));
        if (guide) { guide->setScale(0.42f); guide->setPosition(CCPointMake(0.f, 8.f)); menu->addChild(guide); }
        auto settings = CCMenuItemFont::create("GEODE SETTINGS", this, menu_selector(LiteFPSLevelInfoLayer::onOpenSettings));
        if (settings) { settings->setScale(0.36f); settings->setPosition(CCPointMake(0.f, -24.f)); menu->addChild(settings); }
#endif

        auto status = CCLabelBMFont::create(s_cfg.profile == "Vanilla" ? "VANILLA FIDELITY" : "EXPERIMENTAL PROFILE", "bigFont.fnt");
        if (status) { status->setScale(0.24f); status->setPosition(CCPointMake(0.f, -62.f)); menu->addChild(status); }
        auto director = CCDirector::get();
        if (director) {
            auto win = director->getWinSize();
            menu->setPosition(CCPointMake(win.width - 91.f, win.height * 0.60f));
            this->addChild(menu, 100);
        }
        return true;
    }

    void onToggleUldm(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);
        if (!toggle) return;
        const bool enabled = toggle->isToggled();
        auto mod = Mod::get();
        if (mod->getSettingValue<std::string>("profile") != "Custom") mod->setSettingValue<std::string>("profile", "Custom");
        mod->setSettingValue<bool>("ultra-low-detail", enabled);
        s_cfg.ultraLowDetail = enabled;
    }
    void onOpenGuidebook(CCObject*) { LiteFPSGuidebookPopup::create()->show(); }
    void onOpenSettings(CCObject*) { geode::openSettingsPopup(Mod::get()); }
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
        uint32_t overBudgetFrames = 0;
        uint32_t stutterFrames = 0;
        uint32_t severeStutterFrames = 0;
        uint32_t longStallFrames = 0;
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
        fields->overBudgetFrames = 0;
        fields->stutterFrames = 0;
        fields->severeStutterFrames = 0;
        fields->longStallFrames = 0;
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

        const bool adaptiveActive = isIntelligent() && s_cfg.enableAdaptive && s_cfg.smoothFrameEnabled;
        const bool collectFrameData = s_cfg.smoothFrameDiagnostics || s_cfg.frameInterpolationLab;
        const bool needTriggerDiagnostics = s_cfg.triggerDiagnostics;
        // Vanilla Fidelity with diagnostics disabled takes a very short path:
        // no delta-time query, ring-buffer work, sorting, or adaptive bookkeeping.
        if (!adaptiveActive && !collectFrameData && !needTriggerDiagnostics) {
            fields->averageFrameTime = 0.f;
            fields->adaptiveTimer = 0.f;
            fields->diagnosticsTimer = 0.f;
            return;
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
        if (collectFrameData) {
            const float targetFrameBudget = 1.f / static_cast<float>(std::clamp(s_cfg.targetFps, 24, 120));
            if (sample > targetFrameBudget) ++fields->overBudgetFrames;
            if (sample > targetFrameBudget * 1.5f) ++fields->stutterFrames;
            if (sample > targetFrameBudget * 2.f) ++fields->severeStutterFrames;
            if (sample >= 0.100f) ++fields->longStallFrames;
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
                const float p99Ms = sortedWindow[percentileIndex(0.99f)] * 1000.f;
                const float onePercentLow = p99Ms > 0.f ? 1000.f / p99Ms : 0.f;
                const float overBudgetPct = 100.f * static_cast<float>(fields->overBudgetFrames) / static_cast<float>(fields->measuredFrames);
                if (s_cfg.smoothFrameDiagnostics) {
                    log::info("SmoothFrame update-delta: reciprocal {:.1f} FPS | avg {:.2f} ms | p50 {:.2f} ms | p95 {:.2f} ms | p99 {:.2f} ms | 1% low est. {:.1f} FPS | min {:.2f} ms | max {:.2f} ms | jitter {:.2f} ms | over-budget {:.1f}% | samples {}. Times are update intervals, not physical panel presentation.",
                        avgFps, avg * 1000.f, p50Ms, p95Ms, p99Ms, onePercentLow, fields->minFrameTime * 1000.f, fields->maxFrameTime * 1000.f, jitterMs, overBudgetPct, fields->measuredFrames);
                }
                if (s_cfg.frameInterpolationLab) {
                    log::info("Frame Lab [EXPERIMENTAL]: update-delta {:.1f} reciprocal FPS | avg {:.2f} ms | p50 {:.2f} ms | p95 {:.2f} ms | p99 {:.2f} ms | 1% low est. {:.1f} FPS | jitter {:.2f} ms | within target {:.1f}% | >1.5x {} | >2x {} | >100ms {} | samples {} | synthetic frames OFF. No direct panel/GPU timing.",
                        avgFps, avg * 1000.f, p50Ms, p95Ms, p99Ms, onePercentLow, jitterMs, 100.f - overBudgetPct,
                        fields->stutterFrames, fields->severeStutterFrames, fields->longStallFrames, fields->measuredFrames);
                }
                fields->diagnosticsTimer = 0.f;
                fields->frameTimeSum = 0.f;
                fields->frameTimeJitterSum = 0.f;
                fields->minFrameTime = sample;
                fields->maxFrameTime = sample;
                fields->measuredFrames = 1;
                fields->overBudgetFrames = sample > targetFrameBudget ? 1u : 0u;
                fields->stutterFrames = sample > targetFrameBudget * 1.5f ? 1u : 0u;
                fields->severeStutterFrames = sample > targetFrameBudget * 2.f ? 1u : 0u;
                fields->longStallFrames = sample >= 0.100f ? 1u : 0u;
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
            fields->overBudgetFrames = 0;
            fields->stutterFrames = 0;
            fields->severeStutterFrames = 0;
            fields->longStallFrames = 0;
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
