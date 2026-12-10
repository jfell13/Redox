#include "AnimationAsset.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <cmath>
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
    nodes.push_back({node.mName.C_Str(), parent, toGlm(node.mTransformation)});
    for (unsigned int i = 0; i < node.mNumChildren; ++i)
        copyNode(*node.mChildren[i], index, nodes);
}
}

bool AnimationAsset::load(const std::string& path) {
    // On failure, expose an empty asset rather than stale clips from another file.
    nodes_.clear();
    clips_.clear();
    error_.clear();
    Assimp::Importer importer;
    // Do not use PreTransformVertices: it removes animations and flattens nodes.
    const aiScene* scene = importer.ReadFile(path,
        aiProcess_Triangulate | aiProcess_ValidateDataStructure);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        error_ = "Cannot load animation source " + path + ": " + importer.GetErrorString();
        return false;
    }

    copyNode(*scene->mRootNode, -1, nodes_);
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
