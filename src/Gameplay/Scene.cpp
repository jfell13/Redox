#include <cmath>
#include <Collisions.h>
#include <InventoryWindow.h>
#include <Item.h>
#include <ItemCatalog.h>
#include <JoltEngine.h>
#include <Objects.h>
#include <Player.h>
#include <Renderer.h>
#include <Scene.h>
#include <algorithm>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Character/CharacterBase.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <vector>
#include <string>
#include <iostream>
#include <format>
#include <glm/glm.hpp>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <imgui_internal.h>

std::pair<int ,int> windowSize(GLFWwindow* window) {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    return {width, height};
}

void Scene::setStartingItems(std::vector<Item> startingItems) {
    startingItems_ = startingItems;
}

void Scene::loadCatalog(std::string fileName) {
    catalog_.load(fileName);
}

bool Scene::initializeContainers(
    int containerPop, 
    std::string fileName,
    const Terrain& terrain
) {
    if (containerPop < 0) {
        return false;
    }

    const auto targetPopulation = static_cast<std::size_t>(containerPop);
    if (containers_.size() >= targetPopulation) {
        return true;
    }

    constexpr std::size_t inventoryCapacity = 12;
    constexpr int maxConsecutiveFailures = 5;
    const std::size_t maxStartingItems =
        std::min(startingItems_.size(), inventoryCapacity);

    std::uniform_real_distribution<float> distLengthX(0.0f, sceneSize_.x);
    std::uniform_real_distribution<float> distLengthY(0.0f, sceneSize_.y);
    // For an empty source list, this distribution is valid but never sampled.
    std::uniform_int_distribution<std::size_t> itemCount(
        1, std::max(std::size_t{1}, maxStartingItems));
    std::random_device rd;
    std::mt19937 gen(rd());
    int consecutiveFailures = 0;
    glm::vec3 rayDir{0.0f,0.0f,-1.0f};
    const float maxHeight = terrain.maxZ() + 1.0f;

    while (containers_.size() < targetPopulation &&
           consecutiveFailures < maxConsecutiveFailures) {
        // glm::vec3 containerPosition{0.0f, 0.0f, 0.0f};
        // if (containers_.size() == 0) {
        //     containerPosition = {
        //         sceneSize_.x / 2 , 
        //         sceneSize_.y / 2 , 
        //         5.0f
        //     };
        // } else {
        //     containerPosition = {
        //         distLengthX(gen),
        //         distLengthY(gen),
        //         0.0f
        //     };
        // }
        glm::vec3 initOrigin = {
                distLengthX(gen),
                distLengthY(gen),
                maxHeight
        };
        std::optional<glm::vec3> containerPosition = terrain.rayHit(initOrigin, rayDir);

        if (!containerPosition) {
            ++consecutiveFailures;
            continue;
        } else {
            const bool overlaps = std::any_of(
                containers_.begin(), containers_.end(),
                [&containerPosition](const auto& container) {
                    return glm::distance(
                        *containerPosition, container->position()) < 10.0f;
            });

            if (overlaps) {
                ++consecutiveFailures;
                continue;
            }
        }

        std::vector<Item> contents = startingItems_;
        if (!contents.empty()) {
            std::shuffle(contents.begin(), contents.end(), gen);
            contents.resize(itemCount(gen));
        }
        
        containers_.push_back(std::make_unique<Container>(
            *containerPosition, inventoryCapacity, fileName, contents));
        consecutiveFailures = 0;
    }

    return containers_.size() >= targetPopulation;
}

void Scene::beginFrame(Renderer& renderer, const Player& player, int width, int height) {
    const glm::mat4 view = player.viewMatrix();
    const glm::mat4 projection = glm::perspective(
        glm::radians(45.0f), 
        static_cast<float>(width) / height, 
        0.1f, 
        100.0f);
    renderer.beginFrame(view, projection);
}

void Scene::draw(Renderer& renderer, const Player& player) {
    // renderer.drawXYPlane(glm::vec2(sceneSize_.x, sceneSize_.y));
    const glm::vec3 particleColor(1.0f, 0.5f, 0.2f);
    for (const auto& chest : containers_) {
        renderer.drawModel(
            chest->model(), 
            chest->modelTransform(), 
            particleColor
        );
    }
    for (const auto& npc_physics : npcCharacters_) {
        NPC& npc = *npc_physics.npc;
        renderer.drawModel(
            npc.model(), 
            npc.modelTransform(), 
            particleColor
        );
    }
    renderer.drawModel(
        player.model(), 
        player.modelTransform(), 
        particleColor
    );
}

bool Scene::objectHit(glm::vec3 rayOrigin, glm::vec3 rayDirection) {
    Container* nearestContainer = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < containers_.size(); ++index) {
        Container& chest = *containers_[index];
        float candidateDistance = 0.0f;
        if (chest.isClicked(rayOrigin, rayDirection, candidateDistance)) {
            if (candidateDistance < nearestDistance) {
                nearestDistance = candidateDistance;
                nearestContainer = &chest;
            }
            // return true;
        }
    }
    if (nearestContainer) {
        nearestContainer->invOpen = true;
        return true;
    }
    return false;
}

void Scene::updateHover(const glm::vec3& rayOrigin, const glm::vec3& rayDirection,
                        const Terrain& terrain, bool enabled) {
    hoveredContainer_ = nullptr;
    if (!enabled) return;

    float nearestDistance = std::numeric_limits<float>::max();
    for (const auto& chest : containers_) {
        float distance = 0.0f;
        if (chest->isClicked(rayOrigin, rayDirection, distance) && distance < nearestDistance) {
            nearestDistance = distance;
            hoveredContainer_ = chest.get();
        }
    }
    // Match the existing normalized camera ray; terrain can hide a container.
    // Avoid the terrain's triangle scan altogether when no container was hit.
    if (hoveredContainer_) {
        if (const auto hit = terrain.rayHit(rayOrigin, rayDirection)) {
            if (glm::length(*hit - rayOrigin) + 0.001f < nearestDistance)
                hoveredContainer_ = nullptr;
        }
    }
}

void Scene::drawHover(Renderer& renderer) const {
    if (hoveredContainer_)
        renderer.drawHoverGlow(hoveredContainer_->model(), hoveredContainer_->modelTransform());
}

void Scene::containerWindow(Player& player) {
    for (std::size_t index = 0; index < containers_.size(); ++index) {
        Container& chest = *containers_[index];

        const auto moveRequest = chest.showInventory(
            "Chest #" + std::to_string(index) + " Inventory"
        );

        if (moveRequest) {
            processInventoryMove(player, *moveRequest);
        }
    }
}

bool Scene::processInventoryMove(
    Player& player,
    const InventoryMoveRequest& request
) {
    // Resolve identities through live owners before dereferencing request pointers.
    const auto resolveInventory = [&](const Inventory* identity) -> Inventory* {
        if (!identity) return nullptr;
        if (identity == &player.currentInventory())
            return &player.currentInventory();

        Equipment& equipment = player.equipment();

        Inventory* equipmentInventories[] = {
            &equipment.Head,
            &equipment.Torso,
            &equipment.LeftHand,
            &equipment.RightHand,
            &equipment.Legs,
            &equipment.Feet
        };

        for (Inventory* inventory : equipmentInventories) {
            if (identity == inventory) {
                return inventory;
            }
        }
        for (const auto& chest : containers_) {
            if (identity == &chest->currentInventory())
                return &chest->currentInventory();
        }
        return nullptr;
    };

    Inventory* source = resolveInventory(request.sourceInventory);
    Inventory* destination = resolveInventory(request.destinationInventory);
    if (!source || !destination ||
        request.sourceSlot >= source->slotCount() ||
        request.destinationSlot >= destination->slotCount()) {
        return false;
    }

    if (source == destination) {
        return source->moveItem(request.sourceSlot, request.destinationSlot);
    }

    const Item* item = source->itemAt(request.sourceSlot);
    if (!item) return false;

    // Transfer the whole stack; a rejected insertion leaves the source intact.
    const Item transferredItem = *item;
    if (!destination->addItem(transferredItem, request.destinationSlot))
        return false;

    return source->removeItem(request.sourceSlot);
}

bool Scene::collisionDetection(Player& player) {
    const AABB& playerAABB = player.model().getWorldAABB(
        player.model().modelBounds(),
        player.modelTransform()
    );
    for (const auto& chest : containers_) {
        const AABB modelAABB = chest->model().getWorldAABB(
            chest->model().modelBounds(),
            chest->modelTransform()
        );
        bool collision = checkOverlap(playerAABB, modelAABB);
        if (collision) {
            return true;
        }
    }
    return false;
}

void Scene::resolveCollision(Player& player, glm::vec3 previousPosition) {
    glm::vec3 movement = player.position() - previousPosition;
    glm::vec3 accepted = previousPosition;
    // X-axis 
    glm::vec3 xCandidate = accepted + glm::vec3(movement.x, 0.0f, 0.0f);
    player.setPosition(xCandidate);
    if (!collisionDetection(player)) {
        accepted = xCandidate;
    }
    // Y-axis
    glm::vec3 yCandidate = accepted + glm::vec3(0.0f, movement.y, 0.0f);
    player.setPosition(yCandidate);
    if (!collisionDetection(player)) {
        accepted = yCandidate;
    }
    // Z-axis
    glm::vec3 zCandidate = accepted + glm::vec3(0.0f, 0.0f, movement.z);
    player.setPosition(zCandidate);
    if (!collisionDetection(player)) {
        accepted = zCandidate;
    }
    // set collision adjusted position
    player.setPosition(accepted);
}

void Scene::initContainerBodies(JPH::BodyInterface& bodies) {
    for (const auto& chest : containers_) {
        const auto settings = chest->setCrateSettings();
        const JPH::BodyID id = bodies.CreateAndAddBody(
            settings, JPH::EActivation::DontActivate
        );

        if (id.IsInvalid()) {
            throw std::runtime_error("Could not create container body");
        }

        containerBodies_.push_back(id);
    }
}

void Scene::initFloorBody(JPH::BodyInterface& bodies) {
    const JPH::BodyCreationSettings settings(
        new JPH::BoxShape(JPH::Vec3(
            sceneSize_.x * 0.5f, sceneSize_.y * 0.5f, 0.5f
        )),
        JPH::RVec3(
            sceneSize_.x * 0.5f, sceneSize_.y * 0.5f, -0.5
        ),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::NON_MOVING
    );

    floorBodyID_ = bodies.CreateAndAddBody(
        settings, JPH::EActivation::DontActivate
    );
}

void Scene::initNPCBody(
            NPC& npc, 
            PhysicsSystem& physics_system
) {
    constexpr float radius = 0.3f;
    constexpr float cylinderHalfHeight = 0.2f;
    const glm::vec3& feet = npc.position();

    JPH::CharacterVirtualSettings settings;
    settings.mShape =
        new JPH::CapsuleShape(cylinderHalfHeight, radius);
    settings.mUp = JPH::Vec3::sAxisZ();

    JPH::Ref<JPH::CharacterVirtual> character = 
        new JPH::CharacterVirtual(
            &settings,
            JPH::RVec3(
                feet.x, 
                feet.y,
                feet.z + cylinderHalfHeight + radius
            ),
            JPH::Quat::sRotation(
                JPH::Vec3::sAxisX(), glm::radians(90.0f)
            ),
            &physics_system
        );
    // Set up character vs character collision for the NPC
    character->SetCharacterVsCharacterCollision(
        &characterCollisions_
    );
    characterCollisions_.Add(character);
    // Store the NPC and its character in the npcCharacters_ vector
    npcCharacters_.push_back({&npc, character});
}

void Scene::npcCharacterUpdate(
    NPCPhysics& npc_physics, float deltaTime, 
    JPH::PhysicsSystem& physics_system, JPH::TempAllocator& temp_allocator
) {
    NPC& npc = *npc_physics.npc;
    npc.updateIdleAnimation(deltaTime);
    JPH::CharacterVirtual* character = npc_physics.character;
    const glm::vec3& requested = npc.velocity();
    float verticalSpeed = character->GetLinearVelocity().GetZ();
    character->UpdateGroundVelocity();

    const float groundVerticalSpeed =
        character->GetGroundVelocity().GetZ();
    
    if (character->GetGroundState() == GroundState::OnGround &&
        verticalSpeed <= groundVerticalSpeed) {
        verticalSpeed = groundVerticalSpeed;
    }

    JPH::Vec3 velocity(requested.x, requested.y, verticalSpeed);
    velocity += physics_system.GetGravity() * deltaTime;
    character->SetLinearVelocity(velocity);
    character->Update(
        deltaTime, 
        physics_system.GetGravity(),
        physics_system.GetDefaultBroadPhaseLayerFilter(Layers::MOVING), 
        physics_system.GetDefaultLayerFilter(Layers::MOVING), 
        {},
        {},
        temp_allocator
    );
    const JPH::RVec3 position = character->GetPosition();
    constexpr float radius = 0.3f;
    constexpr float cylinderHalfHeight = 0.2f;
    npc.setPosition(
        glm::vec3(
            static_cast<float>(position.GetX()),
            static_cast<float>(position.GetY()),
            static_cast<float>(position.GetZ()) - (cylinderHalfHeight + radius)
        )
    );
}

void Scene::initPlayerBody(Player& player, PhysicsSystem& physics_system) {
    constexpr float radius = 0.3f;
    constexpr float cylinderHalfHeight = 0.6f;
    const glm::vec3& feet = player.position();

    JPH::CharacterVirtualSettings settings;
    settings.mShape =
        new JPH::CapsuleShape(cylinderHalfHeight, radius);
    settings.mUp = JPH::Vec3::sAxisZ();

    playerCharacter_ = new JPH::CharacterVirtual(
        &settings,
        JPH::RVec3(
            feet.x, feet.y,
            feet.z + cylinderHalfHeight + radius
        ),
        JPH::Quat::sRotation(
            JPH::Vec3::sAxisX(), glm::radians(90.0f)
        ),
        &physics_system
    );
    // Set up character vs character collision for the player
    playerCharacter_->SetCharacterVsCharacterCollision(
        &characterCollisions_
    );
    characterCollisions_.Add(playerCharacter_);
}

void Scene::playerCharacterUpdate(
    Player& player, float deltaTime, 
    JPH::PhysicsSystem& physics_system, JPH::TempAllocator& temp_allocator
) {
    if (!playerCharacter_ || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    const JPH::RVec3 previousPosition = playerCharacter_->GetPosition();
    const glm::vec3& requested = player.velocity();
    float verticalSpeed = playerCharacter_->GetLinearVelocity().GetZ();
    playerCharacter_->UpdateGroundVelocity();

    const float groundVerticalSpeed =
        playerCharacter_->GetGroundVelocity().GetZ();
    
    if (playerCharacter_->GetGroundState() == GroundState::OnGround &&
        verticalSpeed <= groundVerticalSpeed) {
        verticalSpeed = groundVerticalSpeed;
    }
    const bool jumpRequested = player.consumeJumpRequest();
    if (jumpRequested && 
        playerCharacter_->GetGroundState() == GroundState::OnGround &&
        verticalSpeed <= groundVerticalSpeed
    ) {
        verticalSpeed = groundVerticalSpeed + 5.0f;
    }
    JPH::Vec3 velocity(requested.x, requested.y, verticalSpeed);
    velocity += physics_system.GetGravity() * deltaTime;
    playerCharacter_->SetLinearVelocity(velocity);
    playerCharacter_->Update(
        deltaTime, 
        physics_system.GetGravity(),
        physics_system.GetDefaultBroadPhaseLayerFilter(Layers::MOVING), 
        physics_system.GetDefaultLayerFilter(Layers::MOVING), 
        {},
        {},
        temp_allocator
    );
    const JPH::RVec3 position = playerCharacter_->GetPosition();
    constexpr float radius = 0.3f;
    constexpr float cylinderHalfHeight = 0.6f;
    player.setPosition(
        glm::vec3(
            static_cast<float>(position.GetX()),
            static_cast<float>(position.GetY()),
            static_cast<float>(position.GetZ()) - (cylinderHalfHeight + radius)
        )
    );
    const JPH::RVec3 displacement = position - previousPosition;
    player.updateMovementState(glm::vec3(
        static_cast<float>(displacement.GetX() / deltaTime),
        static_cast<float>(displacement.GetY() / deltaTime),
        0.0f), player.runRequested());
    player.updateMovementAnimation(deltaTime);

}

void Scene::cleanupPhysics(JPH::BodyInterface& bodies) {
    if (playerCharacter_) {
        characterCollisions_.Remove(playerCharacter_);
        playerCharacter_->SetCharacterVsCharacterCollision(nullptr);
    }
    playerCharacter_ = nullptr;

    for (auto& entry : npcCharacters_) {
        characterCollisions_.Remove(entry.character);
        entry.character->SetCharacterVsCharacterCollision(nullptr);
    }
    npcCharacters_.clear();
    
    for (const JPH::BodyID& id : containerBodies_) {
        bodies.RemoveBody(id);
        bodies.DestroyBody(id);
    }
    containerBodies_.clear();

    if (!floorBodyID_.IsInvalid()) {
        bodies.RemoveBody(floorBodyID_);
        bodies.DestroyBody(floorBodyID_);
        floorBodyID_ = JPH::BodyID();
    }
}

void Scene::sceneCleanup() {
    hoveredContainer_ = nullptr;
    for (auto& chest : containers_) {
        chest->cleanup();
    }
}

// std::optional<glm::vec3>  Scene::intersectMollerTrumbore(
//     const Ray& ray, 
//     const Triangle& tri, 
//     bool backface_culling = false
// ) {
//     constexpr double EPSILON = 1e-8;

//     const Vec3 edge1 = tri.v1 - tri.v0;
//     const Vec3 edge2 = tri.v2 - tri.v0;

//     // Begin calculating determinant - also used to calculate u parameter
//     const Vec3 pvec = cross(ray.direction, edge2);
//     const double det = dot(edge1, pvec);

//     if (backface_culling) {
//         // If det is negative, the triangle is back-facing
//         if (det < EPSILON) return std::nullopt;
//     } else {
//         // If det is near zero, the ray lies in the plane of the triangle
//         if (std::abs(det) < EPSILON) return std::nullopt;
//     }

//     const double inv_det = 1.0 / det;

//     // Calculate distance from v0 to ray origin
//     const Vec3 tvec = ray.origin - tri.v0;

//     // Calculate u parameter and test bounds
//     const double u = dot(tvec, pvec) * inv_det;
//     if (u < 0.0 || u > 1.0) return std::nullopt;

//     // Prepare to test v parameter
//     const Vec3 qvec = cross(tvec, edge1);

//     // Calculate v parameter and test bounds
//     const double v = dot(ray.direction, qvec) * inv_det;
//     if (v < 0.0 || u + v > 1.0) return std::nullopt;

//     // Calculate t, ray intersects triangle
//     const double t = dot(edge2, qvec) * inv_det;

//     // Ensure intersection is in front of the ray origin
//     if (t > EPSILON) {
//         Vec3 hit_point = ray.origin + (ray.direction * t);
//         return HitResult{t, u, v, hit_point};
//     }

//     return std::nullopt;
// }