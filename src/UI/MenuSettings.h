#pragma once

#include <array>
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include <vector>

#include "../PCH.h"
#include "../Animation/PullPoseController.h"
#include "../Hooks/FrameHook.h"
#include "../Leash/LeashTeleportController.h"
#include "../Leash/PullController.h"
#include "../Movement/LeashMovementConstraint.h"
#include "../Physics/SimulationSettings.h"
#include "../Recovery/ForcedRecoveryController.h"
#include "../VR/VRSettings.h"

template <>
struct glz::meta<RE::NiPoint3> {
    using T = RE::NiPoint3;
    static constexpr auto value = glz::object(&T::x, &T::y, &T::z);
};

namespace LeashFramework::UI {
    struct ArmorEntry {
        char modName[128];
        char formID[64];

        struct glaze {
            using T = ArmorEntry;
            static constexpr auto value = glz::object(&T::modName, &T::formID);
        };
    };

    struct TestLeashPreset {
        std::string name;
        bool holderOwnsLeash{};
        bool standaloneRope{};
        int anchorType{};
        std::string attachmentBone;
        RE::NiPoint3 attachmentOffset{};
        int closedHand{};
        std::string ropeModelPath;
        std::string leashedAttachmentBone;
        RE::NiPoint3 leashedAttachmentOffset{};
        std::string parentBone;
        std::string leashBoneMatch;
        float minLength{};
        float maxLength{};
        bool persistent{};
        int follower{};
    };

    struct DebugSettings {
        char parentBone[128]{"Leash1_0"};
        char leashBoneMatch[128]{"Leash1_1"};
        float minLength{100.0F};
        float maxLength{150.0F};
        RE::NiPoint3 attachmentOffset{};
        bool holderOwnsLeash{};
        bool standaloneRope{true};
        char ropeModelPath[260]{"Leash/neck_chain.nif"};
        char leashedAttachmentBone[128]{"NPC Neck [Neck]"};
        RE::NiPoint3 leashedAttachmentOffset{0.0F, 7.5F, 0.6F};
        int closedHand{};
        bool persistent{true};
        int follower{};
        bool enablePullDiagnostics{};
        std::array<ArmorEntry, 5> armorEntries{ArmorEntry{"Leash.esm", "800 #Body Rope"}, ArmorEntry{"Leash.esm", "804 #Neck Rope"}, ArmorEntry{"Leash.esm", "806 #Neck Chain"},
            ArmorEntry{"Leash.esm", "32ce #Magic Rope"}, ArmorEntry{"Leash.esm", "d69 #Leasher-held shield Leash"}};
        std::vector<TestLeashPreset> testLeashPresets{TestLeashPreset{.name = "Standalone Neck-leash longish",
            .standaloneRope = true,
            .ropeModelPath = "Leash/neck_chain.nif",
            .leashedAttachmentBone = "NPC Neck [Neck]",
            .leashedAttachmentOffset = {0.0F, 7.5F, 0.6F},
            .parentBone = "Leash1_0",
            .leashBoneMatch = "Leash1_1",
            .minLength = 150.0F,
            .maxLength = 200.0F,
            .persistent = true},
            TestLeashPreset{.name = "Medium World Chain",
                .standaloneRope = true,
                .ropeModelPath = "Leash/world_chain.nif",
                .leashedAttachmentBone = "NPC Neck [Neck]",
                .leashedAttachmentOffset = {0.0F, 5.5F, 0.6F},
                .leashBoneMatch = "Leash1_",
                .minLength = 100.0F,
                .maxLength = 150.0F,
                .persistent = true}};

        struct glaze {
            using T = DebugSettings;
            static constexpr auto value = glz::object(
                &T::parentBone, &T::leashBoneMatch, &T::minLength, &T::maxLength, &T::attachmentOffset, &T::holderOwnsLeash, &T::standaloneRope, &T::ropeModelPath,
                &T::leashedAttachmentBone, &T::leashedAttachmentOffset, &T::closedHand, &T::persistent, &T::follower, &T::enablePullDiagnostics, &T::armorEntries,
                &T::testLeashPresets);
        };
    };

    struct ModMenuSettings {
        Hooks::FrameHookSettings frameHook;
        Physics::SimulationSettings simulation;
        Animation::PullPoseSettings pullPose;
        LocomotionSettings locomotion;
        Movement::HolderMovementSettings holderMovement;
        Recovery::ForcedRecoverySettings recovery;
        LeashTeleportSettings teleport;
        std::optional<VR::VRSettings> vr;  // Only set in VR, so it never shows up in flat-screen menus or files
        DebugSettings debug;
    };
}
