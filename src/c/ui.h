#pragma once

#include <pebble.h>

#include "app_state.h"

void ui_init(void);
void ui_draw(GContext *ctx, const AppState *state, GRect bounds,
             int32_t now, MetricScreen previous_metric,
             uint16_t transition_progress);
