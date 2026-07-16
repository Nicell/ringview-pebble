#include "protocol.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "freshness.h"

void protocol_summary_empty(SummaryData *summary) {
  if (!summary) return;
  memset(summary, 0, sizeof(*summary));
  summary->sleep_score = -1;
  summary->readiness_score = -1;
  summary->activity_score = -1;
  summary->heart_rate_bpm = -1;
  summary->temperature_tenths = TEMPERATURE_MISSING;
  memset(summary->readiness_history, SCORE_MISSING, HISTORY_DAYS);
  memset(summary->sleep_history, SCORE_MISSING, HISTORY_DAYS);
  memset(summary->activity_history, SCORE_MISSING, HISTORY_DAYS);
}

bool protocol_score_valid(int32_t score) {
  return score >= -1 && score <= 100;
}

static bool day_valid(int32_t day) {
  return !day || freshness_day_valid(day);
}

static int hex_value(char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  return -1;
}

static bool decode_bytes(const char *text, uint8_t *values, int count,
                         bool scores, bool heart_rate) {
  if (!text || (int)strlen(text) != count * 2) return false;
  for (int index = 0; index < count; index++) {
    int high = hex_value(text[index * 2]);
    int low = hex_value(text[index * 2 + 1]);
    if (high < 0 || low < 0) return false;
    int value = high * 16 + low;
    if ((scores && value != SCORE_MISSING && value > 100) ||
        (heart_rate && value && (value < 20 || value > 240)))
      return false;
    values[index] = (uint8_t)value;
  }
  return true;
}

static bool decode_words(const char *text, uint16_t *values, int count) {
  if (!text || (int)strlen(text) != count * 4) return false;
  for (int index = 0; index < count; index++) {
    int value = 0;
    for (int nibble = 0; nibble < 4; nibble++) {
      int part = hex_value(text[index * 4 + nibble]);
      if (part < 0) return false;
      value = value * 16 + part;
    }
    if (value > 1440) return false;
    values[index] = (uint16_t)value;
  }
  return true;
}

bool protocol_summary_valid(const SummaryData *summary) {
  if (!summary || !protocol_score_valid(summary->sleep_score) ||
      !protocol_score_valid(summary->readiness_score) ||
      !protocol_score_valid(summary->activity_score) ||
      (summary->heart_rate_bpm != -1 &&
       (summary->heart_rate_bpm < 20 || summary->heart_rate_bpm > 240)) ||
      (summary->temperature_tenths != TEMPERATURE_MISSING &&
       (summary->temperature_tenths < -500 ||
        summary->temperature_tenths > 500)) ||
      summary->steps < 0 || summary->steps > 10000000 ||
      summary->stress_high_minutes > 1440 ||
      summary->recovery_high_minutes > 1440 ||
      summary->stress_summary > STRESS_SUMMARY_STRESSFUL ||
      summary->sleep_total_minutes > 1440 ||
      summary->sleep_awake_minutes > 1440 ||
      summary->sleep_rem_minutes > 1440 ||
      summary->sleep_light_minutes > 1440 ||
      summary->sleep_deep_minutes > 1440 ||
      summary->updated_at <= 0 || !day_valid(summary->data_day) ||
      !summary->data_day || !day_valid(summary->readiness_day) ||
      !day_valid(summary->sleep_day) || !day_valid(summary->activity_day) ||
      !day_valid(summary->heart_rate_day) ||
      !day_valid(summary->stress_day) ||
      !day_valid(summary->sleep_detail_day) ||
      (summary->readiness_score >= 0 && !summary->readiness_day) ||
      (summary->sleep_score >= 0 && !summary->sleep_day) ||
      (summary->activity_score >= 0 && !summary->activity_day) ||
      (summary->heart_rate_bpm >= 0 && !summary->heart_rate_day))
    return false;
  if (summary->sleep_score < 0 && summary->readiness_score < 0 &&
      summary->activity_score < 0)
    return false;
  for (int index = 0; index < HISTORY_DAYS; index++) {
    if ((summary->readiness_history[index] != SCORE_MISSING &&
         summary->readiness_history[index] > 100) ||
        (summary->sleep_history[index] != SCORE_MISSING &&
         summary->sleep_history[index] > 100) ||
        (summary->activity_history[index] != SCORE_MISSING &&
         summary->activity_history[index] > 100) ||
        summary->sleep_minutes_history[index] > 1440 ||
        summary->stress_history[index] > 1440 ||
        summary->recovery_history[index] > 1440)
      return false;
  }
  for (int index = 0; index < HEART_RATE_BUCKETS; index++) {
    uint8_t value = summary->heart_rate_history[index];
    if (value && (value < 20 || value > 240)) return false;
  }
  return true;
}

bool protocol_response_from_payload(uint32_t request_id, int32_t state,
                                    int32_t has_data,
                                    const ProtocolPayload *payload,
                                    CompanionResponse *response) {
  if (!response || !payload || !request_id || state < DATA_STATE_READY ||
      state > DATA_STATE_API_ERROR || (has_data != 0 && has_data != 1))
    return false;

  SummaryData summary;
  protocol_summary_empty(&summary);
  if (has_data) {
    if (!protocol_score_valid(payload->sleep_score) ||
        !protocol_score_valid(payload->readiness_score) ||
        !protocol_score_valid(payload->activity_score) ||
        (payload->heart_rate_bpm != -1 &&
         (payload->heart_rate_bpm < 20 || payload->heart_rate_bpm > 240)) ||
        (payload->temperature_tenths != TEMPERATURE_MISSING &&
         (payload->temperature_tenths < -500 ||
          payload->temperature_tenths > 500)) ||
        payload->steps < 0 || payload->steps > 10000000 ||
        payload->stress_high_minutes < 0 ||
        payload->stress_high_minutes > 1440 ||
        payload->recovery_high_minutes < 0 ||
        payload->recovery_high_minutes > 1440 ||
        payload->stress_summary < STRESS_SUMMARY_UNKNOWN ||
        payload->stress_summary > STRESS_SUMMARY_STRESSFUL ||
        payload->sleep_total_minutes < 0 ||
        payload->sleep_total_minutes > 1440 ||
        payload->sleep_awake_minutes < 0 ||
        payload->sleep_awake_minutes > 1440 ||
        payload->sleep_rem_minutes < 0 || payload->sleep_rem_minutes > 1440 ||
        payload->sleep_light_minutes < 0 ||
        payload->sleep_light_minutes > 1440 ||
        payload->sleep_deep_minutes < 0 ||
        payload->sleep_deep_minutes > 1440 || payload->updated_at <= 0 ||
        !day_valid(payload->data_day) || !payload->data_day ||
        !day_valid(payload->readiness_day) ||
        !day_valid(payload->sleep_day) || !day_valid(payload->activity_day) ||
        !day_valid(payload->heart_rate_day) ||
        !day_valid(payload->stress_day) ||
        !day_valid(payload->sleep_detail_day))
      return false;

    summary.sleep_score = (int16_t)payload->sleep_score;
    summary.readiness_score = (int16_t)payload->readiness_score;
    summary.activity_score = (int16_t)payload->activity_score;
    summary.heart_rate_bpm = (int16_t)payload->heart_rate_bpm;
    summary.temperature_tenths = (int16_t)payload->temperature_tenths;
    summary.steps = payload->steps;
    summary.stress_high_minutes = (uint16_t)payload->stress_high_minutes;
    summary.recovery_high_minutes = (uint16_t)payload->recovery_high_minutes;
    summary.stress_summary = (uint8_t)payload->stress_summary;
    summary.sleep_total_minutes = (uint16_t)payload->sleep_total_minutes;
    summary.sleep_awake_minutes = (uint16_t)payload->sleep_awake_minutes;
    summary.sleep_rem_minutes = (uint16_t)payload->sleep_rem_minutes;
    summary.sleep_light_minutes = (uint16_t)payload->sleep_light_minutes;
    summary.sleep_deep_minutes = (uint16_t)payload->sleep_deep_minutes;
    summary.updated_at = payload->updated_at;
    summary.data_day = payload->data_day;
    summary.readiness_day = payload->readiness_day;
    summary.sleep_day = payload->sleep_day;
    summary.activity_day = payload->activity_day;
    summary.heart_rate_day = payload->heart_rate_day;
    summary.stress_day = payload->stress_day;
    summary.sleep_detail_day = payload->sleep_detail_day;
    if (!decode_bytes(payload->readiness_history,
                      summary.readiness_history, HISTORY_DAYS, true, false) ||
        !decode_bytes(payload->sleep_history, summary.sleep_history,
                      HISTORY_DAYS, true, false) ||
        !decode_bytes(payload->activity_history, summary.activity_history,
                      HISTORY_DAYS, true, false) ||
        !decode_words(payload->sleep_minutes_history,
                      summary.sleep_minutes_history, HISTORY_DAYS) ||
        !decode_bytes(payload->heart_rate_history,
                      summary.heart_rate_history, HEART_RATE_BUCKETS,
                      false, true) ||
        !decode_words(payload->stress_history, summary.stress_history,
                      HISTORY_DAYS) ||
        !decode_words(payload->recovery_history, summary.recovery_history,
                      HISTORY_DAYS) || !protocol_summary_valid(&summary))
      return false;
  } else if (state == DATA_STATE_READY) {
    return false;
  }

  *response = (CompanionResponse) {
    .request_id = request_id,
    .state = (DataState)state,
    .has_data = has_data != 0,
    .summary = summary
  };
  return !(state == DATA_STATE_NO_DATA && has_data);
}
