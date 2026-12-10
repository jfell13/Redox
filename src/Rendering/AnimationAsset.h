#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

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
};

// CPU-only animation source. Owns copies; no Assimp pointers escape load().
// This does not deform a rendered mesh or update gameplay/physics transforms.
class AnimationAsset {
public:
    bool load(const std::string& path);
    const std::vector<AnimationNode>& nodes() const { return nodes_; }
    const std::vector<AnimationClip>& clips() const { return clips_; }
    const std::string& error() const { return error_; }

private:
    std::vector<AnimationNode> nodes_;
    std::vector<AnimationClip> clips_;
    std::string error_;
};
