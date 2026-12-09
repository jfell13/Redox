#include <Objects.h>
#include <Inventory.h>
#include <Item.h>
#include <Model.h>
#include <Collisions.h>
#include <optional>
#include <glm/glm.hpp>
#include <iostream>
#include <array>
#include <vector>
#include <limits>
#include <unordered_map>
#include <map>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <stdexcept>
#include <JoltEngine.h>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>

Container::Container(
            const glm::vec3& spawnPosition,
            const std::size_t initialCapacity,
            std::string fileName,
            std::vector<Item> startingItems
)
    : position_(spawnPosition),
    inventory_(initialCapacity),
    model_() {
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
    clicker_.emplace(&model_);
}

const glm::vec3 Container::modelOrigin() const {
    const glm::vec3 modelCenter = (model_.minimum() + model_.maximum()) * 0.5f;
    const glm::vec3 modelOrigin(modelCenter.x, modelCenter.y, model_.minimum().z);
    return modelOrigin;
}

glm::mat4 Container::modelTransform() const {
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

bool Container::isClicked(
    const glm::vec3& rayOrigin, const glm::vec3& rayDir, float& hitDistance) {
    if (!clicker_) {
        return false;
    }

    clicker_->transform = modelTransform();
    return clicker_->IsClicked(rayOrigin, rayDir, hitDistance);
}

JPH::BodyCreationSettings Container::setCrateSettings() {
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

Wall::Wall(
    const glm::vec3& spawnPosition,
    std::string fileName
) 
    : 
    position_(spawnPosition),
    model_() {
        if (!model_.load(fileName)) {
            std::cerr << model_.error() << '\n';
            model_.cleanup();
            throw std::runtime_error(
                "Could not load model: " + fileName
            );
        }
}

const glm::vec3 Wall::modelOrigin() const {
    const glm::vec3 modelCenter = (model_.minimum() + model_.maximum()) * 0.5f;
    const glm::vec3 modelOrigin(modelCenter.x, modelCenter.y, model_.minimum().z);
    return modelOrigin;
}

glm::mat4 Wall::modelTransform() const {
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

JPH::BodyCreationSettings Wall::setWallSettings() {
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
/////// TERRAIN CLASS
bool Terrain::generatePit(
    int edgeVerticesLength,
    glm::vec3 centerPosition,
    float pitDepth
) {
    const float halfSpan = (edgeVerticesLength - 1) * 0.5f;
    std::vector<glm::vec3> generatedVertices;
    std::vector<unsigned int> generatedIndices;

    // Store vertices with Y changing fastest.
    for (int i = 0; i < edgeVerticesLength; ++i) {
        for (int j = 0; j < edgeVerticesLength; ++j) {
            const float x = centerPosition.x + i - halfSpan;
            const float y = centerPosition.y + j - halfSpan;
            const float distance = glm::length(
                glm::vec2(x - centerPosition.x, y - centerPosition.y));
            const float fraction =
                glm::clamp(distance / terrainLength_, 0.0f, 1.0f);
            const float z = centerPosition.z + pitDepth * fraction;
            generatedVertices.emplace_back(x, y, z);
        }
    }
    // Each cell joins four vertices into two upward-facing triangles.
    for (int i = 0; i < edgeVerticesLength - 1; ++i) {
        for (int j = 0; j < edgeVerticesLength - 1; ++j) {
            const unsigned int a = i * edgeVerticesLength + j;
            const unsigned int b = (i + 1) * edgeVerticesLength + j;
            const unsigned int c = (i + 1) * edgeVerticesLength + (j + 1);
            const unsigned int d = i * edgeVerticesLength + (j + 1);
            generatedIndices.insert(
                generatedIndices.end(), {a, b, c, a, c, d});
        }
    }

    vertices_.swap(generatedVertices);
    indices_.swap(generatedIndices);
    return true;
}


bool Terrain::loadTerrain(std::string filename, const glm::vec3& position) {
    if (!model_.load(filename)) {
        return false;
    }

    vertices_ = model_.vertices();
    if (vertices_.empty()) {
        return false;
    }

    const glm::vec3 boundsCenter =
        (model_.minimum() + model_.maximum()) * 0.5f;

    glm::vec3 anchor = vertices_.front();
    float closestDistanceSquared = std::numeric_limits<float>::max();

    for (const glm::vec3& vertex : vertices_) {
        const float dx = vertex.x - boundsCenter.x;
        const float dy = vertex.y - boundsCenter.y;
        const float distanceSquared = dx * dx + dy * dy;

        if (distanceSquared < closestDistanceSquared) {
            closestDistanceSquared = distanceSquared;
            anchor = vertex;
        }
    }
//// Terrain vertices are adjusted to world-space
    for (glm::vec3& vertex : vertices_) {
        vertex = vertex - anchor + position;
    }
    
    indices_ = model_.indices();
    return true;
}

JPH::BodyCreationSettings Terrain::setTerrainSettings() {
    JPH::VertexList vertexList; 
    for (glm::vec3 v : vertices_) {
        vertexList.push_back(JPH::Float3{v.x, v.y, v.z});
    }
    JPH::IndexedTriangleList indexTriangleList;
    for (std::size_t i = 0; i + 2 < indices_.size(); i += 3) {
        indexTriangleList.push_back(
            JPH::IndexedTriangle(
                indices_[i],
                indices_[i+1],
                indices_[i+2]
            )
        );
    }
    JPH::MeshShapeSettings meshSettings(vertexList, indexTriangleList);
    auto result = meshSettings.Create();

    if (result.HasError()) {
        throw std::runtime_error(result.GetError().c_str());
    }

    JPH::BodyCreationSettings settings(
        result.Get(),
        JPH::RVec3::sZero(),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::NON_MOVING
    );
    
    return settings;
}

// Möller–Trumbore algorithm for ray detection
std::optional<glm::vec3> Terrain::rayHit(
    const glm::vec3& rayOrigin, 
    const glm::vec3& rayDir
) const {
    std::optional<glm::vec3> nearestHit;
    std::optional<float> nearestDistanceSquared; 
    
    for (std::size_t i = 0; i + 2 < indices_.size(); i += 3) {
        const glm::vec3& v1 = vertices_[indices_[i]];
        const glm::vec3& v2 = vertices_[indices_[i+1]];
        const glm::vec3& v3 = vertices_[indices_[i+2]];

        const auto hit = intersectRayTriangle(
            rayOrigin, rayDir, v1, v2, v3
        ); 

        if (hit) {
            const glm::vec3 offset = *hit - rayOrigin;
            const float distanceSquared = glm::dot(offset, offset);

            if (!nearestDistanceSquared || distanceSquared < *nearestDistanceSquared) {
                nearestHit = hit;
                nearestDistanceSquared = distanceSquared;
            }
        }
    }
    return nearestHit;
}

float Terrain::maxZ() const {
    float maxZ = std::numeric_limits<float>::lowest();
    for (glm::vec3 vertex : vertices_) {
        if (vertex.z > maxZ) {
            maxZ = vertex.z;
        }
    }
    return maxZ;
}
