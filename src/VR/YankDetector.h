#pragma once

#include <deque>
#include <optional>

#include "../Leash/LeashEnd.h"
#include "../PCH.h"

namespace LeashFramework::VR {
    struct Yank {
        RE::NiPoint3 direction;
        float speed{};
    };

    // Recognizes the player jerking a hand-held leash, and how hard
    class YankDetector {
    public:
        [[nodiscard]] std::optional<Yank> Update(const PerSide<EndSample>& a_ends, float a_deltaTime);
        void Reset();

    private:
        struct Sample {
            RE::NiPoint3 handMotion;  // Relative to the body, so walking and riding don't count as hand movement
            RE::NiPoint3 collarMotion;
            float deltaTime{};

            [[nodiscard]] float GetSpeed() const { return handMotion.Length() / deltaTime; }
        };

        struct Position {
            RE::NiPoint3 hand;
            RE::NiPoint3 body;
            RE::NiPoint3 collar;
        };

        [[nodiscard]] Sample SumOver(float a_window) const;
        [[nodiscard]] bool IsPositionJump() const;
        [[nodiscard]] std::optional<Yank> Evaluate(const PerSide<EndSample>& a_ends, const RE::NiPoint3& a_bodyMotion) const;
        void ResetGesture();

        std::deque<Sample> _samples;  // Newest first
        std::optional<Position> _last;
        float _travel{};
        std::size_t _fastFrames{};
        float _cooldown{};
    };
}  // namespace LeashFramework::VR
