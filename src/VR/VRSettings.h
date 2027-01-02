#pragma once

namespace LeashFramework::VR {
    struct VRSettings {
        bool limitPlayerMovement{true};
        bool enableYank{true};
        float yankHandSpeed{210.0F};
        float yankStrength{1.0F};
    };

    [[nodiscard]] VRSettings GetSettings();
    void SetSettings(VRSettings a_settings);
}  // namespace LeashFramework::VR
