#ifndef INVENTORY_H
#define INVENTORY_H
#include <Item.h>
#include <iostream>
#include <array>
#include <vector>
#include <optional> 
#include <cstddef>
#include <unordered_map>
#include <map>

// template <std::size_t Capacity>

class Inventory {
public:
    // Inventory() : 
    explicit Inventory(std::size_t initialCapacity);
    bool addItem(const Item& item, std::optional<std::size_t> destinationSlot = std::nullopt);
    bool removeItem(std::size_t index);
    bool moveItem(std::size_t fromIndex, std::size_t toIndex);
    std::size_t slotCount() const;
    const Item* itemAt(std::size_t index) const;
    const std::vector<std::optional<Item>>& currentInventory() const {return slots_; }
    const Item* itemLookup(std::string_view name) const;
private:
    std::vector<std::optional<Item>> slots_{};
};

struct InventoryDragPayload {
    const Inventory* sourceInventory;
    std::size_t sourceSlot;
};

struct InventoryMoveRequest {
    const Inventory* sourceInventory;
    std::size_t sourceSlot;
    Inventory* destinationInventory;
    std::size_t destinationSlot;
};

struct Equipment {
    Inventory Head(std::size_t initialCapacity = 1);
    Inventory Torso(std::size_t initialCapacity = 1);
    Inventory LeftHand(std::size_t initialCapacity = 1);
    Inventory RightHand(std::size_t initialCapacity = 1);
    Inventory Legs(std::size_t initialCapacity = 1);
    Inventory Feet(std::size_t initialCapacity = 1);
};

#endif