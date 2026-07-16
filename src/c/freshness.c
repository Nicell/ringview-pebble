#include "freshness.h"

static bool leap_year(int year) {
  return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

static int days_in_month(int year, int month) {
  static const uint8_t s_days[] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
  };
  if (month < 1 || month > 12) return 0;
  return month == 2 && leap_year(year) ? 29 : s_days[month - 1];
}

bool freshness_day_valid(int32_t day) {
  int year = day / 10000;
  int month = (day / 100) % 100;
  int date = day % 100;
  return year >= 2020 && year <= 2100 && date >= 1 &&
         date <= days_in_month(year, month);
}

int32_t freshness_previous_day(int32_t day) {
  if (!freshness_day_valid(day)) return 0;
  int year = day / 10000;
  int month = (day / 100) % 100;
  int date = day % 100;
  if (--date < 1) {
    if (--month < 1) {
      year--;
      month = 12;
    }
    date = days_in_month(year, month);
  }
  return year * 10000 + month * 100 + date;
}

Freshness freshness_classify(int32_t source_day, int32_t today) {
  if (!freshness_day_valid(source_day)) return FRESHNESS_MISSING;
  if (source_day == today) return FRESHNESS_CURRENT;
  if (source_day == freshness_previous_day(today)) return FRESHNESS_YESTERDAY;
  return FRESHNESS_OLD;
}
