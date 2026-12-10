#include <NonPlayerEntities.h>
#include <glm/gtc/matrix_transform.hpp>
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

NPC::NPC(
    const glm::vec3& spawnPosition,
    const std::size_t initialCapacity,
    std::string fileName,
    std::vector<Item> startingItems
)
: position_(spawnPosition),
    inventory_(initialCapacity) {
    for (const Item& item : startingItems) {
        if (!inventory_.addItem(item)) {
            throw std::runtime_error(
                "Could not add starting item: " + item.name
            );
        } 
    }
    if (!model_.load(fileName)) {
        std::cerr << model_.error() << '\n';
        model_.cleanup();
        throw std::runtime_error(
            "Could not load model: " + fileName
        );
    }
}

const glm::vec3 NPC::modelOrigin() const {
    const glm::vec3 modelCenter = (model_.minimum() + model_.maximum()) * 0.5f;
    const glm::vec3 modelOrigin(modelCenter.x, modelCenter.y, model_.minimum().z);
    return modelOrigin;
}

glm::mat4 NPC::modelTransform() const {
    glm::mat4 modelTransform = glm::translate(
            glm::mat4(1.0f), 
            position_
        );
        modelTransform = glm::scale(
            modelTransform, 
            glm::vec3(modelScale)
        );
        
        return modelTransform = glm::translate(modelTransform, -modelOrigin());
}

bool NPC::isClicked(
    const glm::vec3& rayOrigin, const glm::vec3& rayDir, float& hitDistance) {
    return model_.isClicked(rayOrigin, rayDir, modelTransform(), hitDistance);
}

JPH::BodyCreationSettings NPC::setCrateSettings() {
    const AABB bounds = model_.getWorldAABB(
        model_.modelBounds(),
        modelTransform()
    );
    const glm::vec3 center = bounds.getCenter();
    const glm::vec3 halfExtents = bounds.getExtents();
    JPH::BodyCreationSettings settings(
        new JPH::BoxShape(JPH::Vec3(
            halfExtents.x, halfExtents.y, halfExtents.z
        )),
        JPH::RVec3(center.x, center.y, center.z),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::NON_MOVING
    );
    return settings;
}