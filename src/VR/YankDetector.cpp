#include "YankDetector.h"

#include <algorithm>
#include <cmath>

#include "VRSettings.h"

namespace LeashFramework::VR {
    namespace {
        constexpr std::size_t kMaximumSamples = 32;
        constexpr float kDirectionEpsilon = 0.001F;
        constexpr float kCooldown = 0.4F;
        constexpr float kBodyJumpSpeed = 600.0F;  // Above this the game moved the player, they didn't walk.

        // Gesture
        constexpr float kHandSpeedWindow = 0.033F;
        constexpr float kMinimumTravel = 10.5F;
        constexpr float kMinimumAlignment = 0.866F;  // Cosine of the largest angle between hand motion and rope.
        // A tracking jump covers its distance in one frame, so it shows as extreme acceleration. Quoted at 60 fps.
        constexpr float kMaximumAcceleration = 15000.0F;
        constexpr float kReferenceFrameTime = 1.0F / 60.0F;
        constexpr std::size_t kSustainedFrames = 3;
        constexpr float kSustainedAccelerationScale = 3.0F;

        // Impulse
        constexpr float kCollarWindow = 0.05F;
        constexpr float kRopeBias = 0.28F;        // How much of the impulse follows the rope instead of the hand.
        constexpr float kOpposingBodyWeight = 0.35F;
        constexpr float kLeashedWeight = 0.75F;   // How much of the leashed actor's own movement is deducted.
        constexpr float kResponsePivot = 575.0F;  // Closing speed the response curve leaves unchanged.
        constexpr float kResponseCurve = 2.2F;
        constexpr float kMaximumResponse = 2500.0F;
        constexpr float kImpulseScale = 0.43F;
        constexpr float kMinimumImpulse = 46.0F;
        constexpr float kDownLift = 1.15F;
        constexpr float kGetUpBoost = 1.1F;

        VRSettings settings;
    }  // namespace

    VRSettings GetSettings() { return settings; }

    void SetSettings(VRSettings a_settings) {
        const VRSettings defaults;
        a_settings.yankHandSpeed = std::isfinite(a_settings.yankHandSpeed) ? std::clamp(a_settings.yankHandSpeed, 50.0F, 1000.0F) : defaults.yankHandSpeed;
        a_settings.yankStrength = std::isfinite(a_settings.yankStrength) ? std::clamp(a_settings.yankStrength, 0.0F, 3.0F) : defaults.yankStrength;
        settings = a_settings;
    }

    std::optional<Yank> YankDetector::Update(const PerSide<EndSample>& a_ends, float a_deltaTime) {
        _cooldown = std::max(_cooldown - a_deltaTime, 0.0F);
        const Position current{.hand = a_ends.holder.attachment, .body = a_ends.holder.GetRoot(), .collar = a_ends.leashed.attachment};
        const auto previous = std::exchange(_last, current);
        if (!previous) {
            return std::nullopt;
        }

        const auto bodyMotion = current.body - previous->body;
        if (bodyMotion.Length() > kBodyJumpSpeed * a_deltaTime) {
            _samples.clear();
            ResetGesture();
            return std::nullopt;
        }
        _samples.push_front({.handMotion = current.hand - previous->hand - bodyMotion, .collarMotion = current.collar - previous->collar, .deltaTime = a_deltaTime});
        if (_samples.size() > kMaximumSamples) {
            _samples.pop_back();
        }

        if (_cooldown > 0.0F || SumOver(kHandSpeedWindow).GetSpeed() < settings.yankHandSpeed) {
            ResetGesture();
            return std::nullopt;
        }
        _travel += _samples.front().handMotion.Length();
        ++_fastFrames;
        if (_travel < kMinimumTravel) {
            return std::nullopt;
        }
        if (IsPositionJump()) {
            ResetGesture();
            return std::nullopt;
        }

        const auto yank = Evaluate(a_ends, bodyMotion);
        if (yank) {
            ResetGesture();
            _cooldown = kCooldown;
        }
        return yank;
    }

    void YankDetector::Reset() { *this = {}; }

    void YankDetector::ResetGesture() {
        _travel = 0.0F;
        _fastFrames = 0;
    }

    YankDetector::Sample YankDetector::SumOver(float a_window) const {
        Sample sum;
        for (const auto& sample : _samples) {
            sum.handMotion += sample.handMotion;
            sum.collarMotion += sample.collarMotion;
            sum.deltaTime += sample.deltaTime;
            if (sum.deltaTime >= a_window) {
                break;
            }
        }
        return sum;
    }

    bool YankDetector::IsPositionJump() const {
        float elapsed{};
        std::size_t frames{};
        while (frames + 1 < _samples.size() && elapsed < kHandSpeedWindow) {
            elapsed += _samples[frames].deltaTime;
            ++frames;
        }
        if (frames == 0) {
            return false;
        }
        const auto acceleration = (_samples.front().GetSpeed() - _samples[frames].GetSpeed()) / elapsed;
        const auto averageFrameTime = std::max(elapsed / static_cast<float>(frames), 0.001F);
        const auto sustainedScale = _fastFrames >= kSustainedFrames ? kSustainedAccelerationScale : 1.0F;
        return acceleration > kMaximumAcceleration * sustainedScale * kReferenceFrameTime / averageFrameTime;
    }

    std::optional<Yank> YankDetector::Evaluate(const PerSide<EndSample>& a_ends, const RE::NiPoint3& a_bodyMotion) const {
        const auto& latest = _samples.front();
        const auto& leashed = *a_ends.leashed.actor;
        const auto knockState = leashed.AsActorState()->GetKnockState();
        const auto down = leashed.IsInRagdollState() || knockState != RE::KNOCK_STATE_ENUM::kNormal;

        auto rope = a_ends.holder.attachment - a_ends.leashed.attachment;
        auto handDirection = latest.handMotion;
        handDirection.Unitize();

        auto alignmentRope = rope;
        auto alignmentHand = handDirection;
        if (down) {
            // The rope to a collar on the floor is mostly vertical, so judge the pull along the ground
            alignmentRope.z = 0.0F;
            alignmentHand.z = 0.0F;
            alignmentHand.Unitize();
        }
        if (alignmentRope.Unitize() > kDirectionEpsilon && alignmentHand.Dot(alignmentRope) < kMinimumAlignment) {
            return std::nullopt;
        }

        // The body doesn't count towards the gesture, but it does put its weight behind the impulse
        auto direction = latest.handMotion + a_bodyMotion;
        if (direction.Unitize() <= kDirectionEpsilon) {
            direction = handDirection;
        }
        if (rope.Unitize() > kDirectionEpsilon) {
            direction = direction * (1.0F - kRopeBias) + rope * kRopeBias;
            if (direction.Unitize() <= kDirectionEpsilon) {
                direction = rope;
            }
        }

        const auto handSpeed = latest.handMotion.Dot(direction) / latest.deltaTime;
        const auto bodySpeed = a_bodyMotion.Dot(direction) / latest.deltaTime;
        const auto collar = SumOver(kCollarWindow);
        const auto collarSpeed = collar.collarMotion.Dot(direction) / collar.deltaTime;
        const auto closingSpeed = std::max(handSpeed + bodySpeed * (bodySpeed < 0.0F ? kOpposingBodyWeight : 1.0F) - collarSpeed * kLeashedWeight, 0.0F);

        auto speed = std::min(kResponsePivot * std::pow(closingSpeed / kResponsePivot, kResponseCurve), kMaximumResponse) * kImpulseScale * settings.yankStrength;
        if (down && direction.z > 0.0F) {
            direction.z *= kDownLift;
            speed *= direction.Unitize();
        }
        if (knockState == RE::KNOCK_STATE_ENUM::kGetUp) {
            speed *= kGetUpBoost;
        }
        if (speed < kMinimumImpulse) {
            return std::nullopt;
        }
        return Yank{.direction = direction, .speed = speed};
    }
}  // namespace LeashFramework::VR
