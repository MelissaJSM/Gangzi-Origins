#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace cd_finale {
// RSDKv3 stage entities use 16.16 positions. Only the defeated ship's X changes.
struct Entity {
    std::int32_t x, y, values[8], scale, rotation, animationTimer, animationSpeed;
    std::uint8_t type, property, state, priority, drawOrder, direction, ink, alpha;
    std::uint8_t animation, previousAnimation, frame;
};
static_assert(sizeof(Entity) == 0x44 && offsetof(Entity, type) == 0x38 &&
              offsetof(Entity, animation) == 0x40);

inline void finishExit(Entity* ship, int screenPitch) {
    constexpr int pixel = 1 << 16;
    constexpr int center = 3840 * pixel;
    constexpr int speed = 0x14000;
    constexpr int cutoff = center + (124 + 128) * pixel;
    constexpr int amyStart = center - 220 * pixel;
    // 64 of Amy's walking ticks clear both the 72px hull and the face.
    // Stop within the active-object margin so the ship still runs its cutscene.
    constexpr int travel = 64 * speed;
    if (screenPitch != 432 || ship->type != 57 || ship->state != 105 ||
        ship->animation != 3 || ship->values[1] != speed ||
        ship[1].values[5] != center + 124 * pixel || ship[1].values[6] != center ||
        ship[2].values[0] != 2 || ship[3].x != center || ship[4].type != 61 ||
        ship[4].x < amyStart || ship[4].x > center + 128 * pixel ||
        ship->x <= cutoff || ship->x > cutoff + speed + travel)
        return;

    // The native ship can cross the boundary on any quarter-pixel phase.
    // Amy starts walking at the same speed on the tick the script releases her.
    const int crossing = cutoff + 1 + (ship->x - cutoff - 1) % speed;
    const int advance = (std::min)(ship[4].x - amyStart, travel);
    ship->x = (std::max)(ship->x, crossing + advance);
}
}
