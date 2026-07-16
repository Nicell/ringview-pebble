#include "app_state.h"

#include <string.h>

void app_state_init(AppState *state) {
  memset(state, 0, sizeof(*state));
  protocol_summary_empty(&state->summary);
  state->data_state = DATA_STATE_NOT_CONNECTED;
  state->metric = METRIC_READINESS;
}

void app_state_set_cached(AppState *state, const SummaryData *summary) {
  if (!state || !protocol_summary_valid(summary)) return;
  state->summary = *summary;
  state->has_data = true;
}

void app_state_set_phone_connected(AppState *state, bool connected) {
  if (!state) return;
  state->phone_connected = connected;
  if (!connected) state->active_request_id = 0;
}

void app_state_begin_request(AppState *state, uint32_t request_id) {
  if (!state || !request_id) return;
  state->active_request_id = request_id;
  state->data_state = DATA_STATE_LOADING;
}

void app_state_cancel_request(AppState *state) {
  if (state) state->active_request_id = 0;
}

void app_state_fail_request(AppState *state) {
  if (!state) return;
  state->active_request_id = 0;
  state->data_state = DATA_STATE_API_ERROR;
}

bool app_state_apply_response(AppState *state,
                              const CompanionResponse *response) {
  if (!state || !response || !state->active_request_id ||
      response->request_id != state->active_request_id)
    return false;

  state->active_request_id = 0;
  state->last_applied_request_id = response->request_id;
  state->data_state = response->state;

  if (response->state == DATA_STATE_NO_DATA ||
      (response->state == DATA_STATE_NOT_CONNECTED && !response->has_data)) {
    protocol_summary_empty(&state->summary);
    state->has_data = false;
  } else if (response->has_data &&
             (!state->has_data ||
              response->summary.updated_at >= state->summary.updated_at)) {
    state->summary = response->summary;
    state->has_data = true;
  }
  return true;
}

void app_state_move(AppState *state, int delta) {
  if (!state || !delta) return;
  if (state->detail_mode) {
    if (state->metric == METRIC_SLEEP)
      state->detail_page ^= 1;
    return;
  }
  int metric = (int)state->metric + (delta > 0 ? 1 : -1);
  if (metric < 0) metric = METRIC_COUNT - 1;
  if (metric >= METRIC_COUNT) metric = 0;
  state->metric = (MetricScreen)metric;
}

void app_state_select(AppState *state) {
  if (!state || state->detail_mode) return;
  state->detail_mode = true;
  state->detail_page = 0;
}

bool app_state_back(AppState *state) {
  if (!state || !state->detail_mode) return false;
  state->detail_mode = false;
  state->detail_page = 0;
  return true;
}
