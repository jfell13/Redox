#ifndef SCENE_H
#define SCENE_H
#include <array>
#include <memory>
#include <random>
#include <vector>
#include <glm/glm.hpp>
#include <GLFW/glfw3.h>
#include <Inventory.h>
#include <ItemCatalog.h>
#include <Objects.h>
#include <Player.h>
#include <NonPlayerEntities.h>
#include <Renderer.h>
#include <JoltEngine.h>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>

using GroundState = JPH::CharacterBase::EGroundState;

struct NPCPhysics {
    NPC* npc;
    JPH::Ref<JPH::CharacterVirtual> character;
};

class Scene {
    public:
        void setStartingItems(std::vector<Item> startingItems);
        void loadCatalog(std::string fileName);
        bool initializeContainers(int containerPop, std::string fileName, const Terrain& terrain);
        const std::vector<std::unique_ptr<Container>>& getContainers() const { return containers_; }
        const glm::vec3& sceneSize() const { return sceneSize_; }
        std::vector<NPCPhysics>& getNPCs() { return npcCharacters_; }
        
        const std::unordered_map<std::string, GLuint>& icons() const { return iconTextures_; }
        void beginFrame(Renderer& renderer, const Player& player, int width, int height);
        void draw(Renderer& renderer, const Player& player);
        bool objectHit(glm::vec3 rayOrigin, glm::vec3 rayDirection);
        
        void updateHover(const glm::vec3& rayOrigin, const glm::vec3& rayDirection,
                         const Terrain& terrain, bool enabled);
        void drawHover(Renderer& renderer) const;
        
        void containerWindow(Player& player);
        bool processInventoryMove(
            Player& player,
            const InventoryMoveRequest& request
        );

        bool collisionDetection(Player& player);
        void resolveCollision(Player& player, glm::vec3 previousPosition);
        void initContainerBodies(JPH::BodyInterface& bodies);
        void initFloorBody(JPH::BodyInterface& bodies);
        void initNPCBody(
            NPC& npc, 
            PhysicsSystem& physics_system
        );
        void initPlayerBody(Player& player, PhysicsSystem& physics_system);
        void playerCharacterUpdate(
            Player& player, float deltaTime,
            JPH::PhysicsSystem& physics_system, JPH::TempAllocator& temp_allocator
        );
        void npcCharacterUpdate(
            NPCPhysics& npc_physics, float deltaTime,
            JPH::PhysicsSystem& physics_system, JPH::TempAllocator& temp_allocator
        );
        void cleanupPhysics(JPH::BodyInterface& bodies);
        // std::optional<glm::vec3> intersectMollerTrumbore(
        //     const glm::vec3& rayOrigin, 
        //     const glm::vec3& rayDir, 
        //     bool backface_culling = false,

        // );
        void sceneCleanup();
    private:
        Container* hoveredContainer_ = nullptr; // Non-owning; cleared before cleanup.
        const glm::vec3 sceneSize_ = glm::vec3(100.0f, 100.0f, 50.0f);
        std::vector<Item> startingItems_;
        ItemCatalog catalog_;
        std::unordered_map<std::string, GLuint> iconTextures_;
        JPH::CharacterVsCharacterCollisionSimple characterCollisions_;
        std::vector<std::unique_ptr<Container>> containers_;
        std::vector<JPH::BodyID> containerBodies_;
        JPH::BodyID floorBodyID_;
        std::vector<NPCPhysics> npcCharacters_;
        JPH::Ref<JPH::CharacterVirtual> playerCharacter_;
};




#endif