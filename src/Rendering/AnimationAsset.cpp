#include "AnimationAsset.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <cmath>
#include <cctype>
#include <algorithm>
#include <unordered_map>
#include <glm/gtc/matrix_transform.hpp>
#include <utility>

namespace {
glm::mat4 toGlm(const aiMatrix4x4& m) {
    // Assimp exposes rows; GLM's constructor takes columns.
    return glm::mat4(m.a1, m.b1, m.c1, m.d1,
                     m.a2, m.b2, m.c2, m.d2,
                     m.a3, m.b3, m.c3, m.d3,
                     m.a4, m.b4, m.c4, m.d4);
}

void copyNode(const aiNode& node, int parent, std::vector<AnimationNode>& nodes) {
    const int index = static_cast<int>(nodes.size());
    aiVector3D scale, translation;
    aiQuaternion rotation;
    node.mTransformation.Decompose(scale, rotation, translation);
    nodes.push_back({node.mName.C_Str(), parent, toGlm(node.mTransformation),
        {translation.x, translation.y, translation.z},
        {rotation.w, rotation.x, rotation.y, rotation.z},
        {scale.x, scale.y, scale.z}});
    for (unsigned int i = 0; i < node.mNumChildren; ++i)
        copyNode(*node.mChildren[i], index, nodes);
}
}

bool AnimationAsset::load(const std::string& path) {
    // On failure, expose an empty asset rather than stale clips from another file.
    clear();
    Assimp::Importer importer;
    // Do not use PreTransformVertices: it removes animations and flattens nodes.
    const aiScene* scene = importer.ReadFile(path,
        aiProcess_Triangulate | aiProcess_ValidateDataStructure);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        error_ = "Cannot load animation source " + path + ": " + importer.GetErrorString();
        return false;
    }

    return readScene(*scene);
}

void AnimationAsset::clear() {
    nodes_.clear();
    clips_.clear();
    error_.clear();
}

bool AnimationAsset::readScene(const aiScene& source) {
    clear();
    if (!source.mRootNode || (source.mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        error_ = "Cannot copy animation data from an incomplete scene";
        return false;
    }
    const aiScene* scene = &source;
    copyNode(*scene->mRootNode, -1, nodes_);
    std::unordered_map<std::string, int> nodeIndices;
    for (std::size_t i = 0; i < nodes_.size(); ++i)
        nodeIndices.emplace(nodes_[i].name, static_cast<int>(i));
    for (unsigned int i = 0; i < scene->mNumAnimations; ++i) {
        const aiAnimation& animation = *scene->mAnimations[i];
        AnimationClip clip;
        clip.name = animation.mName.length ? animation.mName.C_Str()
                                          : "Clip " + std::to_string(i + 1);
        clip.usedFallbackTickRate = !std::isfinite(animation.mTicksPerSecond) ||
                                   animation.mTicksPerSecond <= 0.0;
        // Some formats omit a timebase. This explicit policy may need adjusting
        // for such assets; GLB normally supplies its own rate.
        clip.ticksPerSecond = clip.usedFallbackTickRate ? 25.0 : animation.mTicksPerSecond;
        clip.durationSeconds = animation.mDuration / clip.ticksPerSecond;
        clip.meshChannelCount = animation.mNumMeshChannels;
        clip.morphChannelCount = animation.mNumMorphMeshChannels;
        for (unsigned int c = 0; c < animation.mNumChannels; ++c) {
            const aiNodeAnim& channel = *animation.mChannels[c];
            AnimationTrack track;
            track.nodeName = channel.mNodeName.C_Str();
            if (const auto found = nodeIndices.find(track.nodeName); found != nodeIndices.end())
                track.nodeIndex = found->second;
            for (unsigned int k = 0; k < channel.mNumPositionKeys; ++k) {
                const auto& key = channel.mPositionKeys[k];
                track.positions.push_back({key.mTime / clip.ticksPerSecond,
                                           {key.mValue.x, key.mValue.y, key.mValue.z}});
            }
            for (unsigned int k = 0; k < channel.mNumRotationKeys; ++k) {
                const auto& key = channel.mRotationKeys[k];
                track.rotations.push_back({key.mTime / clip.ticksPerSecond,
                    {key.mValue.w, key.mValue.x, key.mValue.y, key.mValue.z}});
            }
            for (unsigned int k = 0; k < channel.mNumScalingKeys; ++k) {
                const auto& key = channel.mScalingKeys[k];
                track.scales.push_back({key.mTime / clip.ticksPerSecond,
                                        {key.mValue.x, key.mValue.y, key.mValue.z}});
            }
            clip.tracks.push_back(std::move(track));
        }
        clips_.push_back(std::move(clip));
    }
    return true; // A valid static asset can have zero animation clips.
}

std::optional<std::size_t> AnimationAsset::firstClip(std::string_view requested) const {
    std::string prefix(requested);
    for (char& c : prefix)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (prefix.empty()) return std::nullopt;
    for (std::size_t i = 0; i < clips_.size(); ++i) {
        std::string name = clips_[i].name;
        // Some exporters namespace clips as Armature|Idle or Armature:Idle.
        const auto separator = name.find_last_of("|:");
        if (separator != std::string::npos) name.erase(0, separator + 1);
        for (char& c : name)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto first = name.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        name.erase(0, first);
        const std::size_t length = prefix.size();
        if (name == prefix || (name.starts_with(prefix) && name.size() > length &&
            (name[length] == '.' || name[length] == '_' || name[length] == '-' ||
             std::isspace(static_cast<unsigned char>(name[length])))))
            return i;
    }
    return std::nullopt;
}

namespace {
template<class Key, class Value, class Blend>
Value sampleKeys(const std::vector<Key>& keys, double time, const Value& fallback, Blend blend) {
    if (keys.empty()) return fallback;
    if (keys.size() == 1 || time <= keys.front().seconds) return keys.front().value;
    if (time >= keys.back().seconds) return keys.back().value;
    const auto next = std::upper_bound(keys.begin(), keys.end(), time,
        [](double t, const Key& key) { return t < key.seconds; });
    const auto& a = *(next - 1);
    const auto& b = *next;
    const double span = b.seconds - a.seconds;
    const float factor = span > 0.0 ? static_cast<float>((time - a.seconds) / span) : 0.0f;
    return blend(a.value, b.value, factor);
}
}

bool AnimationAsset::samplePose(std::size_t clipIndex, double seconds,
                                std::vector<glm::mat4>& globalTransforms) const {
    if (clipIndex >= clips_.size() || !std::isfinite(seconds)) return false;
    const auto& clip = clips_[clipIndex];
    double time = 0.0;
    if (std::isfinite(clip.durationSeconds) && clip.durationSeconds > 0.0) {
        time = std::fmod(seconds, clip.durationSeconds);
        if (time < 0.0) time += clip.durationSeconds;
    }
    globalTransforms.resize(nodes_.size());
    for (std::size_t i = 0; i < nodes_.size(); ++i)
        globalTransforms[i] = nodes_[i].localTransform;
    for (const auto& track : clip.tracks) {
        if (track.nodeIndex < 0 || static_cast<std::size_t>(track.nodeIndex) >= nodes_.size()) continue;
        const auto& node = nodes_[track.nodeIndex];
        const auto linear = [](const glm::vec3& a, const glm::vec3& b, float f) { return glm::mix(a, b, f); };
        const glm::vec3 t = sampleKeys(track.positions, time, node.translation, linear);
        const glm::vec3 s = sampleKeys(track.scales, time, node.scale, linear);
        const glm::quat q = sampleKeys(track.rotations, time, node.rotation,
            [](const glm::quat& a, const glm::quat& b, float f) { return glm::normalize(glm::slerp(a, b, f)); });
        globalTransforms[track.nodeIndex] = glm::translate(glm::mat4(1.0f), t) *
            glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), s);
    }
    // Nodes are stored parent-first. Preserve unanimated rest transforms exactly.
    for (std::size_t i = 0; i < nodes_.size(); ++i) {
        if (nodes_[i].parent >= 0)
            globalTransforms[i] = globalTransforms[nodes_[i].parent] * globalTransforms[i];
    }
    return true;
}
