#ifndef INVENTORYWINDOW_H
#define INVENTORYWINDOW_H
#include <Inventory.h>
#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <glad/gl.h>

class Inventory;

struct InventoryWindow {
std::optional<InventoryMoveRequest> window(
        Inventory& inventory, 
        const std::string& inventoryName,
        bool* open = nullptr
);
    std::optional<InventoryMoveRequest> drawContents(Inventory& inventory);
    void cleanup();

private:
    std::unordered_map<std::string, GLuint> iconTextures_;
};

#endif
