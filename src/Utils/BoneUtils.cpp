#include "Utils/BoneUtils.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <utility>

#include "Config.h"
#include "RE/B/BSFixedString.h"
#include "RE/B/BSModelDB.h"
#include "RE/M/Misc.h"
#include "RE/N/NiAVObject.h"
#include "RE/N/NiMatrix3.h"
#include "RE/N/NiPoint3.h"
#include "RE/N/NiSmartPointer.h"
#include "RE/P/PlayerCharacter.h"
#include "RE/T/TESNPC.h"
#include "RE/T/TESRace.h"

using namespace SKSE::log;

namespace {
    using namespace Utils::BoneUtils;

    // Standard Skyrim skeleton bone names. Slots 0/1 = feet, slots 2/3 = toes.
    constexpr std::array<const char*, kFootBoneCount> kBoneNames = {
        "NPC L Foot [Lft ]",
        "NPC R Foot [Rft ]",
        "NPC L Toe0 [LToe]",
        "NPC R Toe0 [RToe]",
    };

    // The actor must stay (nearly) motionless for this long before its pose is considered a clean idle pose.
    constexpr float kStillTimeRequired = 0.30f;
    // How long to wait after a scene ended before sampling the actor again.
    constexpr float kPostSceneCooldown = 0.75f;
    // Per-frame displacement threshold (game units) below which the actor counts as stationary.
    constexpr float kStillDistanceThreshold = 0.5f;

    enum ReferenceSource : std::uint8_t {
        kSourceCleanIdle = 0,
        kSourceBindPose = 1,
        kSourceCurrentPose = 2,
    };

    struct CleanPoseEntry {
        std::array<RE::NiMatrix3, kFootBoneCount> rotations{};
        std::array<bool, kFootBoneCount> valid{};

        // Sampling state
        RE::NiPointer<RE::NiAVObject> root;
        std::array<RE::NiPointer<RE::NiAVObject>, kFootBoneCount> nodes;
        bool nodesResolved{false};
        bool hasLastPos{false};
        RE::NiPoint3 lastPos{};
        float stillTime{0.0f};
        float cooldown{0.0f};
    };

    struct SceneSlot {
        RE::NiPointer<RE::NiAVObject> node;
        RE::NiMatrix3 reference{};
        bool hasReference{false};
        std::uint8_t source{kSourceCurrentPose};
    };

    struct SceneActor {
        bool active{false};
        bool nodesResolved{false};
        RE::NiPointer<RE::NiAVObject> root;
        std::array<SceneSlot, kFootBoneCount> slots{};
    };

    struct NodeTarget {
        RE::FormID actorID{};
        std::uint8_t slot{0};
        RE::NiPointer<RE::NiAVObject> node;
        RE::NiMatrix3 reference{};
    };

    struct RuntimeState {
        // Protects scene actor data + the flattened node lookup table used by the NiNode hook.
        std::shared_mutex sceneMutex;
        std::unordered_map<RE::FormID, SceneActor> sceneActors;
        std::unordered_map<const RE::NiAVObject*, NodeTarget> nodeTargets;
        std::atomic<bool> hasNodeTargets{false};

        // Protects the per-actor clean idle pose cache.
        std::shared_mutex cleanMutex;
        std::unordered_map<RE::FormID, CleanPoseEntry> cleanPoses;
    };

    // Heap-allocated and intentionally leaked: the NiPointer members below keep references to engine objects
    // and must not run their destructors after the game engine has already shut down.
    RuntimeState& State() {
        static RuntimeState* instance = new RuntimeState();
        return *instance;
    }

    // Skeleton bind poses, keyed by skeleton model path. Static data, never cleared at runtime.
    std::mutex g_bindPoseMutex;
    using BindPoseArray = std::array<std::optional<RE::NiMatrix3>, kFootBoneCount>;
    std::unordered_map<std::string, BindPoseArray> g_bindPoseCache;

    std::atomic<bool> g_enabled{true};

    bool IsFiniteMatrix(const RE::NiMatrix3& a_matrix) {
        for (const auto& row : a_matrix.entry) {
            for (const float value : row) {
                if (!std::isfinite(value)) {
                    return false;
                }
            }
        }
        return true;
    }

    RE::NiAVObject* FindBone(RE::NiAVObject* a_root, std::size_t a_slot) {
        if (!a_root || a_slot >= kFootBoneCount) {
            return nullptr;
        }
        return a_root->GetObjectByName(RE::BSFixedString(kBoneNames[a_slot]));
    }

    bool IsFootSlot(std::size_t a_slot) { return a_slot < 2; }

    // Foot freezing is only applied to female characters; male actors keep their normal foot animations.
    bool IsFemaleActor(RE::Actor* a_actor) {
        if (!a_actor) {
            return false;
        }
        auto* actorBase = a_actor->GetActorBase();
        return actorBase && actorBase->IsFemale();
    }

    bool IsSlotFrozen(std::size_t a_slot) {
        const std::int32_t mask = Config::GetFreezeBonesMask();
        const std::int32_t bit = IsFootSlot(a_slot) ? Config::kFeet : Config::kToes;
        return (mask & bit) != 0;
    }

    bool IsFreezeTargetAllowed(RE::FormID a_actorID) {
        if (!g_enabled.load(std::memory_order_acquire)) {
            return false;
        }
        if (Config::GetFreezeTarget() == Config::FreezeTarget::kAllSceneActors) {
            return true;
        }
        const auto* player = RE::PlayerCharacter::GetSingleton();
        const RE::FormID playerID = player ? player->GetFormID() : 0x14;
        return a_actorID == playerID;
    }

    // Requires RuntimeState::sceneMutex to be held exclusively.
    void RebuildNodeTargetsLocked(RuntimeState& a_state) {
        a_state.nodeTargets.clear();
        for (const auto& [actorID, actorState] : a_state.sceneActors) {
            if (!actorState.active) {
                continue;
            }
            for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
                const auto& slotState = actorState.slots[slot];
                if (!slotState.node || !slotState.hasReference) {
                    continue;
                }
                NodeTarget target;
                target.actorID = actorID;
                target.slot = static_cast<std::uint8_t>(slot);
                target.node = slotState.node;
                target.reference = slotState.reference;
                a_state.nodeTargets.insert_or_assign(slotState.node.get(), std::move(target));
            }
        }
        a_state.hasNodeTargets.store(!a_state.nodeTargets.empty(), std::memory_order_release);
    }

    // -------------------------------------------------------------------------
    // Clean idle pose cache
    // -------------------------------------------------------------------------
    bool IsCleanStandingPose(RE::Actor* a_actor) {
        if (!a_actor || a_actor->IsDead()) {
            return false;
        }

        const auto* actorState = a_actor->AsActorState();
        if (!actorState) {
            return false;
        }
        if (actorState->IsUnconscious() || actorState->IsSwimming() || actorState->IsFlying() ||
            actorState->IsSitting() || actorState->IsStaggered() || actorState->IsSneaking() ||
            actorState->IsWalking() || actorState->IsRunning()) {
            return false;
        }

        if (a_actor->IsOnMount() || a_actor->IsInMidair() || a_actor->IsInRagdollState() ||
            a_actor->IsInKillMove() || a_actor->IsStaggering() || a_actor->IsInCombat() || a_actor->IsMoving()) {
            return false;
        }

        if (static_cast<bool>(a_actor->GetOccupiedFurniture())) {
            return false;
        }

        return true;
    }

    void SampleCleanPose(RE::Actor* a_actor, float a_delta) {
        if (!a_actor) {
            return;
        }

        auto& state = State();
        const RE::FormID formID = a_actor->GetFormID();
        RE::NiAVObject* root = a_actor->Get3D();
        const float delta = std::clamp(a_delta, 0.0f, 0.1f);

        std::unique_lock lock(state.cleanMutex);
        auto& entry = state.cleanPoses[formID];

        if (entry.root.get() != root) {
            entry.root.reset(root);
            entry.nodesResolved = false;
            for (auto& node : entry.nodes) {
                node.reset();
            }
            entry.valid = {};
            entry.rotations = {};
            entry.hasLastPos = false;
            entry.stillTime = 0.0f;
        }
        if (!root) {
            return;
        }

        if (entry.cooldown > 0.0f) {
            entry.cooldown = std::max(0.0f, entry.cooldown - delta);
            entry.stillTime = 0.0f;
            entry.hasLastPos = false;
            return;
        }

        if (!entry.nodesResolved) {
            for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
                entry.nodes[slot].reset(FindBone(root, slot));
            }
            entry.nodesResolved = true;
        }

        bool anyNode = false;
        for (const auto& node : entry.nodes) {
            anyNode = anyNode || static_cast<bool>(node);
        }
        if (!anyNode || !IsCleanStandingPose(a_actor)) {
            entry.stillTime = 0.0f;
            entry.hasLastPos = false;
            return;
        }

        const RE::NiPoint3 position = a_actor->GetPosition();
        if (entry.hasLastPos && position.GetDistance(entry.lastPos) < kStillDistanceThreshold) {
            entry.stillTime += delta;
        } else {
            entry.stillTime = 0.0f;
        }
        entry.lastPos = position;
        entry.hasLastPos = true;

        if (entry.stillTime < kStillTimeRequired) {
            return;
        }

        // Standing still long enough: snapshot the current (idle) local rotations as a clean reference pose.
        for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
            auto* node = entry.nodes[slot].get();
            if (node && IsFiniteMatrix(node->local.rotate)) {
                entry.rotations[slot] = node->local.rotate;
                entry.valid[slot] = true;
            } else {
                entry.valid[slot] = false;
            }
        }
    }

    struct CleanSnapshot {
        std::array<RE::NiMatrix3, kFootBoneCount> rotations{};
        std::array<bool, kFootBoneCount> valid{};
    };

    CleanSnapshot GetCleanSnapshot(RE::FormID a_formID) {
        auto& state = State();
        CleanSnapshot snapshot;
        std::shared_lock lock(state.cleanMutex);
        if (auto it = state.cleanPoses.find(a_formID); it != state.cleanPoses.end()) {
            snapshot.rotations = it->second.rotations;
            snapshot.valid = it->second.valid;
        }
        return snapshot;
    }

    // -------------------------------------------------------------------------
    // Skeleton bind pose fallback (loaded from the race's default skeleton NIF)
    // -------------------------------------------------------------------------
    BindPoseArray GetBindPose(RE::Actor* a_actor) {
        BindPoseArray result;
        if (!a_actor) {
            return result;
        }

        auto* race = a_actor->GetRace();
        auto* actorBase = a_actor->GetActorBase();
        if (!race || !actorBase) {
            return result;
        }

        auto readModelPath = [race](int a_sex) -> std::string {
            if (a_sex < 0 || a_sex > 1) {
                return {};
            }
            const char* model = race->skeletonModels[a_sex].GetModel();
            return model ? std::string(model) : std::string{};
        };

        const int sex = std::clamp(static_cast<int>(actorBase->GetSex()), 0, 1);
        std::string modelPath = readModelPath(sex);
        if (modelPath.empty()) {
            modelPath = readModelPath(1 - sex);
        }
        if (modelPath.empty()) {
            return result;
        }

        {
            std::lock_guard lock(g_bindPoseMutex);
            if (auto it = g_bindPoseCache.find(modelPath); it != g_bindPoseCache.end()) {
                return it->second;
            }
        }

        // BSModelDB::Demand is a synchronous main-thread call. It is intentionally invoked without holding
        // the scene mutex so model loading can never deadlock against the node hook.
        RE::BSModelDB::DBTraits::ArgsType args{};
        RE::NiPointer<RE::NiNode> modelRoot;
        RE::BSModelDB::Demand(modelPath.c_str(), modelRoot, args);

        std::size_t foundCount = 0;
        if (modelRoot) {
            for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
                auto* bone = FindBone(modelRoot.get(), slot);
                if (bone && IsFiniteMatrix(bone->local.rotate)) {
                    result[slot] = bone->local.rotate;
                    ++foundCount;
                }
            }
            if (foundCount == 0) {
                logger::warn("[OFootBlock] Skeleton '{}' loaded but none of the foot bones were found.", modelPath);
            } else {
                logger::info("[OFootBlock] Cached bind pose from skeleton '{}' ({} bones).", modelPath, foundCount);
            }
        } else {
            logger::warn("[OFootBlock] Unable to load skeleton '{}' for bind pose fallback.", modelPath);
        }

        std::lock_guard lock(g_bindPoseMutex);
        auto [it, inserted] = g_bindPoseCache.emplace(modelPath, result);
        return inserted ? result : it->second;
    }

    // -------------------------------------------------------------------------
    // Scene actor binding / restore
    // -------------------------------------------------------------------------
    void EnsureActorBinding(RE::Actor* a_actor) {
        if (!a_actor) {
            return;
        }
        auto* root = a_actor->Get3D();
        if (!root) {
            return;
        }

        auto& state = State();
        const RE::FormID formID = a_actor->GetFormID();
        std::unique_lock lock(state.sceneMutex);
        auto it = state.sceneActors.find(formID);
        if (it == state.sceneActors.end() || !it->second.active) {
            return;
        }

        SceneActor& actorState = it->second;
        if (actorState.nodesResolved && actorState.root.get() == root) {
            return;
        }

        actorState.root.reset(root);
        actorState.nodesResolved = true;
        for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
            auto* node = FindBone(root, slot);
            actorState.slots[slot].node.reset(node);
            if (node && !actorState.slots[slot].hasReference && IsFiniteMatrix(node->local.rotate)) {
                // No clean/bind pose was available when the scene started; use the pose found now.
                actorState.slots[slot].reference = node->local.rotate;
                actorState.slots[slot].hasReference = true;
                actorState.slots[slot].source = kSourceCurrentPose;
            }
        }
        RebuildNodeTargetsLocked(state);
        logger::info("[OFootBlock] Bound foot bones for actor {:08X} (deferred 3D binding).", formID);
    }

    void ApplySlots(SceneActor& a_actorState) {
        for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
            auto& slotState = a_actorState.slots[slot];
            auto* node = slotState.node.get();
            if (node && slotState.hasReference && IsSlotFrozen(slot)) {
                node->local.rotate = slotState.reference;
            }
        }
    }

    void RestoreSceneActorBones(RE::Actor* a_actor) {
        if (!a_actor) {
            return;
        }
        const RE::FormID formID = a_actor->GetFormID();
        if (!IsFreezeTargetAllowed(formID)) {
            return;
        }
        auto& state = State();
        std::shared_lock lock(state.sceneMutex);
        auto it = state.sceneActors.find(formID);
        if (it == state.sceneActors.end() || !it->second.active) {
            return;
        }
        ApplySlots(it->second);
    }

    void ProcessActorPerFrame(RE::Actor* a_actor, float a_delta) {
        if (!a_actor || !IsFemaleActor(a_actor)) {
            return;
        }

        const RE::FormID formID = a_actor->GetFormID();
        bool active = false;
        {
            auto& state = State();
            std::shared_lock lock(state.sceneMutex);
            auto it = state.sceneActors.find(formID);
            active = it != state.sceneActors.end() && it->second.active;
        }

        if (active) {
            EnsureActorBinding(a_actor);
            RestoreSceneActorBones(a_actor);
        } else {
            SampleCleanPose(a_actor, a_delta);
        }
    }
}  // namespace

namespace Utils::BoneUtils {
    void OnSceneStart(RE::Actor* a_actor) {
        if (!a_actor) {
            return;
        }
        if (!IsFemaleActor(a_actor)) {
            logger::info("[OFootBlock] Skip scene start for male actor {:08X} '{}' (female-only freeze).",
                         a_actor->GetFormID(), a_actor->GetName());
            return;
        }

        auto& state = State();
        const RE::FormID formID = a_actor->GetFormID();
        RE::NiAVObject* root = a_actor->Get3D();

        std::array<RE::NiPointer<RE::NiAVObject>, kFootBoneCount> nodes;
        if (root) {
            for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
                nodes[slot].reset(FindBone(root, slot));
            }
        }

        const CleanSnapshot clean = GetCleanSnapshot(formID);
        std::optional<BindPoseArray> bindPose;

        std::array<RE::NiMatrix3, kFootBoneCount> references{};
        std::array<bool, kFootBoneCount> hasReference{};
        std::array<std::uint8_t, kFootBoneCount> sources{};

        for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
            if (clean.valid[slot]) {
                references[slot] = clean.rotations[slot];
                hasReference[slot] = true;
                sources[slot] = kSourceCleanIdle;
                continue;
            }
            if (!nodes[slot]) {
                continue;
            }
            if (!bindPose.has_value()) {
                bindPose = GetBindPose(a_actor);
            }
            if ((*bindPose)[slot].has_value()) {
                references[slot] = *(*bindPose)[slot];
                hasReference[slot] = true;
                sources[slot] = kSourceBindPose;
            } else if (IsFiniteMatrix(nodes[slot]->local.rotate)) {
                references[slot] = nodes[slot]->local.rotate;
                hasReference[slot] = true;
                sources[slot] = kSourceCurrentPose;
            }
        }

        std::size_t cleanCount = 0;
        std::size_t bindCount = 0;
        std::size_t currentCount = 0;
        for (const std::uint8_t source : sources) {
            if (source == kSourceCleanIdle) {
                ++cleanCount;
            } else if (source == kSourceBindPose) {
                ++bindCount;
            } else {
                ++currentCount;
            }
        }

        {
            std::unique_lock lock(state.sceneMutex);
            SceneActor& actorState = state.sceneActors[formID];
            actorState.active = true;
            actorState.nodesResolved = root != nullptr;
            actorState.root.reset(root);
            for (std::size_t slot = 0; slot < kFootBoneCount; ++slot) {
                actorState.slots[slot].node = nodes[slot];
                actorState.slots[slot].reference = references[slot];
                actorState.slots[slot].hasReference = hasReference[slot];
                actorState.slots[slot].source = sources[slot];
            }
            RebuildNodeTargetsLocked(state);
        }

        logger::info("[OFootBlock] Scene start actor {:08X} '{}': refs clean={} bindPose={} currentPose={} (clean valid {}/{})",
                     formID, a_actor->GetName(), cleanCount, bindCount, currentCount, cleanCount, kFootBoneCount);
    }

    void OnSceneEnd(RE::Actor* a_actor) {
        if (!a_actor || !IsFemaleActor(a_actor)) {
            return;
        }

        auto& state = State();
        const RE::FormID formID = a_actor->GetFormID();
        bool wasActive = false;
        {
            std::unique_lock lock(state.sceneMutex);
            if (auto it = state.sceneActors.find(formID); it != state.sceneActors.end()) {
                state.sceneActors.erase(it);
                RebuildNodeTargetsLocked(state);
                wasActive = true;
            }
        }
        {
            std::unique_lock lock(state.cleanMutex);
            if (auto it = state.cleanPoses.find(formID); it != state.cleanPoses.end()) {
                it->second.stillTime = 0.0f;
                it->second.hasLastPos = false;
                it->second.cooldown = kPostSceneCooldown;
            }
        }
        logger::info("[OFootBlock] Scene end actor {:08X} '{}' (was active: {})", formID, a_actor->GetName(), wasActive);
    }

    void ClearRuntimeState() {
        auto& state = State();
        {
            std::unique_lock lock(state.sceneMutex);
            state.sceneActors.clear();
            state.nodeTargets.clear();
            state.hasNodeTargets.store(false, std::memory_order_release);
        }
        {
            std::unique_lock lock(state.cleanMutex);
            state.cleanPoses.clear();
        }
        logger::info("[OFootBlock] Runtime state cleared.");
    }

    void OnActorUpdate(RE::Actor* a_actor, float a_delta) {
        if (!a_actor) {
            return;
        }
        // The player is processed from PlayerCharacter::UpdateAnimation; avoid sampling it twice.
        if (a_actor == RE::PlayerCharacter::GetSingleton()) {
            return;
        }
        ProcessActorPerFrame(a_actor, a_delta);
    }

    void OnPlayerAnimationUpdate(RE::Actor* a_actor, float a_delta) { ProcessActorPerFrame(a_actor, a_delta); }

    bool ApplyReferenceRotationBeforeUpdate(RE::NiNode* a_node) {
        if (!a_node || !g_enabled.load(std::memory_order_relaxed)) {
            return false;
        }
        auto& state = State();
        if (!state.hasNodeTargets.load(std::memory_order_acquire)) {
            return false;
        }

        std::shared_lock lock(state.sceneMutex);
        const auto it = state.nodeTargets.find(a_node);
        if (it == state.nodeTargets.end()) {
            return false;
        }

        const NodeTarget& target = it->second;
        if (!IsSlotFrozen(target.slot) || !IsFreezeTargetAllowed(target.actorID)) {
            return false;
        }

        a_node->local.rotate = target.reference;
        return true;
    }

    bool ToggleEnabled() {
        const bool enabled = !g_enabled.load(std::memory_order_acquire);
        g_enabled.store(enabled, std::memory_order_release);
        return enabled;
    }

    bool IsEnabled() { return g_enabled.load(std::memory_order_acquire); }

    void SetEnabled(bool a_enabled) { g_enabled.store(a_enabled, std::memory_order_release); }
}  // namespace Utils::BoneUtils
