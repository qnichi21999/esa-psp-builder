#include "platform_motion.h"
#include <stdlib.h>

static int sign(int v) { return (v > 0) - (v < 0); }
static int limit(int v, int bound) {
    return v < -bound ? -bound : (v > bound ? bound : v);
}

void motion_tick(MotionBody *b, const MotionRules *r, const MotionWorld *w,
                 MotionInput input) {
    int direction = !!input.right - !!input.left;
    if (direction) {
        b->vx += direction * r->acceleration;
    } else if (b->vx) {
        b->vx -= sign(b->vx) * r->friction;
        if (abs(b->vx) <= r->friction) b->vx = 0;
    }
    b->vx = limit(b->vx, r->max_x);
    b->vy = limit(b->vy + r->gravity, r->max_y);
    int sx = b->vx + input.drift_x, sy = b->vy + input.drift_y;
    int dx = sign(sx), dy = sign(sy);
    b->remainder_x += abs(sx);
    b->remainder_y += abs(sy);
    const void *ctx = w->context;

    /* Exactly 100 stays pending. A blocked step consumes 100 even after
       clearing its axis, so the next tick can start at -100. */
    while (b->remainder_x > 100) {
        if (!w->solid(ctx, b->x, b->y, 0, 0)) b->x += dx;
        if (w->solid(ctx, b->x, b->y, dx, 0)) {
            int old_y = b->y;
            for (int i = 0; i < r->step_height; ++i) {
                --b->y;
                if (!w->solid(ctx, b->x, b->y, dx, 0)) break;
            }
            if (w->solid(ctx, b->x, b->y, dx, 0)) {
                b->y = old_y;
                b->x -= dx;
                b->vx = b->remainder_x = 0;
            }
        }
        b->remainder_x -= 100;
    }
    while (b->remainder_y > 100) {
        if (!w->solid(ctx, b->x, b->y, 0, 0)) {
            b->y += dy;
            b->grounded = 0;
        }
        if (w->solid(ctx, b->x, b->y, 0, dy)) {
            b->y -= dy;
            if (dy > 0) b->grounded = 1;
            b->vy = b->remainder_y = 0;
        }
        if (w->platform && w->platform(ctx, b->x, b->y, 0, dy) && dy > 0 &&
            (!r->top_only || !w->platform(ctx, b->x, b->y - 1, 0, -1))) {
            --b->y;
            b->grounded = 1;
            b->vy = b->remainder_y = 0;
        }
        b->remainder_y -= 100;
    }
    if (sy >= 0) {
        for (int i = 1; i <= r->floor_probe; ++i) {
            if (w->solid(ctx, b->x, b->y + i, 0, 1)) {
                b->y += i - 1;
                b->grounded = 1;
                break;
            }
        }
    }
}
