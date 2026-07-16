#include <pebble.h>

#include "app_state.h"
#include "navigation.h"
#include "protocol.generated.h"
#include "protocol.h"
#include "storage.h"
#include "transition.h"
#include "ui.h"

#define REFRESH_INTERVAL_MS (3 * 60 * 60 * 1000)
#define REQUEST_TIMEOUT_MS (20 * 1000)
#define STARTUP_DELAY_MS 500
#define TOUCH_SWIPE_MIN_PX 30
#define METRIC_TRANSITION_INTERVAL_MS 20
#define METRIC_TRANSITION_STEP 80

typedef enum {
  APP_WINDOW_OVERVIEW = 0,
  APP_WINDOW_DETAIL,
  APP_WINDOW_COUNT
} AppWindow;

typedef struct {
  bool detail;
} CanvasData;

static Window *s_windows[APP_WINDOW_COUNT];
static Layer *s_canvases[APP_WINDOW_COUNT];
static AppTimer *s_refresh_timer;
static AppTimer *s_timeout_timer;
static AppTimer *s_startup_timer;
static AppTimer *s_metric_transition_timer;
static AppState s_state;
static uint32_t s_next_request_id;
static GPoint s_touch_down;
static bool s_touch_active;
static uint16_t s_metric_transition_progress = TRANSITION_PROGRESS_MAX;
static MetricScreen s_metric_transition_from = METRIC_READINESS;

#ifdef RINGVIEW_SCREENSHOT_FIXTURE
static void load_screenshot_fixture(void) {
  SummaryData fixture = {
    .sleep_score = 88,
    .readiness_score = 91,
    .activity_score = 82,
    .heart_rate_bpm = 78,
    .temperature_tenths = -1,
    .steps = 8432,
    .stress_high_minutes = 134,
    .recovery_high_minutes = 68,
    .stress_summary = STRESS_SUMMARY_NORMAL,
    .sleep_total_minutes = 462,
    .sleep_awake_minutes = 32,
    .sleep_rem_minutes = 105,
    .sleep_light_minutes = 260,
    .sleep_deep_minutes = 97,
    .readiness_history = { 75, 76, 77, 78, 79, 80, 91 },
    .sleep_history = { 78, 80, 82, 84, 86, 83, 88 },
    .activity_history = { 70, 72, 74, 76, 78, 80, 82 },
    .sleep_minutes_history = { 450, 462, 472, 453, 480, 468, 462 },
    .heart_rate_history = {
      55, 54, 53, 52, 51, 52, 53, 54, 56, 58, 60, 62,
      65, 68, 72, 70, 66, 69, 75, 82, 88, 84, 77, 73,
      79, 86, 92, 96, 89, 83, 78, 81, 87, 91, 85, 80,
      76, 72, 74, 78, 75, 73, 76, 78, 0, 0, 0, 0
    },
    .stress_history = { 100, 120, 140, 150, 134, 125, 134 },
    .recovery_history = { 60, 70, 80, 60, 72, 79, 68 },
    .updated_at = 1784003480,
    .data_day = 20260713,
    .readiness_day = 20260713,
    .sleep_day = 20260713,
    .activity_day = 20260713,
    .heart_rate_day = 20260713,
    .stress_day = 20260713,
    .sleep_detail_day = 20260713
  };
  app_state_set_cached(&s_state, &fixture);
  s_state.data_state = DATA_STATE_READY;
  s_state.phone_connected = true;
}
#endif

static void mark_dirty(void) {
  for (int index = 0; index < APP_WINDOW_COUNT; index++) {
    if (s_canvases[index]) layer_mark_dirty(s_canvases[index]);
  }
}

static void cancel_timer(AppTimer **timer) {
  if (!*timer) return;
  app_timer_cancel(*timer);
  *timer = NULL;
}

static void request_data(void);

static void metric_transition_callback(void *context) {
  (void)context;
  s_metric_transition_timer = NULL;
  int next = s_metric_transition_progress + METRIC_TRANSITION_STEP;
  s_metric_transition_progress = next >= TRANSITION_PROGRESS_MAX ?
    TRANSITION_PROGRESS_MAX : (uint16_t)next;
  if (s_canvases[APP_WINDOW_OVERVIEW])
    layer_mark_dirty(s_canvases[APP_WINDOW_OVERVIEW]);
  if (s_metric_transition_progress < TRANSITION_PROGRESS_MAX)
    s_metric_transition_timer = app_timer_register(
      METRIC_TRANSITION_INTERVAL_MS, metric_transition_callback, NULL);
}

static void start_metric_transition(MetricScreen previous_metric) {
  cancel_timer(&s_metric_transition_timer);
  s_metric_transition_from = previous_metric;
  s_metric_transition_progress = 0;
  if (s_canvases[APP_WINDOW_OVERVIEW])
    layer_mark_dirty(s_canvases[APP_WINDOW_OVERVIEW]);
  s_metric_transition_timer = app_timer_register(
    METRIC_TRANSITION_INTERVAL_MS, metric_transition_callback, NULL);
}

static void refresh_callback(void *context) {
  (void)context;
  s_refresh_timer = NULL;
  request_data();
  s_refresh_timer = app_timer_register(REFRESH_INTERVAL_MS,
                                       refresh_callback, NULL);
}

static void schedule_refresh(void) {
  cancel_timer(&s_refresh_timer);
  s_refresh_timer = app_timer_register(REFRESH_INTERVAL_MS,
                                       refresh_callback, NULL);
}

static void timeout_callback(void *context) {
  (void)context;
  s_timeout_timer = NULL;
  if (!s_state.active_request_id) return;
  app_state_fail_request(&s_state);
  mark_dirty();
}

static void request_data(void) {
  if (!s_state.phone_connected || s_state.active_request_id) return;
  DictionaryIterator *iterator = NULL;
  if (app_message_outbox_begin(&iterator) != APP_MSG_OK || !iterator) {
    app_state_fail_request(&s_state);
    mark_dirty();
    return;
  }
  s_next_request_id++;
  if (!s_next_request_id) s_next_request_id++;
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Request %lu", (unsigned long)s_next_request_id);
  app_state_begin_request(&s_state, s_next_request_id);
  dict_write_uint32(iterator, PROTOCOL_REQUEST_ID, s_next_request_id);
  dict_write_end(iterator);
  if (app_message_outbox_send() != APP_MSG_OK) {
    app_state_fail_request(&s_state);
  } else {
    // The delayed startup request is only a fallback for a missed PKJS ready
    // signal. Once any request is successfully queued, it must not cause a
    // second fetch after a fast response completes.
    cancel_timer(&s_startup_timer);
    cancel_timer(&s_timeout_timer);
    s_timeout_timer = app_timer_register(REQUEST_TIMEOUT_MS,
                                         timeout_callback, NULL);
  }
  mark_dirty();
}

static int32_t tuple_value(DictionaryIterator *iterator, uint32_t key,
                           int32_t fallback) {
  Tuple *tuple = dict_find(iterator, key);
  return tuple ? tuple->value->int32 : fallback;
}

static const char *tuple_string(DictionaryIterator *iterator, uint32_t key) {
  Tuple *tuple = dict_find(iterator, key);
  return tuple && tuple->type == TUPLE_CSTRING ? tuple->value->cstring : "";
}

static void inbox_received(DictionaryIterator *iterator, void *context) {
  (void)context;
  Tuple *ready = dict_find(iterator, PROTOCOL_READY);
  if (ready) {
    if (ready->value->int32 > 1 && s_state.active_request_id) {
      cancel_timer(&s_timeout_timer);
      app_state_cancel_request(&s_state);
    }
    if (!s_state.active_request_id) request_data();
  }
  Tuple *request_tuple = dict_find(iterator, PROTOCOL_REQUEST_ID);
  Tuple *state_tuple = dict_find(iterator, PROTOCOL_STATE);
  if (request_tuple && state_tuple) {
    CompanionResponse response;
    ProtocolPayload payload = {
      .sleep_score = tuple_value(iterator, PROTOCOL_SLEEP_SCORE, -1),
      .readiness_score = tuple_value(iterator, PROTOCOL_READINESS_SCORE, -1),
      .activity_score = tuple_value(iterator, PROTOCOL_ACTIVITY_SCORE, -1),
      .heart_rate_bpm = tuple_value(iterator, PROTOCOL_HEART_RATE_BPM, -1),
      .temperature_tenths = tuple_value(
        iterator, PROTOCOL_TEMPERATURE_TENTHS, TEMPERATURE_MISSING),
      .steps = tuple_value(iterator, PROTOCOL_STEPS, 0),
      .stress_high_minutes = tuple_value(
        iterator, PROTOCOL_STRESS_HIGH_MINUTES, 0),
      .recovery_high_minutes = tuple_value(
        iterator, PROTOCOL_RECOVERY_HIGH_MINUTES, 0),
      .stress_summary = tuple_value(iterator, PROTOCOL_STRESS_SUMMARY, 0),
      .sleep_total_minutes = tuple_value(
        iterator, PROTOCOL_SLEEP_TOTAL_MINUTES, 0),
      .sleep_awake_minutes = tuple_value(
        iterator, PROTOCOL_SLEEP_AWAKE_MINUTES, 0),
      .sleep_rem_minutes = tuple_value(
        iterator, PROTOCOL_SLEEP_REM_MINUTES, 0),
      .sleep_light_minutes = tuple_value(
        iterator, PROTOCOL_SLEEP_LIGHT_MINUTES, 0),
      .sleep_deep_minutes = tuple_value(
        iterator, PROTOCOL_SLEEP_DEEP_MINUTES, 0),
      .updated_at = tuple_value(iterator, PROTOCOL_UPDATED_AT, 0),
      .data_day = tuple_value(iterator, PROTOCOL_DATA_DAY, 0),
      .readiness_day = tuple_value(iterator, PROTOCOL_READINESS_DAY, 0),
      .sleep_day = tuple_value(iterator, PROTOCOL_SLEEP_DAY, 0),
      .activity_day = tuple_value(iterator, PROTOCOL_ACTIVITY_DAY, 0),
      .heart_rate_day = tuple_value(iterator, PROTOCOL_HEART_RATE_DAY, 0),
      .stress_day = tuple_value(iterator, PROTOCOL_STRESS_DAY, 0),
      .sleep_detail_day = tuple_value(
        iterator, PROTOCOL_SLEEP_DETAIL_DAY, 0),
      .readiness_history = tuple_string(iterator, PROTOCOL_READINESS_HISTORY),
      .sleep_history = tuple_string(iterator, PROTOCOL_SLEEP_HISTORY),
      .activity_history = tuple_string(iterator, PROTOCOL_ACTIVITY_HISTORY),
      .sleep_minutes_history = tuple_string(
        iterator, PROTOCOL_SLEEP_MINUTES_HISTORY),
      .heart_rate_history = tuple_string(
        iterator, PROTOCOL_HEART_RATE_HISTORY),
      .stress_history = tuple_string(iterator, PROTOCOL_STRESS_HISTORY),
      .recovery_history = tuple_string(iterator, PROTOCOL_RECOVERY_HISTORY)
    };
    bool decoded = protocol_response_from_payload(
      request_tuple->value->uint32, state_tuple->value->int32,
      tuple_value(iterator, PROTOCOL_HAS_DATA, 0), &payload, &response);
    bool applied = decoded && app_state_apply_response(&s_state, &response);
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Response %lu decoded=%d applied=%d active=%lu",
            (unsigned long)request_tuple->value->uint32, decoded, applied,
            (unsigned long)s_state.active_request_id);
    if (applied) {
      cancel_timer(&s_timeout_timer);
      if (s_state.has_data) storage_save_summary(&s_state.summary);
      else if (s_state.data_state == DATA_STATE_NO_DATA ||
               s_state.data_state == DATA_STATE_NOT_CONNECTED)
        storage_delete_summary();
      schedule_refresh();
      mark_dirty();
    }
  }
}

static void outbox_failed(DictionaryIterator *iterator,
                          AppMessageResult reason, void *context) {
  (void)reason;
  (void)context;
  Tuple *request = dict_find(iterator, PROTOCOL_REQUEST_ID);
  if (!request || request->value->uint32 != s_state.active_request_id) return;
  cancel_timer(&s_timeout_timer);
  app_state_fail_request(&s_state);
  mark_dirty();
}

static void connection_changed(bool connected) {
  app_state_set_phone_connected(&s_state, connected);
  if (connected) request_data();
  else cancel_timer(&s_timeout_timer);
  mark_dirty();
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  (void)tick_time;
  (void)units_changed;
  mark_dirty();
}

static void navigate_move(int delta) {
  MetricScreen previous = s_state.metric;
  app_state_move(&s_state, delta);
  if (!s_state.detail_mode && s_state.metric != previous)
    start_metric_transition(previous);
  else
    mark_dirty();
}

static void navigate_select(void) {
  if (s_state.detail_mode) return;
  app_state_select(&s_state);
  mark_dirty();
  window_stack_push(s_windows[APP_WINDOW_DETAIL], true);
}

static void navigate_back(void) {
  if (app_state_back(&s_state)) mark_dirty();
  window_stack_pop(true);
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  navigate_move(-1);
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  navigate_move(1);
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  navigate_select();
}

static void back_click(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  navigate_back();
}

static void touch_handler(const TouchEvent *event, void *context) {
  (void)context;
  if (event->type == TouchEvent_Touchdown) {
    s_touch_down = GPoint(event->x, event->y);
    s_touch_active = true;
    return;
  }
  if (event->type != TouchEvent_Liftoff || !s_touch_active) return;

  s_touch_active = false;
  NavigationAction action = navigation_action_for_swipe(
    event->x - s_touch_down.x, event->y - s_touch_down.y,
    TOUCH_SWIPE_MIN_PX);
  switch (action) {
    case NAV_ACTION_UP:
      navigate_move(-1);
      break;
    case NAV_ACTION_DOWN:
      navigate_move(1);
      break;
    case NAV_ACTION_SELECT:
      navigate_select();
      break;
    case NAV_ACTION_BACK:
      navigate_back();
      break;
    case NAV_ACTION_NONE:
    default:
      break;
  }
}

static void click_config_provider(void *context) {
  (void)context;
  window_single_click_subscribe(BUTTON_ID_UP, up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

static void startup_callback(void *context) {
  (void)context;
  s_startup_timer = NULL;
  request_data();
}

static void canvas_update(Layer *layer, GContext *ctx) {
  CanvasData *data = layer_get_data(layer);
  AppState render_state = s_state;
  render_state.detail_mode = data->detail;
  uint16_t reveal = data->detail ? TRANSITION_PROGRESS_MAX :
    transition_ease_out(s_metric_transition_progress);
  MetricScreen previous_metric = data->detail ? s_state.metric :
    s_metric_transition_from;
  ui_draw(ctx, &render_state, layer_get_bounds(layer), (int32_t)time(NULL),
          previous_metric, reveal);
}

static void init(void) {
  app_state_init(&s_state);
#ifdef RINGVIEW_SCREENSHOT_FIXTURE
  load_screenshot_fixture();
#else
  SummaryData cached;
  if (storage_load_summary(&cached)) app_state_set_cached(&s_state, &cached);
  app_state_set_phone_connected(&s_state,
                                connection_service_peek_pebble_app_connection());
#endif
  ui_init();

  for (int index = 0; index < APP_WINDOW_COUNT; index++) {
    s_windows[index] = window_create();
    window_set_background_color(s_windows[index], GColorBlack);
    window_set_click_config_provider(s_windows[index], click_config_provider);
    Layer *root = window_get_root_layer(s_windows[index]);
    s_canvases[index] = layer_create_with_data(
      layer_get_bounds(root), sizeof(CanvasData));
    CanvasData *data = layer_get_data(s_canvases[index]);
    data->detail = index == APP_WINDOW_DETAIL;
    layer_set_update_proc(s_canvases[index], canvas_update);
    layer_add_child(root, s_canvases[index]);
  }
  window_stack_push(s_windows[APP_WINDOW_OVERVIEW], true);
  touch_service_subscribe(touch_handler, NULL);

#ifndef RINGVIEW_SCREENSHOT_FIXTURE
  app_message_register_inbox_received(inbox_received);
  app_message_register_outbox_failed(outbox_failed);
  app_message_open(1024, 32);
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = connection_changed
  });
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  schedule_refresh();
  s_startup_timer = app_timer_register(STARTUP_DELAY_MS,
                                       startup_callback, NULL);
#endif
}

static void deinit(void) {
  touch_service_unsubscribe();
  cancel_timer(&s_metric_transition_timer);
#ifndef RINGVIEW_SCREENSHOT_FIXTURE
  cancel_timer(&s_startup_timer);
  cancel_timer(&s_timeout_timer);
  cancel_timer(&s_refresh_timer);
  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  app_message_deregister_callbacks();
#endif
  for (int index = 0; index < APP_WINDOW_COUNT; index++) {
    layer_destroy(s_canvases[index]);
    window_destroy(s_windows[index]);
  }
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
