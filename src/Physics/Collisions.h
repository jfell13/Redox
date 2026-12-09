#ifndef COLLISIONS_H
#define COLLISIONS_H
#include <Model.h>
#include <optional>

bool checkOverlap(const AABB& playerAABB, const AABB& modelAABB);

std::optional<glm::vec3> intersectRayTriangle(
    const glm::vec3& rayOrigin,
    const glm::vec3& rayDirection,
    const glm::vec3& v1,
    const glm::vec3& v2,
    const glm::vec3& v3
);

#endif