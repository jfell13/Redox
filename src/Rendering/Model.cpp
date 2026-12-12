#include <Model.h>
#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <limits>
#include <functional>
#include <cmath>
#include <utility>
#include <filesystem>
#include <iostream>
#include <unordered_map>
#include <stb_image.h>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

bool Model::load(const std::string& path) {
    errorMessage.clear();
    Assimp::Importer importer;
    // Preserve animation data first, then bake static geometry from the same import.
    const aiScene* scene = importer.ReadFile(path,
        aiProcess_Triangulate | aiProcess_ValidateDataStructure);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        errorMessage = "Cannot load " + path + ": " + importer.GetErrorString();
        return false;
    }

    AnimationAsset importedAnimations;
    if (!importedAnimations.readScene(*scene)) {
        errorMessage = importedAnimations.error();
        return false;
    }
    struct MeshInstance {
        unsigned int mesh;
        std::size_t node;
        glm::mat4 restTransform{1.0f};
    };
    std::vector<MeshInstance> instances;
    const bool animated = !importedAnimations.clips().empty();
    const auto toGlm = [](const aiMatrix4x4& m) {
        return glm::mat4(m.a1,m.b1,m.c1,m.d1, m.a2,m.b2,m.c2,m.d2,
                         m.a3,m.b3,m.c3,m.d3, m.a4,m.b4,m.c4,m.d4);
    };
    std::unordered_map<std::string, std::size_t> nodeIndices;
    if (animated) {
        const auto& nodes = importedAnimations.nodes();
        for (std::size_t i = 0; i < nodes.size(); ++i) nodeIndices.emplace(nodes[i].name, i);
        std::size_t nodeIndex = 0;
        const std::function<void(const aiNode&, const glm::mat4&)> collect =
            [&](const aiNode& node, const glm::mat4& parent) {
                const std::size_t index = nodeIndex++;
                const glm::mat4 global = parent * toGlm(node.mTransformation);
                for (unsigned int i = 0; i < node.mNumMeshes; ++i)
                    instances.push_back({node.mMeshes[i], index, global});
                for (unsigned int i = 0; i < node.mNumChildren; ++i) collect(*node.mChildren[i], global);
            };
        collect(*scene->mRootNode, glm::mat4(1.0f));
    } else {
        scene = importer.ApplyPostProcessing(aiProcess_PreTransformVertices | aiProcess_SortByPType);
        if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
            errorMessage = "Cannot prepare static mesh " + path + ": " + importer.GetErrorString();
            return false;
        }
        for (unsigned int m = 0; m < scene->mNumMeshes; ++m) instances.push_back({m, 0, glm::mat4(1.0f)});
    }
    std::vector<SkinPart> importedSkin;

    std::vector<float> positions;
    std::vector<glm::vec4> colors;
    std::vector<glm::vec3> generatedVertices;
    std::vector<unsigned int> generatedIndices;
    unsigned int index = 0;
    std::vector<glm::vec2> uvMaps;
    std::vector<MaterialRange> loadedRanges;
    glm::vec3 minimum(std::numeric_limits<float>::max());
    glm::vec3 maximum(std::numeric_limits<float>::lowest());
    for (const auto& instance : instances) {
        const aiMesh* mesh = scene->mMeshes[instance.mesh];
        const std::size_t firstVertex = positions.size() / 3;
        SkinPart skin{firstVertex, instance.node, {}, {}};
        std::vector<std::vector<SkinWeight>> sourceWeights;
        if (animated) {
            sourceWeights.resize(mesh->mNumVertices);
            for (unsigned int b = 0; b < mesh->mNumBones; ++b) {
                const aiBone& bone = *mesh->mBones[b];
                const auto found = nodeIndices.find(bone.mName.C_Str());
                if (found == nodeIndices.end()) {
                    errorMessage = "Missing skeleton node for bone: " + std::string(bone.mName.C_Str());
                    return false;
                }
                skin.bones.push_back({found->second, toGlm(bone.mOffsetMatrix)});
                for (unsigned int w = 0; w < bone.mNumWeights; ++w) {
                    const auto& weight = bone.mWeights[w];
                    if (weight.mVertexId >= mesh->mNumVertices || !std::isfinite(weight.mWeight) || weight.mWeight < 0.0f) {
                        errorMessage = "Invalid bone weight in " + path;
                        return false;
                    }
                    if (weight.mWeight > 0.0f) sourceWeights[weight.mVertexId].push_back({b, weight.mWeight});
                }
            }
        }
        aiColor4D baseColor(1.0f, 1.0f, 1.0f, 1.0f);
        bool hasDiffuse = false;

        if (mesh->mMaterialIndex < scene->mNumMaterials) {
            const aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
            hasDiffuse =
                material->Get(AI_MATKEY_BASE_COLOR, baseColor) == AI_SUCCESS;
            if (!hasDiffuse) {
                hasDiffuse =
                    material->Get(AI_MATKEY_COLOR_DIFFUSE, baseColor) == AI_SUCCESS;
            }
        }
        // aiColor3D diffuse(1.0f, 1.0f, 1.0f);
        // const bool hasDiffuse = mesh->mMaterialIndex < scene->mNumMaterials &&
        //     scene->mMaterials[mesh->mMaterialIndex]->Get(
        //         AI_MATKEY_COLOR_DIFFUSE, diffuse) == AI_SUCCESS;
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
            const aiFace& face = mesh->mFaces[f];

            if (face.mNumIndices != 3)
                continue;
            for (unsigned int j = 0; j < 3; ++j) {
                const aiVector3D& v = mesh->mVertices[face.mIndices[j]];
                const glm::vec3 restPosition(instance.restTransform * glm::vec4(v.x, v.y, v.z, 1.0f));
                positions.insert(positions.end(), {restPosition.x, restPosition.y, restPosition.z});
                minimum = glm::min(minimum, restPosition);
                maximum = glm::max(maximum, restPosition);
                generatedVertices.push_back(restPosition);
                if (animated) skin.vertices.push_back({{v.x,v.y,v.z}, sourceWeights[face.mIndices[j]]});
                generatedIndices.push_back(index);
                ++index;

                const unsigned int vertexIndex = face.mIndices[j];
                glm::vec2 uv(0.0f);
                if (mesh->HasTextureCoords(0)) {
                    const aiVector3D& texCoord = mesh->mTextureCoords[0][vertexIndex];
                    uv = glm::vec2(texCoord.x, texCoord.y);
                    
                }
                uvMaps.push_back(uv);

                glm::vec4 color(1.0f);
                if (mesh->HasVertexColors(0)) {
                    const aiColor4D& c =
                        mesh->mColors[0][face.mIndices[j]];
                    color = glm::vec4(c.r, c.g, c.b, c.a);
                }
                colors.push_back(color);
            }
        }

        if (generatedVertices.size() != generatedIndices.size() ||
            generatedIndices.size() % 3 != 0) {
            errorMessage = "Invalid triangle geometry: " + path;
            return false;
        }

        if (animated && !skin.vertices.empty()) importedSkin.push_back(std::move(skin));
        const std::size_t endVertex = positions.size() / 3;
        if (endVertex > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) {
            errorMessage = "Model is too large: " + path;
            return false;
        }
        if (endVertex > firstVertex) {
            loadedRanges.push_back({
                static_cast<GLint>(firstVertex),
                static_cast<GLsizei>(endVertex - firstVertex),
                // glm::vec3(diffuse.r, diffuse.g, diffuse.b),
                glm::vec3(baseColor.r, baseColor.g, baseColor.b),
                hasDiffuse
            });
        }
        
    }
    if (positions.empty() || positions.size() / 3 >
        static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) {
        errorMessage = "Model has no triangles or is too large: " + path;
        return false;
    }
    
    // continue with looping through positions by three to make a vector of vec3, OR go back to add lines to create a vec3 and save to a separate vector!!!!
    // aiColor3D emissiveColor(0.0f, 0.0f, 0.0f);
    // material->Get(AI_MATKEY_COLOR_EMISSIVE, emissiveColor);
    vertices_.swap(generatedVertices);
    indices_.swap(generatedIndices);
    modelUVs_.swap(uvMaps);
    modelColors_.swap(colors);
    cleanup();
    animationData_ = std::move(importedAnimations);
    skinParts_ = std::move(importedSkin);
    materialRanges = std::move(loadedRanges);
    std::unordered_map<unsigned int, GLuint> textureCache;
    stbi_set_flip_vertically_on_load_thread(0);
    std::size_t r = 0;
    for (const auto& instance : instances) {
        const aiMesh* mesh = scene->mMeshes[instance.mesh];
        bool hasTriangles = false;
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f)
            hasTriangles |= mesh->mFaces[f].mNumIndices == 3;
        if (!hasTriangles) continue;
        auto& range = materialRanges[r++];
        if (!mesh->HasTextureCoords(0) || mesh->mMaterialIndex >= scene->mNumMaterials)
            continue;
        const unsigned int materialIndex = mesh->mMaterialIndex;
        if (auto found = textureCache.find(materialIndex); found != textureCache.end()) {
            range.baseColorTexture = found->second;
            continue;
        }
        const aiMaterial* material = scene->mMaterials[materialIndex];
        aiString texturePath;
        unsigned int uvIndex = 0;
        if (material->GetTexture(aiTextureType_BASE_COLOR, 0, &texturePath,
                                 nullptr, &uvIndex) != AI_SUCCESS &&
            material->GetTexture(aiTextureType_DIFFUSE, 0, &texturePath,
                                 nullptr, &uvIndex) != AI_SUCCESS)
            continue;
        if (uvIndex != 0) {
            std::cerr << "Unsupported base-color UV channel: " << uvIndex << '\n';
            continue;
        }
        int width = 0, height = 0, channels = 0;
        unsigned char* decoded = nullptr;
        std::vector<unsigned char> raw;
        const unsigned char* pixels = nullptr;
        if (const aiTexture* embedded = scene->GetEmbeddedTexture(texturePath.C_Str())) {
            if (embedded->mHeight == 0) {
                if (embedded->mWidth <= static_cast<unsigned int>(std::numeric_limits<int>::max()))
                    decoded = stbi_load_from_memory(
                        reinterpret_cast<const unsigned char*>(embedded->pcData),
                        static_cast<int>(embedded->mWidth), &width, &height, &channels, 4);
                pixels = decoded;
            } else {
                width = static_cast<int>(embedded->mWidth);
                height = static_cast<int>(embedded->mHeight);
                raw.reserve(static_cast<std::size_t>(width) * height * 4);
                for (std::size_t i = 0; i < static_cast<std::size_t>(width) * height; ++i) {
                    const aiTexel& t = embedded->pcData[i];
                    raw.insert(raw.end(), {t.r, t.g, t.b, t.a});
                }
                pixels = raw.data();
            }
        } else {
            const auto imagePath = std::filesystem::path(path).parent_path() / texturePath.C_Str();
            decoded = stbi_load(imagePath.string().c_str(), &width, &height, &channels, 4);
            pixels = decoded;
        }
        if (!pixels) {
            std::cerr << "Could not decode base-color texture " << texturePath.C_Str()
                      << " for " << path << '\n';
            continue;
        }
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(decoded);
        ownedTextures_.push_back(texture);
        textureCache.emplace(materialIndex, texture);
        range.baseColorTexture = texture;
    }
    boundsMin = minimum;
    boundsMax = maximum;
    bounds_.min = minimum;
    bounds_.max = maximum;
    vertexCount = static_cast<GLsizei>(positions.size() / 3);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, positions.size() * sizeof(float),
                 positions.data(), skinParts_.empty() ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glGenBuffers(1, &uvbo);
    glBindBuffer(GL_ARRAY_BUFFER, uvbo);
    glBufferData(GL_ARRAY_BUFFER, modelUVs_.size() * sizeof(glm::vec2),
                 modelUVs_.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), nullptr);
    glEnableVertexAttribArray(1);
    glGenBuffers(1, &colorVBO);
    glBindBuffer(GL_ARRAY_BUFFER, colorVBO);
    glBufferData(
        GL_ARRAY_BUFFER,
        modelColors_.size() * sizeof(glm::vec4),
        modelColors_.data(),
        GL_STATIC_DRAW
    );
    glVertexAttribPointer(
        2, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr
    );
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    return true;
}

AABB Model::getWorldAABB(const AABB& modelBox, const glm::mat4& modelMatrix) const {
    glm::vec3 modelCenter = modelBox.getCenter();
    glm::vec3 modelExtents = modelBox.getExtents();

    // Transform center to world space
    glm::vec3 worldCenter = glm::vec3(modelMatrix * glm::vec4(modelCenter, 1.0f));

    // Extract absolute basis vectors (handles rotation and scale)
    glm::vec3 right   = glm::abs(glm::vec3(modelMatrix[0]));
    glm::vec3 up      = glm::abs(glm::vec3(modelMatrix[1]));
    glm::vec3 forward = glm::abs(glm::vec3(modelMatrix[2]));

    // Project local extents onto world axes
    const glm::vec3 worldExtents =
        right * modelExtents.x +
        up * modelExtents.y +
        forward * modelExtents.z;

    return { worldCenter - worldExtents, worldCenter + worldExtents };
}

void Model::cleanup() {
    skinParts_.clear();
    posedVertices_.clear();
    poseUpload_.clear();
    poseTransforms_.clear();
    animationData_.clear();
    for (GLuint texture : ownedTextures_) glDeleteTextures(1, &texture);
    ownedTextures_.clear();
    if (uvbo) glDeleteBuffers(1, &uvbo);
    uvbo = 0;
    if (vbo) glDeleteBuffers(1, &vbo);
    if (colorVBO) glDeleteBuffers(1, &colorVBO);
    colorVBO = 0;
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = vbo = 0;
    vertexCount = 0;
    materialRanges.clear();
}

glm::vec3 Model::GetRayFromMouse(
    double mouseX, double mouseY, 
    int screenWidth, int screenHeight, 
    const glm::mat4& view, const glm::mat4& projection
) {
    // 1. Convert screen coordinates to Normalized Device Coordinates (-1 to 1)
    float x = (2.0f * static_cast<float>(mouseX)) / screenWidth - 1.0f;
    float y = 1.0f - (2.0f * static_cast<float>(mouseY)) / screenHeight; // Invert Y for OpenGL

    // 2. Homogeneous Clip Coordinates
    glm::vec4 rayClip(x, y, -1.0f, 1.0f);

    // 3. Eye (Camera) Coordinates
    glm::vec4 rayEye = glm::inverse(projection) * rayClip;
    rayEye = glm::vec4(rayEye.x, rayEye.y, -1.0f, 0.0f);

    // 4. World Coordinates
    glm::vec3 rayWorld = glm::vec3(glm::inverse(view) * rayEye);
    return glm::normalize(rayWorld);
}

bool Model::isClicked(
    const glm::vec3& rayOrigin, 
    const glm::vec3& rayDir, 
    const glm::mat4& transform,
    float& hitDistance
) const {
    // if (!model) return false;
    
    const glm::mat4 worldToLocal = glm::inverse(transform);
    const glm::vec3 localOrigin(worldToLocal * glm::vec4(rayOrigin, 1.0f));
    const glm::vec3 localDirection(worldToLocal * glm::vec4(rayDir, 0.0f));

    // return intersectRayAABB(
    //     localOrigin, localDirection, outDistance
    // );

    glm::vec3 invDir = 1.0f / localDirection; // IEEE 754 handles division by zero cleanly as +/-inf

    glm::vec3 t0 = (bounds_.min - localOrigin) * invDir;
    glm::vec3 t1 = (bounds_.max - localOrigin) * invDir;

    glm::vec3 tmin = glm::min(t0, t1);
    glm::vec3 tmax = glm::max(t0, t1);

    float tNear = std::max({tmin.x, tmin.y, tmin.z});
    float tFar  = std::min({tmax.x, tmax.y, tmax.z});

    if (tNear > tFar || tFar < 0.0f) {
        return false; // Ray misses the box or box is behind the camera
    }

    hitDistance = (tNear >= 0.0f) ? tNear : tFar;
    return true;
}

// bool Model::intersectRayAABB(
//     const glm::vec3& rayOrigin, 
//     const glm::vec3& rayDir, 
//     float& hitDistance
// ) {
//     glm::vec3 invDir = 1.0f / rayDir; // IEEE 754 handles division by zero cleanly as +/-inf

//     glm::vec3 t0 = (bounds_.min - rayOrigin) * invDir;
//     glm::vec3 t1 = (bounds_.max - rayOrigin) * invDir;

//     glm::vec3 tmin = glm::min(t0, t1);
//     glm::vec3 tmax = glm::max(t0, t1);

//     float tNear = std::max({tmin.x, tmin.y, tmin.z});
//     float tFar  = std::min({tmax.x, tmax.y, tmax.z});

//     if (tNear > tFar || tFar < 0.0f) {
//         return false; // Ray misses the box or box is behind the camera
//     }

//     hitDistance = (tNear >= 0.0f) ? tNear : tFar;
//     return true;
// }


bool Model::sampleAnimation(std::size_t clipIndex, double seconds) {
    if (!vbo || skinParts_.empty() || !animationData_.samplePose(clipIndex, seconds, poseTransforms_))
        return false;
    posedVertices_.resize(vertices_.size());
    poseUpload_.resize(vertices_.size() * 3);
    for (const auto& part : skinParts_) {
        std::vector<glm::mat4> bones;
        bones.reserve(part.bones.size());
        for (const auto& bone : part.bones)
            bones.push_back(poseTransforms_[bone.node] * bone.offset);
        for (std::size_t i = 0; i < part.vertices.size(); ++i) {
            const auto& vertex = part.vertices[i];
            const glm::vec4 source(vertex.position, 1.0f);
            glm::vec4 position(0.0f);
            float total = 0.0f;
            for (const auto& weight : vertex.weights) {
                position += (bones[weight.bone] * source) * weight.weight;
                total += weight.weight;
            }
            if (total > 0.0f) position /= total;
            else position = poseTransforms_[part.node] * source;
            const std::size_t index = part.first + i;
            posedVertices_[index] = glm::vec3(position);
            poseUpload_[index * 3] = position.x;
            poseUpload_[index * 3 + 1] = position.y;
            poseUpload_[index * 3 + 2] = position.z;
        }
    }
    // Keep bind/rest bounds and vertices stable for model origins, picking and physics.
    GLint previous = 0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previous);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, poseUpload_.size() * sizeof(float), poseUpload_.data());
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previous));
    return true;
}

void Model::resetAnimationPose() {
    if (!vbo || posedVertices_.empty()) return;
    posedVertices_.clear();
    poseUpload_.resize(vertices_.size() * 3);
    for (std::size_t i = 0; i < vertices_.size(); ++i) {
        poseUpload_[i * 3] = vertices_[i].x;
        poseUpload_[i * 3 + 1] = vertices_[i].y;
        poseUpload_[i * 3 + 2] = vertices_[i].z;
    }
    GLint previous = 0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previous);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, poseUpload_.size() * sizeof(float), poseUpload_.data());
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previous));
}
