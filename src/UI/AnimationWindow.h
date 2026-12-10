#pragma once
#include "AnimationAsset.h"
#include <cstddef>

// Development inspector for imported clips and a playback clock; no mesh posing yet.
class AnimationWindow {
public:
    explicit AnimationWindow(const char* initialPath);
    void draw(float deltaTime, bool* open);

private:
    AnimationAsset asset_;
    char path_[1024]{};
    bool attemptedLoad_ = false;
    bool playing_ = false;
    bool loop_ = true;
    std::size_t selectedClip_ = 0;
    double timeSeconds_ = 0.0;
    float speed_ = 1.0f;
};
