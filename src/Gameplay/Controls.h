#ifndef CONTROLS_H
#define CONTROLS_H
#include <iostream>
#include <glm/glm.hpp>

struct GLFWwindow;

class PlayerControls {
public:
    explicit PlayerControls(const glm::vec3& initialPosition);

    void updateControls(GLFWwindow* window, float deltaTime);
    glm::mat4 viewMatrix() const;

    const glm::vec3& position() const { return position_; }
    const glm::vec3& velocity() const { return velocity_; }
    const bool& jumpRequested() const { return jumpRequested_; }
    bool consumeJumpRequest() {
        const bool requested = jumpRequested_;
        jumpRequested_ = false;
        return requested;
    }
    
    float yaw() const { return yaw_; }
    
    void setPosition(const glm::vec3& position) {
        position_ = position;
    }
    
    // bool leftClick(GLFWwindow* window);

private:
    void updateCamera(GLFWwindow* window, float deltaTime);
    void updateMovement(GLFWwindow* window, float deltaTime);
    bool playerJump(GLFWwindow* window);
    // void viewInventory(bool& inventoryOpen);
    glm::vec3 position_;
    glm::vec3 velocity_{0.0f};
    bool jumpRequested_ = false;
    bool spaceWasDown_ = false;
    float yaw_ = 0.0f;
    float cameraAzimuth_;
    float cameraElevation_;
    float cameraRadius_ = 18.0f;
};

#endif // CONTROLS_H
