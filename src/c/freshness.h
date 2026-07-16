#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  FRESHNESS_MISSING = 0,
  FRESHNESS_CURRENT,
  FRESHNESS_YESTERDAY,
  FRESHNESS_OLD
} Freshness;

bool freshness_day_valid(int32_t day);
int32_t freshness_previous_day(int32_t day);
Freshness freshness_classify(int32_t source_day, int32_t today);
