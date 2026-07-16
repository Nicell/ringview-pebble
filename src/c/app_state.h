#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "protocol.h"

typedef enum {
  METRIC_READINESS = 0,
  METRIC_SLEEP = 1,
  METRIC_ACTIVITY = 2,
  METRIC_HEART_RATE = 3,
  METRIC_STRESS = 4,
  METRIC_COUNT = 5
} MetricScreen;

typedef struct {
  SummaryData summary;
  DataState data_state;
  bool has_data;
  bool phone_connected;
  uint32_t active_request_id;
  uint32_t last_applied_request_id;
  MetricScreen metric;
  bool detail_mode;
  uint8_t detail_page;
} AppState;

void app_state_init(AppState *state);
void app_state_set_cached(AppState *state, const SummaryData *summary);
void app_state_set_phone_connected(AppState *state, bool connected);
void app_state_begin_request(AppState *state, uint32_t request_id);
void app_state_cancel_request(AppState *state);
void app_state_fail_request(AppState *state);
bool app_state_apply_response(AppState *state,
                              const CompanionResponse *response);
void app_state_move(AppState *state, int delta);
void app_state_select(AppState *state);
bool app_state_back(AppState *state);
