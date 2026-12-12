#ifndef NONPLAYERENTITIES_H
#define NONPLAYERENTITIES_H
#include <Inventory.h>
#include <Item.h>
#include <Model.h>
#include <glm/glm.hpp>
#include <iostream>
#include <optional>
#include <array>
#include <vector>
#include <unordered_map>
#include <map>
#include <JoltEngine.h>
#include <Jolt/Jolt.h>


class NPC {
    public:
        NPC(
            const glm::vec3& spawnPosition,
            const std::size_t initialCapacity,
            std::string fileName,
            std::vector<Item> startingItems = {}
        );

        const glm::vec3& position() const { return position_; }
        void setPosition(const glm::vec3& position) {
            position_ = position;
        }
        const glm::vec3& velocity() const { return velocity_; }

        const glm::vec3 modelOrigin() const; 
        glm::mat4 modelTransform() const;
        const Model& model() const { return model_; }

        // Playback state is per NPC; clip/keyframe data belongs to its model.
        const AnimationClip* idleAnimation() const;
        double idleAnimationTime() const { return idleAnimationTime_; }
        void updateIdleAnimation(double deltaTime);

        bool isClicked(
            const glm::vec3& rayOrigin,
            const glm::vec3& rayDir,
            float& hitDistance
        );

        JPH::BodyCreationSettings setCrateSettings();

        void cleanup() {
            idleClip_.reset();
            idleAnimationTime_ = 0.0; 
            // inventoryWindow_.cleanup();
            model_.cleanup();
        }
    private:
        glm::vec3 position_;
        glm::vec3 velocity_{0.0f};
        Inventory inventory_;
        Model model_;
        std::optional<std::size_t> idleClip_;
        double idleAnimationTime_ = 0.0;
        const float modelScale = 1.0f;

};

#endif // NONPLAYERENTITIES_H