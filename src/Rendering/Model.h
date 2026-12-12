#ifndef MODEL_H
#define MODEL_H
#include "AnimationAsset.h"
#include <algorithm>
#include <format>
#include <limits>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

struct MaterialRange {
            GLint first;
            GLsizei count;
            glm::vec3 diffuse;
            bool hasDiffuse;
            GLuint baseColorTexture = 0;
        };
// Model Bounding Box based on shape
struct AABB {
    glm::vec3 min{std::numeric_limits<float>::max()};
    glm::vec3 max{std::numeric_limits<float>::lowest()};
    void ExpandToFit(const glm::vec3& point) {
        min = glm::min(min, point);
        max = glm::max(max, point);
    }
    std::string toString() const {
        return std::format(
            "AABB[Min: ({:.2f}, {:.2f}, {:.2f}), Max: ({:.2f}, {:.2f}, {:.2f})]",
            min.x, min.y, min.z,
            max.x, max.y, max.z
        );
    }
    glm::vec3 getCenter() const { return (min + max) * 0.5f; }
    glm::vec3 getExtents() const { return (max - min) * 0.5f; }
};
// Mesh data uploaded to OpenGL. Loading, posing, and cleanup require a current context.
class Model {
    public:
        Model() = default;
        ~Model() { cleanup(); }
        Model(const Model&) = delete;
        Model& operator=(const Model&) = delete;
        const AABB& modelBounds() const {return bounds_;}
        const std::vector<glm::vec3>& vertices() const { return vertices_;}
        const std::vector<unsigned int>& indices() const { return indices_;}
        const std::vector<MaterialRange>& materials() const { return materialRanges; }
        const std::vector<glm::vec2>& uvs() const { return modelUVs_; }
        const std::vector<glm::vec4>& colors() const { return modelColors_; }
        AABB getWorldAABB(const AABB& modelBox, const glm::mat4& modelMatrix) const;
        // Source-space animation is evaluated into scene-space vertices by CPU skinning.
        bool sampleAnimation(std::size_t clipIndex, double seconds);
        void resetAnimationPose();
        const std::vector<glm::vec3>& posedVertices() const {
            return posedVertices_.empty() ? vertices_ : posedVertices_;
        }
        const AnimationAsset& animationData() const { return animationData_; }
        bool hasAnimations() const { return !animationData_.clips().empty(); }
        bool load(const std::string& path);
        void cleanup();
        const glm::vec3& minimum() const { return boundsMin; }
        const glm::vec3& maximum() const { return boundsMax; }
        const std::string& error() const { return errorMessage; }

        glm::vec3 GetRayFromMouse(double mouseX, double mouseY, int screenWidth, int screenHeight, 
                          const glm::mat4& view, const glm::mat4& projection);
        
        bool isSelected = false;
        
        bool isClicked(
            const glm::vec3& rayOrigin, 
            const glm::vec3& rayDir, 
            const glm::mat4& transform,
            float& hitDistance
        ) const;

    private:
        friend class Renderer;
        struct SkinBone { std::size_t node; glm::mat4 offset; };
        struct SkinWeight { std::size_t bone; float weight; };
        struct SkinVertex {
            glm::vec3 position;
            std::vector<SkinWeight> weights;
        };
        struct SkinPart {
            std::size_t first;
            std::size_t node;
            std::vector<SkinBone> bones;
            std::vector<SkinVertex> vertices;
        };
        std::vector<SkinPart> skinParts_;
        std::vector<glm::vec3> posedVertices_;
        std::vector<float> poseUpload_;
        std::vector<glm::mat4> poseTransforms_;
        AABB bounds_;
        AnimationAsset animationData_;
        std::vector<glm::vec3> vertices_;
        std::vector<unsigned int> indices_;
        std::vector<glm::vec2> modelUVs_;
        std::vector<glm::vec4> modelColors_;
        std::vector<MaterialRange> materialRanges;
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint uvbo = 0;
        GLuint colorVBO = 0;
        std::vector<GLuint> ownedTextures_;
        GLsizei vertexCount = 0;
        glm::vec3 boundsMin{0.0f};
        glm::vec3 boundsMax{0.0f};
        std::string errorMessage;
    };

#endif
