#pragma once

#include <stdint.h>

#define TRANSITION_PROGRESS_MAX 1000

uint16_t transition_ease_out(uint16_t progress);
int transition_lerp(int from, int to, uint16_t progress);
