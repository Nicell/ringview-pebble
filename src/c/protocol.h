#pragma once

#include <stdbool.h>
#include <stdint.h>

#define HISTORY_DAYS 7
#define HEART_RATE_BUCKETS 48
#define SCORE_MISSING 255
#define TEMPERATURE_MISSING INT16_MIN

typedef enum {
  DATA_STATE_READY = 0,
  DATA_STATE_NOT_CONNECTED = 1,
  DATA_STATE_LOADING = 2,
  DATA_STATE_AUTH_REQUIRED = 3,
  DATA_STATE_NO_DATA = 4,
  DATA_STATE_API_ERROR = 5
} DataState;

typedef enum {
  STRESS_SUMMARY_UNKNOWN = 0,
  STRESS_SUMMARY_RESTORED = 1,
  STRESS_SUMMARY_NORMAL = 2,
  STRESS_SUMMARY_STRESSFUL = 3
} StressSummary;

typedef struct {
  int16_t sleep_score;
  int16_t readiness_score;
  int16_t activity_score;
  int16_t heart_rate_bpm;
  int16_t temperature_tenths;
  int32_t steps;
  uint16_t stress_high_minutes;
  uint16_t recovery_high_minutes;
  uint8_t stress_summary;
  uint16_t sleep_total_minutes;
  uint16_t sleep_awake_minutes;
  uint16_t sleep_rem_minutes;
  uint16_t sleep_light_minutes;
  uint16_t sleep_deep_minutes;
  uint8_t readiness_history[HISTORY_DAYS];
  uint8_t sleep_history[HISTORY_DAYS];
  uint8_t activity_history[HISTORY_DAYS];
  uint16_t sleep_minutes_history[HISTORY_DAYS];
  uint8_t heart_rate_history[HEART_RATE_BUCKETS];
  uint16_t stress_history[HISTORY_DAYS];
  uint16_t recovery_history[HISTORY_DAYS];
  int32_t updated_at;
  int32_t data_day;
  int32_t readiness_day;
  int32_t sleep_day;
  int32_t activity_day;
  int32_t heart_rate_day;
  int32_t stress_day;
  int32_t sleep_detail_day;
} SummaryData;

typedef struct {
  int32_t sleep_score;
  int32_t readiness_score;
  int32_t activity_score;
  int32_t heart_rate_bpm;
  int32_t temperature_tenths;
  int32_t steps;
  int32_t stress_high_minutes;
  int32_t recovery_high_minutes;
  int32_t stress_summary;
  int32_t sleep_total_minutes;
  int32_t sleep_awake_minutes;
  int32_t sleep_rem_minutes;
  int32_t sleep_light_minutes;
  int32_t sleep_deep_minutes;
  int32_t updated_at;
  int32_t data_day;
  int32_t readiness_day;
  int32_t sleep_day;
  int32_t activity_day;
  int32_t heart_rate_day;
  int32_t stress_day;
  int32_t sleep_detail_day;
  const char *readiness_history;
  const char *sleep_history;
  const char *activity_history;
  const char *sleep_minutes_history;
  const char *heart_rate_history;
  const char *stress_history;
  const char *recovery_history;
} ProtocolPayload;

typedef struct {
  uint32_t request_id;
  DataState state;
  bool has_data;
  SummaryData summary;
} CompanionResponse;

void protocol_summary_empty(SummaryData *summary);
bool protocol_score_valid(int32_t score);
bool protocol_summary_valid(const SummaryData *summary);
bool protocol_response_from_payload(uint32_t request_id, int32_t state,
                                    int32_t has_data,
                                    const ProtocolPayload *payload,
                                    CompanionResponse *response);
