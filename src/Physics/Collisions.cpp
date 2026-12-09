#include <Collisions.h>
#include <Model.h>
#include <cmath>

bool checkOverlap(const AABB& playerAABB, const AABB& modelAABB) {
    return (playerAABB.min.x <= modelAABB.max.x && playerAABB.max.x >= modelAABB.min.x) &&
           (playerAABB.min.y <= modelAABB.max.y && playerAABB.max.y >= modelAABB.min.y) &&
           (playerAABB.min.z <= modelAABB.max.z && playerAABB.max.z >= modelAABB.min.z);
}

std::optional<glm::vec3> intersectRayTriangle(
    const glm::vec3& rayOrigin,
    const glm::vec3& rayDirection,
    const glm::vec3& v1,
    const glm::vec3& v2,
    const glm::vec3& v3
) {
    constexpr double EPSILON = 1e-8;

    const glm::vec3 e1 = v2 - v1;
    const glm::vec3 e2 = v3 - v1;

    const glm::vec3 pvec = glm::cross(rayDirection, e2);
    const double det = glm::dot(e1, pvec);

    if (std::abs(det) < EPSILON) {
        return std::nullopt;
    }

    const double inv_det = 1.0 / det;

    // Calculate distance from v0 to ray origin
    const glm::vec3 tvec = rayOrigin - v1;

    // Calculate u parameter and test bounds
    const double u = dot(tvec, pvec) * inv_det;
    if (u < 0.0 || u > 1.0) return std::nullopt;

    // Prepare to test v parameter
    const glm::vec3 qvec = glm::cross(tvec, e1);

    // Calculate v parameter and test bounds
    const double v = glm::dot(rayDirection, qvec) * inv_det;
    if (v < 0.0 || u + v > 1.0) return std::nullopt;

    // Calculate t, ray intersects triangle
    const double t = glm::dot(e2, qvec) * inv_det;

    // Ensure intersection is in front of the ray origin
    if (t > EPSILON) {
        return rayOrigin + rayDirection * static_cast<float>(t);
    }

    return std::nullopt;
}


// void resolveCollision(
//     glm::vec3& pos, 
//     glm::vec3& vel, 
//     float r, 
//     const AABB& box, 
//     float restitution = 0.8f
// ) {
//     // Find closest point on the AABB to the particle center
//     glm::vec3 closest = glm::clamp(pos, box.min, box.max);
//     glm::vec3 delta = pos - closest;
//     float distSq = glm::dot(delta, delta);

//     if (distSq < r * r && distSq > 1e-6f) {
//         float dist = std::sqrt(distSq);
//         glm::vec3 normal = delta / dist;

//         // Push particle out of the boundary
//         pos = closest + normal * r;

//         // Reflect velocity along the collision normal
//         float vn = glm::dot(vel, normal);
//         if (vn < 0.0f) {
//             vel -= (1.0f + restitution) * vn * normal;
//         }
//     }
// }
