#ifndef PLAYER_H
#define PLAYER_H
#include <Controls.h>
#include <Inventory.h>
#include <Item.h>
#include <Model.h>
#include <glm/glm.hpp>
#include <iostream>
#include <array>
#include <vector>
#include <unordered_map>
#include <map>

enum class MovementState {
    Idle,
    Walking,
    Running
};

class Player {
    public:
        explicit Player(
            const glm::vec3& spawnPosition,
            const std::size_t initialCapacity,
            std::string fileName,
            std::vector<Item> startingItems = {}
            // const std::unordered_map<std::string, int>& initialAttributes,
            // const std::unordered_map<std::string, int>& initialSkills,
            // const std::unordered_map<std::string, int>& initialMerits,
            // const std::unordered_map<std::string, int>& iniitalFlaws
        );
        const glm::vec3& position() const { return controls_.position(); }
        const glm::vec3& velocity() const { return controls_.velocity(); }
        const bool& jumpRequested() const { return controls_.jumpRequested(); }
        bool consumeJumpRequest() { return controls_.consumeJumpRequest(); }
        void setPosition(const glm::vec3& position) {
            controls_.setPosition(position);
        }
        std::optional<glm::vec3> updateMoveTarget(std::optional<glm::vec3> newTarget ) { 
            return controls_.updateMoveTarget(newTarget); 
        }
        const glm::vec3 modelOrigin() const; 
        glm::mat4 modelTransform() const;
        const Model& model() const { return model_; }
        bool runRequested() const { return controls_.runRequested(); }
        MovementState movementState() const { return movementState_; }
        // Called after physics with actual velocity, not the requested velocity.
        void updateMovementState(const glm::vec3& actualVelocity, bool runRequested);
        const AnimationClip* currentAnimation() const;
        double animationTime() const { return animationTime_; }
        void updateMovementAnimation(double deltaTime);
        void cleanup() {
            idleClip_.reset(); walkClip_.reset(); runClip_.reset(); currentClip_.reset();
            animationTime_ = 0.0; movementState_ = MovementState::Idle; model_.cleanup();
        }

        void updateControls(GLFWwindow* window, float deltaTime) {
            controls_.updateControls(window, deltaTime);
        }
        glm::mat4 viewMatrix() const { return controls_.viewMatrix();}
        float yaw() const { return controls_.yaw(); }
        // Inventory Methods
        std::size_t slotCount() const { return inventory_.slotCount(); }
        const Inventory& currentInventory() const {return inventory_; }
        Inventory& currentInventory() { return inventory_; }
        bool addItem(const Item& item, std::optional<std::size_t> destinationSlot = std::nullopt) { return inventory_.addItem(item, destinationSlot); }
        bool removeItem(std::size_t index) { return inventory_.removeItem(index); }
        const Item* itemAt(std::size_t index) const { return inventory_.itemAt(index); }
        bool invOpen = false;
        // Equipment Methods
        Equipment& equipment() { return equipment_; }
        const Equipment& equipment() const { return equipment_; }
        // bool leftClick(GLFWwindow* window) {
        //     return controls_.leftClick(window);
        // }
        void cursorPositionCallback(GLFWwindow* window, double xpos, double ypos);
        void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
        glm::vec3 GetRayFromMouse(double mouseX, double mouseY, int screenWidth, int screenHeight, 
                          const glm::mat4& view, const glm::mat4& projection);

    private:
        // glm::vec3 position_;
        PlayerControls controls_;
        Inventory inventory_;
        Model model_;
        MovementState movementState_ = MovementState::Idle;
        std::optional<std::size_t> idleClip_;
        std::optional<std::size_t> walkClip_;
        std::optional<std::size_t> runClip_;
        std::optional<std::size_t> currentClip_;
        double animationTime_ = 0.0;
        Equipment equipment_;
        const float modelScale = 1.0f;
        // std::unordered_map<std::string, int> attributes_;
        // std::unordered_map<std::string, int> skills_;
        // std::unordered_map<std::string, int> merits_;
        // std::unordered_map<std::string, int> flaws_;
};

#endif