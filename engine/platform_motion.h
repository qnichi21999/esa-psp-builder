#ifndef PLATFORM_MOTION_H
#define PLATFORM_MOTION_H
#ifdef __cplusplus
extern "C" {
#endif

/* Coordinates are pixels. Speeds, acceleration and remainders use hundredths
   of a pixel per fixed tick. Supply nonnegative limits and step distances. */
typedef struct {
    int x, y, vx, vy, remainder_x, remainder_y, grounded;
} MotionBody;
typedef struct {
    int max_x, max_y, acceleration, friction, gravity;
    int step_height, floor_probe, top_only;
} MotionRules;
typedef struct {
    int left, right, drift_x, drift_y;
} MotionInput;
/* Each query sees a candidate position, with the last displacement for
   directional faces. A zero displacement asks about existing penetration. */
typedef int (*MotionQuery)(const void *, int x, int y, int dx, int dy);
typedef struct {
    const void *context;
    MotionQuery solid, platform;
} MotionWorld;

void motion_tick(MotionBody *, const MotionRules *, const MotionWorld *, MotionInput);
#ifdef __cplusplus
}
#endif
#endif
