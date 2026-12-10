#include "InventoryWindow.h"
#include "Inventory.h"
#include "UIElements.h"
#include <filesystem>
#include "imgui.h"

std::optional<InventoryMoveRequest> InventoryWindow::window(
    Inventory& inventory, const std::string& inventoryName, bool* open) {
    if (open && !*open) {
        return std::nullopt;
    }

    std::optional<InventoryMoveRequest> moveRequest;
    ImGui::SetNextWindowSize(ImVec2(400, 300), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(inventoryName.c_str(), open)) {
        moveRequest = drawContents(inventory);
    }
    ImGui::End();
    return moveRequest;
}

std::optional<InventoryMoveRequest> InventoryWindow::drawSlot(
    Inventory& inventory, 
    std::size_t slotIndex, 
    const char* id
) {
    std::optional<InventoryMoveRequest> moveRequest;
    const ImVec2 slotSize(40.0f, 40.0f);
    const ImVec2 padding = ImGui::GetStyle().FramePadding;
    const ImVec2 buttonSize(
        slotSize.x + padding.x * 2.0f, slotSize.y + padding.y * 2.0f);
    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    const Item* item = inventory.itemAt(slotIndex);
    GLuint texture = 0;
    if (item && !item->thumbnail.empty()) {
        const auto path =
            std::filesystem::path(ReDox_ICONS_PATH) / item->thumbnail;
        auto [entry, inserted] = iconTextures_.try_emplace(path.string(), 0);
        if (inserted) {
            entry->second = loadIconTexture(path);
        }
        texture = entry->second;
    }

    bool clicked = false;
    if (texture != 0) {
        clicked = ImGui::ImageButton(
            "ItemIcon", static_cast<ImTextureID>(texture), slotSize);
    } else {
        clicked = ImGui::Button(item ? item->name.c_str() : "Empty", buttonSize);
    }
    // if (clicked && item) {
    //     moveRequest = InventoryMoveRequest{&inventory, i, nullptr, 0};
    // }

    ////// STACKSIZE OVERLAY
    if (item && item->isStackable()) {
        const std::string count = std::to_string(item->stackSize);
        const ImVec2 textSize = ImGui::CalcTextSize(count.c_str());
        const ImVec2 buttonMin = ImGui::GetItemRectMin();
        const ImVec2 buttonMax = ImGui::GetItemRectMax();

        constexpr float inset = 3.0f;

        const ImVec2 textPosition(
            buttonMax.x - textSize.x - inset,
            buttonMax.y - textSize.y - inset
        );

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        // Keep the overlay inside this button.
        drawList->PushClipRect(buttonMin, buttonMax, true);

        drawList->AddText(
            ImVec2(textPosition.x + 1.0f, textPosition.y + 1.0f),
            IM_COL32(0, 0, 0, 255),
            count.c_str()
        );

        drawList->AddText(
            textPosition,
            IM_COL32(255, 255, 255, 255),
            count.c_str()
        );

        drawList->PopClipRect();
    }
    // Drag-and-drop source
    if (item && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
        const InventoryDragPayload dragData{&inventory, slotIndex};
        ImGui::SetDragDropPayload("INVENTORY_SLOT", &dragData, sizeof(dragData));
        if (texture != 0) {
            ImGui::Image(
                static_cast<ImTextureID>(texture), slotSize);
            // ImGui::SameLine();
            ImGui::Text("%s", item->name.c_str());
        } else {
            // ImGui::Text("Empty Slot");
            ImGui::Text("%s", item->name.c_str());
        }
        ImGui::EndDragDropSource();
    }

    // Drag-and-drop target
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = 
                ImGui::AcceptDragDropPayload("INVENTORY_SLOT")) {
            if (payload->DataSize == sizeof(InventoryDragPayload)) {
                const auto* dragData =
                    static_cast<const InventoryDragPayload*>(payload->Data);

                moveRequest = InventoryMoveRequest{
                    dragData->sourceInventory, dragData->sourceSlot,
                    &inventory, slotIndex
                };
            }
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::PopStyleVar();
    ImGui::PopID();
    return moveRequest;
}

std::optional<InventoryMoveRequest> InventoryWindow::drawContents(Inventory& inventory) {
    std::optional<InventoryMoveRequest> moveRequest;

    constexpr int columns = 4;
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0.0f, 0.0f));
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders |
        ImGuiTableFlags_SizingFixedFit |
        ImGuiTableFlags_NoHostExtendX;

    const ImVec2 slotSize(40.0f, 40.0f);    
    const ImVec2 padding = ImGui::GetStyle().FramePadding;
    const ImVec2 buttonSize(
        slotSize.x + padding.x * 2.0f, slotSize.y + padding.y * 2.0f);

    if (ImGui::BeginTable("Inventory Slots", columns, flags)) {
        for (int column = 0; column < columns; ++column) {
            ImGui::TableSetupColumn(
                nullptr,
                ImGuiTableColumnFlags_WidthFixed,
                buttonSize.x
            );
        }
        for (std::size_t i = 0; i < inventory.slotCount(); ++i) {
            ImGui::TableNextColumn();
            // Use a string ID to preserve the complete slot index.
            // const std::string slotId = std::to_string(i);
            // ImGui::PushID(slotId.c_str());
            // ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
            // const Item* item = inventory.itemAt(i);
            // GLuint texture = 0;
            // if (item && !item->thumbnail.empty()) {
            //     const auto path =
            //         std::filesystem::path(ReDox_ICONS_PATH) / item->thumbnail;
            //     auto [entry, inserted] = iconTextures_.try_emplace(path.string(), 0);
            //     if (inserted) {
            //         entry->second = loadIconTexture(path);
            //     }
            //     texture = entry->second;
            // }

            // bool clicked = false;
            // if (texture != 0) {
            //     clicked = ImGui::ImageButton(
            //         "ItemIcon", static_cast<ImTextureID>(texture), slotSize);
            // } else {
            //     clicked = ImGui::Button(item ? item->name.c_str() : "Empty", buttonSize);
            // }
            // // if (clicked && item) {
            // //     moveRequest = InventoryMoveRequest{&inventory, i, nullptr, 0};
            // // }

            // ////// STACKSIZE OVERLAY
            // if (item && item->isStackable()) {
            //     const std::string count = std::to_string(item->stackSize);
            //     const ImVec2 textSize = ImGui::CalcTextSize(count.c_str());
            //     const ImVec2 buttonMin = ImGui::GetItemRectMin();
            //     const ImVec2 buttonMax = ImGui::GetItemRectMax();

            //     constexpr float inset = 3.0f;

            //     const ImVec2 textPosition(
            //         buttonMax.x - textSize.x - inset,
            //         buttonMax.y - textSize.y - inset
            //     );

            //     ImDrawList* drawList = ImGui::GetWindowDrawList();

            //     // Keep the overlay inside this button.
            //     drawList->PushClipRect(buttonMin, buttonMax, true);

            //     drawList->AddText(
            //         ImVec2(textPosition.x + 1.0f, textPosition.y + 1.0f),
            //         IM_COL32(0, 0, 0, 255),
            //         count.c_str()
            //     );

            //     drawList->AddText(
            //         textPosition,
            //         IM_COL32(255, 255, 255, 255),
            //         count.c_str()
            //     );

            //     drawList->PopClipRect();
            // }
            // // Drag-and-drop source
            // if (item && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
            //     const InventoryDragPayload dragData{&inventory, i};
            //     ImGui::SetDragDropPayload("INVENTORY_SLOT", &dragData, sizeof(dragData));
            //     if (texture != 0) {
            //         ImGui::Image(
            //             static_cast<ImTextureID>(texture), slotSize);
            //         // ImGui::SameLine();
            //         ImGui::Text("%s", item->name.c_str());
            //     } else {
            //         // ImGui::Text("Empty Slot");
            //         ImGui::Text("%s", item->name.c_str());
            //     }
            //     ImGui::EndDragDropSource();
            // }

            // // Drag-and-drop target
            // if (ImGui::BeginDragDropTarget()) {
            //     if (const ImGuiPayload* payload = 
            //             ImGui::AcceptDragDropPayload("INVENTORY_SLOT")) {
            //         if (payload->DataSize == sizeof(InventoryDragPayload)) {
            //             const auto* dragData =
            //                 static_cast<const InventoryDragPayload*>(payload->Data);

            //             moveRequest = InventoryMoveRequest{
            //                 dragData->sourceInventory, dragData->sourceSlot,
            //                 &inventory, i
            //             };
            //         }
            //     }
            //     ImGui::EndDragDropTarget();
            // }
            const std::string slotId = std::to_string(i);
            if (const auto request = drawSlot(inventory, i, slotId.c_str())) {
                moveRequest = request;
            }
            // ImGui::PopStyleVar();
            // ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
    return moveRequest;
}



void InventoryWindow::cleanup() {
    for (const auto& [path, texture] : iconTextures_) {
        glDeleteTextures(1, &texture);
    }
    iconTextures_.clear();
}
