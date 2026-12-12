#pragma once

#include <string>
#include <string_view>
#include <optional>
#include <cstddef>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct aiScene;

struct AnimationVectorKey {
    double seconds;
    glm::vec3 value;
};

struct AnimationRotationKey {
    double seconds;
    glm::quat value;
};

struct AnimationTrack {
    std::string nodeName;
    int nodeIndex = -1;
    std::vector<AnimationVectorKey> positions;
    std::vector<AnimationRotationKey> rotations;
    std::vector<AnimationVectorKey> scales;
};

struct AnimationClip {
    std::string name;
    double durationSeconds = 0.0;
    double ticksPerSecond = 0.0;
    bool usedFallbackTickRate = false;
    std::vector<AnimationTrack> tracks;
    unsigned int meshChannelCount = 0;
    unsigned int morphChannelCount = 0;
};

struct AnimationNode {
    std::string name;
    int parent = -1;
    glm::mat4 localTransform{1.0f};
    glm::vec3 translation{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

// CPU-only animation source. Owns copies; no Assimp pointers escape load().
// This does not deform a rendered mesh or update gameplay/physics transforms.
class AnimationAsset {
public:
    bool load(const std::string& path);
    // Copy before static mesh post-processing discards the original hierarchy.
    // No references to this scene are retained.
    bool readScene(const aiScene& scene);
    void clear();
    // Evaluate source-space global node transforms, looping time in seconds.
    bool samplePose(std::size_t clipIndex, double seconds,
                    std::vector<glm::mat4>& globalTransforms) const;
    // Asset order wins, including Blender suffixes such as Idle.001.
    std::optional<std::size_t> firstClip(std::string_view name) const;
    std::optional<std::size_t> firstIdleClip() const { return firstClip("Idle"); }
    const std::vector<AnimationNode>& nodes() const { return nodes_; }
    const std::vector<AnimationClip>& clips() const { return clips_; }
    const std::string& error() const { return error_; }

private:
    std::vector<AnimationNode> nodes_;
    std::vector<AnimationClip> clips_;
    std::string error_;
};
