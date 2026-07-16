#include "transition.h"

#include <stdint.h>

uint16_t transition_ease_out(uint16_t progress) {
  if (progress >= TRANSITION_PROGRESS_MAX) return TRANSITION_PROGRESS_MAX;
  int32_t remaining = TRANSITION_PROGRESS_MAX - progress;
  int32_t cubic = remaining * remaining * remaining;
  return TRANSITION_PROGRESS_MAX - cubic / 1000000;
}

int transition_lerp(int from, int to, uint16_t progress) {
  if (!progress) return from;
  if (progress >= TRANSITION_PROGRESS_MAX) return to;
  int delta = to - from;
  int rounding = delta >= 0 ? TRANSITION_PROGRESS_MAX / 2 :
    -TRANSITION_PROGRESS_MAX / 2;
  return from + (delta * progress + rounding) / TRANSITION_PROGRESS_MAX;
}
