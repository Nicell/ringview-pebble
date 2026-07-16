#include <assert.h>
#include <stdio.h>

#include "app_state.h"
#include "freshness.h"
#include "navigation.h"
#include "protocol.h"
#include "transition.h"

#define SCORE_HISTORY "50515253545556"
#define MINUTE_HISTORY "01E001E001E001E001E001E001E0"
#define EMPTY_MINUTES "0000000000000000000000000000"
#define HEART_HISTORY \
  "4646464646464646" "4646464646464646" \
  "4646464646464646" "4646464646464646" \
  "4646464646464646" "4646464646464646"

static ProtocolPayload payload(int score, int32_t updated_at) {
  return (ProtocolPayload) {
    .sleep_score = score,
    .readiness_score = score - 1,
    .activity_score = score + 1,
    .heart_rate_bpm = 68,
    .temperature_tenths = 1,
    .steps = 8432,
    .stress_high_minutes = 134,
    .recovery_high_minutes = 68,
    .stress_summary = STRESS_SUMMARY_NORMAL,
    .sleep_total_minutes = 462,
    .sleep_awake_minutes = 32,
    .sleep_rem_minutes = 105,
    .sleep_light_minutes = 260,
    .sleep_deep_minutes = 97,
    .updated_at = updated_at,
    .data_day = 20260713,
    .readiness_day = 20260713,
    .sleep_day = 20260713,
    .activity_day = 20260713,
    .heart_rate_day = 20260713,
    .stress_day = 20260713,
    .sleep_detail_day = 20260713,
    .readiness_history = SCORE_HISTORY,
    .sleep_history = SCORE_HISTORY,
    .activity_history = SCORE_HISTORY,
    .sleep_minutes_history = MINUTE_HISTORY,
    .heart_rate_history = HEART_HISTORY,
    .stress_history = EMPTY_MINUTES,
    .recovery_history = EMPTY_MINUTES
  };
}

static CompanionResponse response(uint32_t request_id, DataState state,
                                  bool has_data, int score,
                                  int32_t updated_at) {
  CompanionResponse value;
  ProtocolPayload body = payload(score, updated_at);
  if (!has_data) {
    body = (ProtocolPayload) {
      .sleep_score = -1,
      .readiness_score = -1,
      .activity_score = -1,
      .heart_rate_bpm = -1,
      .temperature_tenths = TEMPERATURE_MISSING
    };
  }
  assert(protocol_response_from_payload(
    request_id, state, has_data ? 1 : 0, &body, &value));
  return value;
}

static void test_protocol_validation(void) {
  CompanionResponse value;
  ProtocolPayload body = payload(83, 1700000000);
  assert(protocol_response_from_payload(7, DATA_STATE_READY, 1,
                                        &body, &value));
  assert(value.request_id == 7);
  assert(value.summary.readiness_score == 82);
  assert(value.summary.heart_rate_history[0] == 70);
  assert(value.summary.sleep_minutes_history[0] == 480);
  assert(!protocol_response_from_payload(0, DATA_STATE_READY, 1,
                                         &body, &value));
  body.sleep_score = 101;
  assert(!protocol_response_from_payload(7, DATA_STATE_READY, 1,
                                         &body, &value));
  body = payload(83, 1700000000);
  body.readiness_day = 0;
  assert(!protocol_response_from_payload(7, DATA_STATE_READY, 1,
                                         &body, &value));
  body = payload(83, 1700000000);
  body.heart_rate_history = "BAD";
  assert(!protocol_response_from_payload(7, DATA_STATE_READY, 1,
                                         &body, &value));
  body = (ProtocolPayload) {0};
  assert(!protocol_response_from_payload(7, DATA_STATE_READY, 0,
                                         &body, &value));
  body = payload(83, 1700000000);
  assert(!protocol_response_from_payload(7, DATA_STATE_NO_DATA, 1,
                                         &body, &value));
}

static void test_request_correlation(void) {
  AppState state;
  app_state_init(&state);
  app_state_set_phone_connected(&state, true);
  app_state_begin_request(&state, 10);
  CompanionResponse old = response(9, DATA_STATE_READY, true, 80, 1000);
  assert(!app_state_apply_response(&state, &old));
  assert(state.active_request_id == 10);
  CompanionResponse current = response(10, DATA_STATE_READY, true, 80, 1000);
  assert(app_state_apply_response(&state, &current));
  assert(state.active_request_id == 0);
  assert(state.summary.sleep_score == 80);

  app_state_begin_request(&state, 11);
  assert(!app_state_apply_response(&state, &current));
  assert(state.active_request_id == 11);
  app_state_cancel_request(&state);
  assert(state.active_request_id == 0);
}

static void test_failure_retains_last_display(void) {
  AppState state;
  app_state_init(&state);
  app_state_begin_request(&state, 1);
  CompanionResponse good = response(1, DATA_STATE_READY, true, 70, 2000);
  assert(app_state_apply_response(&state, &good));

  app_state_begin_request(&state, 2);
  CompanionResponse failed = response(2, DATA_STATE_API_ERROR, false, 0, 0);
  assert(app_state_apply_response(&state, &failed));
  assert(state.data_state == DATA_STATE_API_ERROR);
  assert(state.has_data);
  assert(state.summary.sleep_score == 70);

  app_state_begin_request(&state, 3);
  CompanionResponse auth = response(3, DATA_STATE_AUTH_REQUIRED, false, 0, 0);
  assert(app_state_apply_response(&state, &auth));
  assert(state.has_data);
  assert(state.summary.updated_at == 2000);
}

static void test_no_data_clears_display(void) {
  AppState state;
  app_state_init(&state);
  SummaryData cached = response(1, DATA_STATE_READY, true, 90, 5000).summary;
  app_state_set_cached(&state, &cached);
  assert(state.has_data);
  app_state_begin_request(&state, 4);
  CompanionResponse empty = response(4, DATA_STATE_NO_DATA, false, 0, 0);
  assert(app_state_apply_response(&state, &empty));
  assert(!state.has_data);
  assert(state.summary.sleep_score == -1);
}

static void test_disconnected_account_clears_watch_cache(void) {
  AppState state;
  app_state_init(&state);
  SummaryData cached = response(1, DATA_STATE_READY, true, 90, 5000).summary;
  app_state_set_cached(&state, &cached);
  app_state_begin_request(&state, 5);
  CompanionResponse disconnected = response(
    5, DATA_STATE_NOT_CONNECTED, false, 0, 0);
  assert(app_state_apply_response(&state, &disconnected));
  assert(!state.has_data);
}

static void test_older_phone_cache_does_not_regress_watch(void) {
  AppState state;
  app_state_init(&state);
  SummaryData cached = response(1, DATA_STATE_READY, true, 90, 5000).summary;
  app_state_set_cached(&state, &cached);
  app_state_begin_request(&state, 8);
  CompanionResponse older = response(8, DATA_STATE_API_ERROR, true, 60, 4000);
  assert(app_state_apply_response(&state, &older));
  assert(state.summary.sleep_score == 90);
  assert(state.data_state == DATA_STATE_API_ERROR);
}

static void test_metric_navigation(void) {
  AppState state;
  app_state_init(&state);
  assert(state.metric == METRIC_READINESS);
  app_state_move(&state, -1);
  assert(state.metric == METRIC_STRESS);
  app_state_move(&state, 1);
  assert(state.metric == METRIC_READINESS);
  state.metric = METRIC_SLEEP;
  app_state_select(&state);
  assert(state.detail_mode && state.detail_page == 0);
  app_state_select(&state);
  assert(state.detail_mode && state.detail_page == 0);
  app_state_move(&state, 1);
  assert(state.detail_page == 1);
  assert(app_state_back(&state));
  assert(!state.detail_mode && state.detail_page == 0);
  assert(!app_state_back(&state));
}

static void test_transition_math(void) {
  assert(transition_ease_out(0) == 0);
  assert(transition_ease_out(TRANSITION_PROGRESS_MAX) ==
         TRANSITION_PROGRESS_MAX);
  assert(transition_ease_out(500) == 875);
  assert(transition_lerp(91, 78, 0) == 91);
  assert(transition_lerp(91, 78, 500) == 84);
  assert(transition_lerp(91, 78, TRANSITION_PROGRESS_MAX) == 78);
  assert(transition_lerp(78, 91, 500) == 85);
}

static void test_freshness(void) {
  assert(freshness_day_valid(20260714));
  assert(!freshness_day_valid(20260229));
  assert(freshness_day_valid(20240229));
  assert(freshness_previous_day(20260301) == 20260228);
  assert(freshness_previous_day(20240101) == 20231231);
  assert(freshness_classify(0, 20260714) == FRESHNESS_MISSING);
  assert(freshness_classify(20260714, 20260714) == FRESHNESS_CURRENT);
  assert(freshness_classify(20260713, 20260714) == FRESHNESS_YESTERDAY);
  assert(freshness_classify(20260712, 20260714) == FRESHNESS_OLD);
}

static void test_natural_swipe_navigation(void) {
  assert(navigation_action_for_swipe(40, 2, 30) == NAV_ACTION_BACK);
  assert(navigation_action_for_swipe(-40, 2, 30) == NAV_ACTION_SELECT);
  assert(navigation_action_for_swipe(2, -40, 30) == NAV_ACTION_DOWN);
  assert(navigation_action_for_swipe(2, 40, 30) == NAV_ACTION_UP);
  assert(navigation_action_for_swipe(20, 10, 30) == NAV_ACTION_NONE);
}

int main(void) {
  test_protocol_validation();
  test_request_correlation();
  test_failure_retains_last_display();
  test_no_data_clears_display();
  test_disconnected_account_clears_watch_cache();
  test_older_phone_cache_does_not_regress_watch();
  test_metric_navigation();
  test_transition_math();
  test_freshness();
  test_natural_swipe_navigation();
  puts("native tests passed");
  return 0;
}
