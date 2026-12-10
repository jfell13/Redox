#include "AnimationWindow.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

AnimationWindow::AnimationWindow(const char* initialPath) {
    std::snprintf(path_, sizeof(path_), "%s", initialPath);
}

void AnimationWindow::draw(float deltaTime, bool* open) {
    if (open && !*open) return;
    if (!attemptedLoad_) {
        asset_.load(path_);
        attemptedLoad_ = true;
    }
    ImGui::SetNextWindowSize(ImVec2(520, 420), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Animation Inspector", open)) {
        ImGui::TextUnformatted("Clip data and timeline; mesh playback is not connected yet.");
        ImGui::InputText("Asset path", path_, sizeof(path_));
        if (ImGui::Button("Load animation data")) {
            asset_.load(path_);
            selectedClip_ = 0;
            timeSeconds_ = 0.0;
            playing_ = false;
        }
        if (!asset_.error().empty()) {
            ImGui::TextWrapped("%s", asset_.error().c_str());
        } else if (asset_.clips().empty()) {
            ImGui::TextUnformatted("This asset contains no animation clips.");
        } else {
            const auto& clips = asset_.clips();
            if (ImGui::BeginCombo("Clip", clips[selectedClip_].name.c_str())) {
                for (std::size_t i = 0; i < clips.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(clips[i].name.c_str(), selectedClip_ == i)) {
                        selectedClip_ = i;
                        timeSeconds_ = 0.0;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            const auto& clip = clips[selectedClip_];
            if (ImGui::Button(playing_ ? "Pause" : "Play timeline"))
                playing_ = !playing_;
            ImGui::SameLine();
            if (ImGui::Button("Reset")) { timeSeconds_ = 0.0; playing_ = false; }
            ImGui::SameLine();
            ImGui::Checkbox("Loop", &loop_);
            ImGui::SliderFloat("Speed", &speed_, 0.1f, 2.0f, "%.2fx");
            if (playing_ && clip.durationSeconds > 0.0) {
                timeSeconds_ += std::max(0.0f, deltaTime) * speed_;
                if (timeSeconds_ >= clip.durationSeconds) {
                    if (loop_) timeSeconds_ = std::fmod(timeSeconds_, clip.durationSeconds);
                    else { timeSeconds_ = clip.durationSeconds; playing_ = false; }
                }
            }
            float cursor = static_cast<float>(timeSeconds_);
            if (ImGui::SliderFloat("Time (seconds)", &cursor, 0.0f,
                                  static_cast<float>(clip.durationSeconds), "%.3f")) {
                timeSeconds_ = cursor;
                playing_ = false;
            }
            ImGui::Text("Duration: %.3f s | Node tracks: %zu | Nodes: %zu",
                        clip.durationSeconds, clip.tracks.size(), asset_.nodes().size());
            if (clip.usedFallbackTickRate)
                ImGui::TextUnformatted("Missing timebase: using 25 ticks/second.");
            if (clip.meshChannelCount || clip.morphChannelCount)
                ImGui::TextUnformatted("Mesh/morph channels detected; their keyframes are not imported yet.");
            if (ImGui::TreeNode("Node keyframes")) {
                for (const auto& track : clip.tracks) {
                    ImGui::Text("%s: %zu position, %zu rotation, %zu scale",
                        track.nodeName.c_str(), track.positions.size(),
                        track.rotations.size(), track.scales.size());
                }
                ImGui::TreePop();
            }
        }
    }
    ImGui::End();
}
