#ifndef RENDERER_H
#define RENDERER_H
#include <vector>
#include <glm/glm.hpp>
#include <glad/gl.h>

constexpr float PI = 3.14159265358979323846f;

class Model;
struct MaterialRange;

class Renderer {
public:
    bool initialize(
    );
    void beginFrame(
        const glm::mat4& view,
        const glm::mat4& projection
    );
    void drawXYPlane(const glm::vec2& dimensions);
    void drawModel(const Model& model, const glm::mat4& transform,
                   const glm::vec3& color);
    void drawHoverGlow(const Model& model, const glm::mat4& transform);
    class BoxDraw{
        public:
            BoxDraw(
                Renderer& renderer, 
                const glm::vec3 position,
                const glm::vec3 size
            )
            : renderer(renderer), 
            parentPosition(position),
            parentSize(size) {}
             BoxDraw& drawStairs(
                // const glm::vec3& offset,
                // float size
            );
        private:
            Renderer& renderer;
            glm::vec3 parentPosition;
            glm::vec3 parentSize;
    };
    BoxDraw drawBox(const glm::vec3& position, const glm::vec3& size);
    void drawParticle(
        const glm::vec3& position,
        float radius,
        const glm::vec3& color
    );
    void uploadTerrain(
        const std::vector<glm::vec3>& vertices,
        const std::vector<unsigned int>& indices,
        const std::vector<glm::vec2>& uvs
    );

    void drawTerrain(
        const std::vector<MaterialRange>& materialRanges,  
        const glm::vec3& color
    );
    void cleanup();
private:
    GLuint shaderProgram = 0;
    GLuint whiteTexture = 0;
    GLuint boxVAO = 0;
    GLuint boxVBO = 0;
    GLuint boxEBO = 0;
    GLuint sphereVAO = 0, sphereVBO = 0, sphereEBO = 0;
    GLsizei sphereIndexCount = 0;
    GLint modelLoc = -1;
    GLint viewLoc = -1;
    GLint projectionLoc = -1;
    GLint colorLoc = -1;
    GLint opacityLoc = -1;
    GLint textureLoc = -1;
    GLint hasTextureLoc = -1;
    GLint useVertexColorLoc = -1;
    GLuint planeVAO = 0;
    GLuint planeVBO = 0;
    GLuint terrainVAO = 0;
    GLuint terrainVBO = 0;
    GLuint terrainUVBO = 0;
    GLuint terrainEBO = 0;
    GLsizei terrainIndexCount = 0;
    void drawBoxAt(const glm::vec3& position, const glm::vec3& size);
};

void generateSphere(
    float radius,
    unsigned int sectors,
    unsigned int stacks,
    std::vector<float>& vertices,
    std::vector<unsigned int>& indices
);
#endif // RENDERER_H