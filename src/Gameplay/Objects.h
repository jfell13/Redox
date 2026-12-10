#ifndef OBJECTS_H
#define OBJECTS_H
#include <Inventory.h>
#include <InventoryWindow.h>
#include <Item.h>
#include <Model.h>
#include <optional>
#include <glm/glm.hpp>
#include <iostream>
#include <array>
#include <vector>
#include <unordered_map>
#include <map>
#include <JoltEngine.h>
#include <Jolt/Jolt.h>


class Container {
    public:
        explicit Container(
            const glm::vec3& spawnPosition,
            const std::size_t initialCapacity,
            std::string fileName,
            std::vector<Item> startingItems = {}
        );
        std::size_t slotCount() const { return inventory_.slotCount(); }
        const Inventory& currentInventory() const {return inventory_; }
        Inventory& currentInventory() { return inventory_; }
        bool addItem(const Item& item,std::optional<std::size_t> destinationSlot = std::nullopt ) { return inventory_.addItem(item, destinationSlot); }
        bool removeItem(std::size_t index) { return inventory_.removeItem(index); }
        const Item* itemAt(std::size_t index) const { return inventory_.itemAt(index); }
        bool moveItem(std::size_t fromIndex, std::size_t toIndex) { return inventory_.moveItem(fromIndex, toIndex); }
        std::optional<InventoryMoveRequest> showInventory(const std::string& title) {
            return inventoryWindow_.window(inventory_, title, &invOpen);
        }

        const glm::vec3 modelOrigin() const; 
        glm::mat4 modelTransform() const;
        const Model& model() const { return model_; }
        void cleanup() { 
            inventoryWindow_.cleanup();
            model_.cleanup();
        }

        bool isClicked(
            const glm::vec3& rayOrigin,
            const glm::vec3& rayDir,
            float& hitDistance
        );
        const glm::vec3& position() const { return position_; }
        bool invOpen = false;

        JPH::BodyCreationSettings setCrateSettings();
    private:
        glm::vec3 position_;
        Inventory inventory_;
        Model model_;
        InventoryWindow inventoryWindow_;
        const float modelScale = 1.0f;//0.05f;

};

class Wall {
    public:
        explicit Wall(
            const glm::vec3& spawnPosition,
            std::string fileName
        );
        const glm::vec3 modelOrigin() const; 
        glm::mat4 modelTransform() const;
        const Model& model() const { return model_; }
        void cleanup() { return model_.cleanup(); }
        const glm::vec3& position() const { return position_; }
        JPH::BodyCreationSettings setWallSettings();
    private:
        [[maybe_unused]] glm::vec3 dimensions_; // Reserved for wall dimensions.
        glm::vec3 position_;
        Model model_;
        const float modelScale = 1.0f;
};

class Terrain {
    public:
        bool generatePit(
            int edgeVerticesLength,
            glm::vec3 centerPosition,
            float pitDepth
        );
        
        bool loadTerrain(std::string filename, const glm::vec3& position);
        const std::vector<glm::vec3>& vertices() const { return vertices_;}
        const std::vector<unsigned int>& indices() const { return indices_;}
        const std::vector<MaterialRange>& materials() const { return model_.materials(); }
        const std::vector<glm::vec2>& uvs() const { return model_.uvs(); }
        float maxZ() const ;
        void cleanup() { model_.cleanup(); }
        JPH::BodyCreationSettings setTerrainSettings();

        std::optional<glm::vec3> rayHit(const glm::vec3& rayOrigin, const glm::vec3& rayDir) const;

    private:
        const float terrainLength_ = 20.0f;
        std::vector<glm::vec3> vertices_;
        std::vector<unsigned int> indices_;
        Model model_;
};

#endif