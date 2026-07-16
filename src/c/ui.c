#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "freshness.h"
#include "transition.h"

typedef struct {
  GFont tiny;
  GFont label;
  GFont body;
  GFont body_bold;
  GFont number;
  GFont score;
  GFont clock;
} UiFonts;

static UiFonts s_fonts;

static const GColor COLOR_BACKGROUND = { .argb = GColorBlackARGB8 };
static const GColor COLOR_TRACK = { .argb = GColorDarkGrayARGB8 };
static const GColor COLOR_MUTED = { .argb = GColorLightGrayARGB8 };
static const GColor COLOR_READINESS = { .argb = GColorScreaminGreenARGB8 };
static const GColor COLOR_SLEEP = { .argb = GColorBlueMoonARGB8 };
static const GColor COLOR_ACTIVITY = { .argb = GColorCyanARGB8 };
static const GColor COLOR_HEART = { .argb = GColorBrilliantRoseARGB8 };
static const GColor COLOR_STRESS = { .argb = GColorChromeYellowARGB8 };
static const GColor COLOR_RECOVERY = { .argb = GColorVividCeruleanARGB8 };
static const GColor COLOR_GOLD = { .argb = GColorYellowARGB8 };
static const GColor COLOR_AWAKE = { .argb = GColorSunsetOrangeARGB8 };
static const GColor COLOR_REM = { .argb = GColorTiffanyBlueARGB8 };
static const GColor COLOR_LIGHT = { .argb = GColorVividCeruleanARGB8 };
static const GColor COLOR_DEEP = { .argb = GColorIndigoARGB8 };

void ui_init(void) {
  s_fonts.tiny = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  s_fonts.label = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  s_fonts.body = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  s_fonts.body_bold = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  s_fonts.number = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_fonts.score = fonts_get_system_font(FONT_KEY_ROBOTO_BOLD_SUBSET_49);
  s_fonts.clock = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
}

static void draw_text(GContext *ctx, const char *text, GFont font,
                      GColor color, GRect rect, GTextAlignment alignment) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, font, rect,
                     GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void format_clock(int32_t timestamp, char *buffer, size_t size) {
  time_t value = timestamp;
  struct tm *local = localtime(&value);
  if (clock_is_24h_style()) {
    strftime(buffer, size, "%H:%M", local);
  } else {
    strftime(buffer, size, "%I:%M", local);
    if (buffer[0] == '0') memmove(buffer, buffer + 1, strlen(buffer));
  }
}

static void format_duration(int minutes, char *buffer, size_t size) {
  if (minutes <= 0) {
    snprintf(buffer, size, "--");
  } else if (minutes < 60) {
    snprintf(buffer, size, "%dm", minutes);
  } else {
    snprintf(buffer, size, "%dh %02dm", minutes / 60, minutes % 60);
  }
}

static const char *score_quality(int score) {
  if (score < 0) return "No data";
  if (score >= 85) return "Excellent";
  if (score >= 70) return "Good";
  if (score >= 60) return "Fair";
  return "Poor";
}

#ifdef PBL_ROUND
static const char *stress_summary_text(uint8_t summary) {
  switch (summary) {
    case STRESS_SUMMARY_RESTORED: return "Restored";
    case STRESS_SUMMARY_NORMAL: return "Normal";
    case STRESS_SUMMARY_STRESSFUL: return "Stressful";
    default: return "No summary";
  }
}
#endif

static const char *status_text(const AppState *state) {
  if (!state->phone_connected) return "Phone disconnected";
  switch (state->data_state) {
    case DATA_STATE_LOADING: return "Updating";
    case DATA_STATE_AUTH_REQUIRED: return "Reconnect in settings";
    case DATA_STATE_NO_DATA: return "No recent data";
    case DATA_STATE_API_ERROR:
      return state->has_data ? "Update failed · saved" : "Update failed";
    case DATA_STATE_NOT_CONNECTED: return "Connect in settings";
    case DATA_STATE_READY:
    default: return "";
  }
}

static int32_t current_day(int32_t now) {
  time_t timestamp = (time_t)now;
  struct tm *local = localtime(&timestamp);
  if (!local) return 0;
  return (local->tm_year + 1900) * 10000 +
         (local->tm_mon + 1) * 100 + local->tm_mday;
}

static int32_t metric_day(const AppState *state) {
  switch (state->metric) {
    case METRIC_READINESS: return state->summary.readiness_day;
    // Detailed sleep documents are dated to the night they began, so last
    // night's complete stages normally carry yesterday's date. The daily
    // sleep summary is the correct freshness signal for both sleep views.
    case METRIC_SLEEP: return state->summary.sleep_day;
    case METRIC_ACTIVITY: return state->summary.activity_day;
    case METRIC_HEART_RATE: return state->summary.heart_rate_day;
    case METRIC_STRESS: return state->summary.stress_day;
    default: return 0;
  }
}

static void format_footer(const AppState *state, int32_t now,
                          char *buffer, size_t size) {
  const char *status = status_text(state);
  if (status[0]) {
    snprintf(buffer, size, "%s", status);
    return;
  }
  Freshness freshness = freshness_classify(metric_day(state),
                                            current_day(now));
  if (freshness == FRESHNESS_MISSING) {
    snprintf(buffer, size, "No data today");
    return;
  }
  if (freshness == FRESHNESS_YESTERDAY) {
    snprintf(buffer, size, "%s", state->metric == METRIC_ACTIVITY ?
             "Yesterday · Waiting" : "Yesterday · Sync");
    return;
  }
  if (freshness == FRESHNESS_OLD) {
    snprintf(buffer, size, "Old data · Sync");
    return;
  }
  if (!state->summary.updated_at) {
    buffer[0] = '\0';
    return;
  }
  char time[8];
  format_clock(state->summary.updated_at, time, sizeof(time));
  snprintf(buffer, size, "Updated %s", time);
}

static void draw_current_time(GContext *ctx, GRect bounds, int32_t now) {
  char time[8];
  format_clock(now, time, sizeof(time));
  draw_text(ctx, time, s_fonts.clock, GColorWhite,
            GRect(0, bounds.size.h - 36, bounds.size.w, 30),
            GTextAlignmentCenter);
}

static void draw_footer(GContext *ctx, const AppState *state, GRect bounds,
                        int32_t now) {
  char footer[32];
  format_footer(state, now, footer, sizeof(footer));
  if (!footer[0]) return;
  GColor color = state->data_state == DATA_STATE_AUTH_REQUIRED ?
    COLOR_STRESS : COLOR_MUTED;
  draw_text(ctx, footer, s_fonts.tiny, color,
            GRect(8, bounds.size.h - 54, bounds.size.w - 16, 19),
            GTextAlignmentCenter);
}

static void draw_arc_degrees(GContext *ctx, GRect rect,
                             int start, int sweep, GColor color, int width) {
  if (sweep <= 0) return;
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  int first = sweep;
  if (start + first > 360) first = 360 - start;
  graphics_draw_arc(ctx, rect, GOvalScaleModeFitCircle,
                    DEG_TO_TRIGANGLE(start),
                    DEG_TO_TRIGANGLE(start + first));
  if (first < sweep)
    graphics_draw_arc(ctx, rect, GOvalScaleModeFitCircle,
                      DEG_TO_TRIGANGLE(0),
                      DEG_TO_TRIGANGLE(sweep - first));
}

static int primary_arc_width(void) {
  return PBL_IF_ROUND_ELSE(20, 16);
}

static GRect primary_ring(GRect bounds) {
  // The target hardware already provides a substantial black physical bezel,
  // so let the outer half of the stroke meet the display edge.
  int diameter = bounds.size.w - primary_arc_width();
  if (diameter > bounds.size.h - 8) diameter = bounds.size.h - 8;
  return GRect((bounds.size.w - diameter) / 2,
               (bounds.size.h - diameter) / 2,
               diameter, diameter);
}

static bool heart_range(const uint8_t *values, int count,
                        int *minimum, int *maximum);

static int metric_arc_sweep(const AppState *state, MetricScreen metric) {
  int score = -1;
  switch (metric) {
    case METRIC_READINESS:
      score = state->summary.readiness_score;
      break;
    case METRIC_SLEEP:
      score = state->summary.sleep_score;
      break;
    case METRIC_ACTIVITY:
      score = state->summary.activity_score;
      break;
    case METRIC_HEART_RATE: {
      int minimum, maximum;
      if (state->summary.heart_rate_bpm < 0 ||
          !heart_range(state->summary.heart_rate_history,
                       HEART_RATE_BUCKETS, &minimum, &maximum))
        return 0;
      int position = state->summary.heart_rate_bpm;
      if (position < minimum) position = minimum;
      if (position > maximum) position = maximum;
      return maximum == minimum ? 280 :
        280 * (position - minimum) / (maximum - minimum);
    }
    case METRIC_STRESS: {
      int stress = state->summary.stress_high_minutes;
      int total = stress + state->summary.recovery_high_minutes;
      return total ? 280 * stress / total : 0;
    }
    default:
      return 0;
  }
  return score < 0 ? 0 : 280 * score / 100;
}

static int metric_number(const AppState *state, MetricScreen metric,
                         int fallback) {
  int value = fallback;
  switch (metric) {
    case METRIC_READINESS:
      value = state->summary.readiness_score;
      break;
    case METRIC_SLEEP:
      value = state->summary.sleep_score;
      break;
    case METRIC_ACTIVITY:
      value = state->summary.activity_score;
      break;
    case METRIC_HEART_RATE:
      value = state->summary.heart_rate_bpm;
      break;
    case METRIC_STRESS:
    default:
      // A duration cannot transition meaningfully into a score or BPM.
      return fallback;
  }
  return value < 0 ? fallback : value;
}

static const GPathInfo CROWN_PATH_INFO = {
  .num_points = 7,
  .points = (GPoint []) {
    { 0, 3 }, { 4, 9 }, { 9, 1 }, { 14, 9 },
    { 18, 3 }, { 16, 14 }, { 2, 14 }
  }
};

static void draw_crown(GContext *ctx, GPoint origin) {
  graphics_context_set_fill_color(ctx, COLOR_GOLD);
  GPath *path = gpath_create(&CROWN_PATH_INFO);
  if (!path) return;
  gpath_move_to(path, origin);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

static void draw_score_quality(GContext *ctx, int center_x, int y,
                               int score, GColor accent) {
  const char *quality = score_quality(score);
  if (score < 85) {
    draw_text(ctx, quality, s_fonts.body_bold, accent,
              GRect(center_x - 75, y, 150, 25), GTextAlignmentCenter);
    return;
  }
  GSize text_size = graphics_text_layout_get_content_size(
    quality, s_fonts.body_bold, GRect(0, 0, 130, 25),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  const int crown_width = 19;
  const int gap = 5;
  int group_x = center_x - (text_size.w + crown_width + gap) / 2;
  draw_crown(ctx, GPoint(group_x, y + 2));
  draw_text(ctx, quality, s_fonts.body_bold, accent,
            GRect(group_x + crown_width + gap, y, text_size.w + 2, 25),
            GTextAlignmentLeft);
}

static void draw_header(GContext *ctx, GRect bounds, const char *title,
                        GColor color) {
  draw_text(ctx, title, s_fonts.label, color,
            GRect(PBL_IF_ROUND_ELSE(36, 8), PBL_IF_ROUND_ELSE(19, 7),
                  bounds.size.w - PBL_IF_ROUND_ELSE(72, 16), 22),
            GTextAlignmentCenter);
}

static void draw_primary_header(GContext *ctx, GRect bounds,
                                const char *title, GColor color) {
  draw_text(ctx, title, s_fonts.body_bold, color,
            GRect(PBL_IF_ROUND_ELSE(42, 14),
                  PBL_IF_ROUND_ELSE(30, 35),
                  bounds.size.w - PBL_IF_ROUND_ELSE(84, 28), 25),
            GTextAlignmentCenter);
}

static void draw_score_primary(GContext *ctx, const AppState *state,
                               GRect bounds, int score, const char *title,
                               const char *secondary, GColor accent,
                               int32_t now, MetricScreen previous_metric,
                               uint16_t transition_progress) {
  GRect ring = primary_ring(bounds);
  int arc_width = primary_arc_width();
  draw_arc_degrees(ctx, ring, 220, 280, COLOR_TRACK, arc_width);
  int target_sweep = score < 0 ? 0 : 280 * score / 100;
  int visible_sweep = transition_lerp(
    metric_arc_sweep(state, previous_metric), target_sweep,
    transition_progress);
  if (score >= 0)
    draw_arc_degrees(ctx, ring, 220, visible_sweep, accent, arc_width);
  draw_primary_header(ctx, bounds, title, accent);

  char value[8];
  int visible_score = transition_lerp(
    metric_number(state, previous_metric, score), score,
    transition_progress);
  snprintf(value, sizeof(value), score < 0 ? "--" : "%d", visible_score);
  draw_text(ctx, value, s_fonts.score, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(58, 55), bounds.size.w,
                  PBL_IF_ROUND_ELSE(62, 60)),
            GTextAlignmentCenter);
  draw_score_quality(ctx, bounds.size.w / 2,
                     PBL_IF_ROUND_ELSE(120, 112), score, accent);
  draw_text(ctx, secondary, s_fonts.clock, accent,
            GRect(18, PBL_IF_ROUND_ELSE(149, 139),
                  bounds.size.w - 36, 31),
            GTextAlignmentCenter);
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static bool heart_range(const uint8_t *values, int count,
                        int *minimum, int *maximum) {
  *minimum = 255;
  *maximum = 0;
  for (int index = 0; index < count; index++) {
    int value = values[index];
    if (!value) continue;
    if (value < *minimum) *minimum = value;
    if (value > *maximum) *maximum = value;
  }
  return *maximum > 0;
}

static void draw_heart_graph(GContext *ctx, const uint8_t *values,
                             GRect rect, bool labels) {
  int minimum, maximum;
  if (!heart_range(values, HEART_RATE_BUCKETS, &minimum, &maximum)) {
    draw_text(ctx, "No heart rate data", s_fonts.tiny, COLOR_MUTED, rect,
              GTextAlignmentCenter);
    return;
  }
  minimum -= 5;
  maximum += 5;
  if (maximum - minimum < 30) {
    int padding = (30 - (maximum - minimum)) / 2;
    minimum -= padding;
    maximum += 30 - (maximum - minimum);
  }
  graphics_context_set_stroke_color(ctx, COLOR_TRACK);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(rect.origin.x, rect.origin.y),
                     GPoint(rect.origin.x + rect.size.w, rect.origin.y));
  graphics_draw_line(ctx, GPoint(rect.origin.x, rect.origin.y + rect.size.h),
                     GPoint(rect.origin.x + rect.size.w,
                            rect.origin.y + rect.size.h));
  graphics_context_set_stroke_color(ctx, COLOR_HEART);
  graphics_context_set_stroke_width(ctx, 2);
  bool previous = false;
  GPoint last = GPointZero;
  for (int index = 0; index < HEART_RATE_BUCKETS; index++) {
    int value = values[index];
    if (!value) {
      previous = false;
      continue;
    }
    GPoint point = GPoint(
      rect.origin.x + index * (rect.size.w - 1) / (HEART_RATE_BUCKETS - 1),
      rect.origin.y + rect.size.h -
        (value - minimum) * rect.size.h / (maximum - minimum));
    if (previous) graphics_draw_line(ctx, last, point);
    last = point;
    previous = true;
  }
  if (labels) {
    char axis_value[8];
    snprintf(axis_value, sizeof(axis_value), "%d", maximum);
    draw_text(ctx, axis_value, s_fonts.tiny, COLOR_MUTED,
              GRect(rect.origin.x - 37, rect.origin.y - 8, 32, 18),
              GTextAlignmentRight);
    snprintf(axis_value, sizeof(axis_value), "%d", minimum);
    draw_text(ctx, axis_value, s_fonts.tiny, COLOR_MUTED,
              GRect(rect.origin.x - 37,
                    rect.origin.y + rect.size.h - 9, 32, 18),
              GTextAlignmentRight);
    draw_text(ctx, "BPM", s_fonts.tiny, COLOR_HEART,
              GRect(rect.origin.x - 38,
                    rect.origin.y + rect.size.h / 2 - 9, 34, 18),
              GTextAlignmentRight);
    draw_text(ctx, "00", s_fonts.tiny, COLOR_MUTED,
              GRect(rect.origin.x, rect.origin.y + rect.size.h, 25, 18),
              GTextAlignmentLeft);
    draw_text(ctx, "12", s_fonts.tiny, COLOR_MUTED,
              GRect(rect.origin.x + rect.size.w / 2 - 12,
                    rect.origin.y + rect.size.h, 24, 18),
              GTextAlignmentCenter);
    draw_text(ctx, "24", s_fonts.tiny, COLOR_MUTED,
              GRect(rect.origin.x + rect.size.w - 25,
                    rect.origin.y + rect.size.h, 25, 18),
              GTextAlignmentRight);
  }
}

static void draw_heart_primary(GContext *ctx, const AppState *state,
                               GRect bounds, int32_t now,
                               MetricScreen previous_metric,
                               uint16_t transition_progress) {
  GRect ring = primary_ring(bounds);
  int arc_width = primary_arc_width();
  draw_arc_degrees(ctx, ring, 220, 280, COLOR_TRACK, arc_width);
  int minimum, maximum;
  if (state->summary.heart_rate_bpm >= 0 &&
      heart_range(state->summary.heart_rate_history, HEART_RATE_BUCKETS,
                  &minimum, &maximum)) {
    int position = state->summary.heart_rate_bpm;
    if (position < minimum) position = minimum;
    if (position > maximum) position = maximum;
    int target_sweep = maximum == minimum ? 280 :
      280 * (position - minimum) / (maximum - minimum);
    int visible_sweep = transition_lerp(
      metric_arc_sweep(state, previous_metric), target_sweep,
      transition_progress);
    draw_arc_degrees(ctx, ring, 220, visible_sweep, COLOR_HEART, arc_width);
  }
  draw_primary_header(ctx, bounds, "Heart rate", COLOR_HEART);
  char value[12];
  int visible_bpm = transition_lerp(
    metric_number(state, previous_metric, state->summary.heart_rate_bpm),
    state->summary.heart_rate_bpm, transition_progress);
  snprintf(value, sizeof(value), state->summary.heart_rate_bpm < 0 ?
           "--" : "%d", visible_bpm);
  draw_text(ctx, value, s_fonts.score, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(57, 55), bounds.size.w,
                  PBL_IF_ROUND_ELSE(62, 60)),
            GTextAlignmentCenter);
  draw_text(ctx, "BPM", s_fonts.body_bold, COLOR_HEART,
            GRect(0, PBL_IF_ROUND_ELSE(113, 112), bounds.size.w, 25),
            GTextAlignmentCenter);
  draw_heart_graph(ctx, state->summary.heart_rate_history,
                   GRect(PBL_IF_ROUND_ELSE(45, 45),
                         PBL_IF_ROUND_ELSE(143, 139),
                         bounds.size.w - PBL_IF_ROUND_ELSE(90, 90),
                         PBL_IF_ROUND_ELSE(42, 30)), false);
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_stress_primary(GContext *ctx, const AppState *state,
                                GRect bounds, int32_t now,
                                MetricScreen previous_metric,
                                uint16_t transition_progress) {
  GRect ring = primary_ring(bounds);
  int arc_width = primary_arc_width();
  draw_arc_degrees(ctx, ring, 220, 280, COLOR_TRACK, arc_width);
  int stress = state->summary.stress_high_minutes;
  int recovery = state->summary.recovery_high_minutes;
  int total = stress + recovery;
  if (total) {
    // Compensate for the different ring radii and stroke widths so the
    // visible separator, including rounded caps, matches across platforms.
    const int gap = PBL_IF_ROUND_ELSE(12, 14);
    const int colored_sweep = 280 - gap;
    int target_split = colored_sweep * stress / total;
    int previous_split = metric_arc_sweep(state, previous_metric) *
      colored_sweep / 280;
    int visible_split = transition_lerp(previous_split, target_split,
                                        transition_progress);
    draw_arc_degrees(ctx, ring, 220, visible_split, COLOR_STRESS, arc_width);
    draw_arc_degrees(ctx, ring, (220 + visible_split + gap) % 360,
                     colored_sweep - visible_split, COLOR_RECOVERY, arc_width);
  }
  draw_primary_header(ctx, bounds, "Stress", COLOR_STRESS);
  char duration[16];
  format_duration(stress, duration, sizeof(duration));
  draw_text(ctx, duration, s_fonts.number, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(57, 57),
                  bounds.size.w, 40),
            GTextAlignmentCenter);
  draw_text(ctx, "High stress", s_fonts.body_bold, COLOR_STRESS,
            GRect(0, PBL_IF_ROUND_ELSE(92, 91),
                  bounds.size.w, 25),
            GTextAlignmentCenter);
  format_duration(recovery, duration, sizeof(duration));
  draw_text(ctx, duration, s_fonts.clock, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(120, 117),
                  bounds.size.w, 31),
            GTextAlignmentCenter);
  draw_text(ctx, "Recovery", s_fonts.body_bold, COLOR_RECOVERY,
            GRect(0, PBL_IF_ROUND_ELSE(147, 143),
                  bounds.size.w, 25),
            GTextAlignmentCenter);
#ifdef PBL_ROUND
  draw_text(ctx, stress_summary_text(state->summary.stress_summary),
            s_fonts.tiny, COLOR_MUTED, GRect(0, 171, bounds.size.w, 18),
            GTextAlignmentCenter);
#endif
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_score_bars(GContext *ctx, const uint8_t *values,
                            GRect rect, GColor color) {
  graphics_context_set_stroke_color(ctx, COLOR_TRACK);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(rect.origin.x, rect.origin.y + rect.size.h),
                     GPoint(rect.origin.x + rect.size.w,
                            rect.origin.y + rect.size.h));
  int slot = rect.size.w / HISTORY_DAYS;
  int bar_width = slot > 12 ? 9 : slot - 3;
  if (bar_width < 3) bar_width = 3;
  const int label_height = 17;
  const int plot_height = rect.size.h - label_height;
  for (int index = 0; index < HISTORY_DAYS; index++) {
    if (values[index] == SCORE_MISSING) continue;
    int height = values[index] * plot_height / 100;
    int x = rect.origin.x + index * slot + (slot - bar_width) / 2;
    graphics_context_set_fill_color(ctx,
      index == HISTORY_DAYS - 1 ? color : COLOR_MUTED);
    graphics_fill_rect(ctx,
      GRect(x, rect.origin.y + rect.size.h - height, bar_width, height),
      1, GCornersAll);
    char score[4];
    snprintf(score, sizeof(score), "%d", values[index]);
    draw_text(ctx, score, s_fonts.tiny,
              index == HISTORY_DAYS - 1 ? color : COLOR_MUTED,
              GRect(rect.origin.x + index * slot,
                    rect.origin.y + rect.size.h - height - label_height,
                    slot, label_height), GTextAlignmentCenter);
  }
}

static int average_scores(const uint8_t *values) {
  int total = 0;
  int count = 0;
  for (int index = 0; index < HISTORY_DAYS; index++) {
    if (values[index] == SCORE_MISSING) continue;
    total += values[index];
    count++;
  }
  return count ? (total + count / 2) / count : -1;
}

static int average_minutes(const uint16_t *values) {
  int total = 0;
  int count = 0;
  for (int index = 0; index < HISTORY_DAYS; index++) {
    if (!values[index]) continue;
    total += values[index];
    count++;
  }
  return count ? total / count : 0;
}

static void draw_score_history(GContext *ctx, const AppState *state,
                               GRect bounds, const char *title,
                               const uint8_t *values, GColor color,
                               bool show_sleep_average, int32_t now) {
  draw_header(ctx, bounds, title, color);
  GRect chart = GRect(PBL_IF_ROUND_ELSE(38, 23),
                      PBL_IF_ROUND_ELSE(58, 48),
                      bounds.size.w - PBL_IF_ROUND_ELSE(76, 46),
                      PBL_IF_ROUND_ELSE(112, 86));
  draw_score_bars(ctx, values, chart, color);
  draw_text(ctx, "7 days", s_fonts.tiny, COLOR_MUTED,
            GRect(0, chart.origin.y + chart.size.h + 2, bounds.size.w, 18),
            GTextAlignmentCenter);
  char value[32];
  if (show_sleep_average) {
    char duration[16];
    format_duration(average_minutes(state->summary.sleep_minutes_history),
                    duration, sizeof(duration));
    snprintf(value, sizeof(value), "Average sleep %s", duration);
  } else {
    int average = average_scores(values);
    if (average < 0) snprintf(value, sizeof(value), "Average score --");
    else snprintf(value, sizeof(value), "Average score %d", average);
  }
  draw_text(ctx, value, s_fonts.label, color,
            GRect(0, chart.origin.y + chart.size.h + 19,
                  bounds.size.w, 20), GTextAlignmentCenter);
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_stage_row(GContext *ctx, GRect bounds, int y,
                           const char *label, int minutes, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(PBL_IF_ROUND_ELSE(52, 24), y + 6, 8, 8),
                     0, GCornerNone);
  draw_text(ctx, label, s_fonts.body, COLOR_MUTED,
            GRect(PBL_IF_ROUND_ELSE(66, 38), y,
                  PBL_IF_ROUND_ELSE(76, 70), 22), GTextAlignmentLeft);
  char duration[16];
  format_duration(minutes, duration, sizeof(duration));
  draw_text(ctx, duration, s_fonts.body, GColorWhite,
            GRect(bounds.size.w - PBL_IF_ROUND_ELSE(112, 92), y,
                  PBL_IF_ROUND_ELSE(60, 68), 22), GTextAlignmentRight);
}

static void draw_sleep_stages(GContext *ctx, const AppState *state,
                              GRect bounds, int32_t now) {
  draw_header(ctx, bounds, "Sleep · Last night", COLOR_SLEEP);
  char duration[16];
  format_duration(state->summary.sleep_total_minutes,
                  duration, sizeof(duration));
  draw_text(ctx, duration, s_fonts.clock, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(43, 25), bounds.size.w, 31),
            GTextAlignmentCenter);
  draw_text(ctx, "Total sleep", s_fonts.tiny, COLOR_SLEEP,
            GRect(0, PBL_IF_ROUND_ELSE(70, 52), bounds.size.w, 18),
            GTextAlignmentCenter);
  int start_y = PBL_IF_ROUND_ELSE(91, 70);
  int row_height = PBL_IF_ROUND_ELSE(24, 22);
  draw_stage_row(ctx, bounds, start_y, "Awake",
                 state->summary.sleep_awake_minutes, COLOR_AWAKE);
  draw_stage_row(ctx, bounds, start_y + row_height, "REM",
                 state->summary.sleep_rem_minutes, COLOR_REM);
  draw_stage_row(ctx, bounds, start_y + row_height * 2, "Light",
                 state->summary.sleep_light_minutes, COLOR_LIGHT);
  draw_stage_row(ctx, bounds, start_y + row_height * 3, "Deep",
                 state->summary.sleep_deep_minutes, COLOR_DEEP);

  int parts[4] = { state->summary.sleep_awake_minutes,
                   state->summary.sleep_rem_minutes,
                   state->summary.sleep_light_minutes,
                   state->summary.sleep_deep_minutes };
  GColor colors[4] = { COLOR_AWAKE, COLOR_REM, COLOR_LIGHT, COLOR_DEEP };
  int total = parts[0] + parts[1] + parts[2] + parts[3];
  GRect bar = GRect(PBL_IF_ROUND_ELSE(45, 22),
                    bounds.size.h - PBL_IF_ROUND_ELSE(66, 64),
                    bounds.size.w - PBL_IF_ROUND_ELSE(90, 44),
                    PBL_IF_ROUND_ELSE(10, 7));
  int x = bar.origin.x;
  for (int index = 0; index < 4 && total; index++) {
    int width = index == 3 ? bar.origin.x + bar.size.w - x :
      parts[index] * bar.size.w / total;
    graphics_context_set_fill_color(ctx, colors[index]);
    graphics_fill_rect(ctx, GRect(x, bar.origin.y, width, bar.size.h),
                       0, GCornerNone);
    x += width;
  }
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_heart_detail(GContext *ctx, const AppState *state,
                              GRect bounds, int32_t now) {
  draw_header(ctx, bounds, "Heart rate · Today", COLOR_HEART);
  char value[24];
  snprintf(value, sizeof(value), state->summary.heart_rate_bpm < 0 ?
           "-- BPM" : "%d BPM", state->summary.heart_rate_bpm);
  draw_text(ctx, value, s_fonts.clock, GColorWhite,
            GRect(0, PBL_IF_ROUND_ELSE(43, 31), bounds.size.w, 31),
            GTextAlignmentCenter);
  draw_heart_graph(ctx, state->summary.heart_rate_history,
                   GRect(PBL_IF_ROUND_ELSE(45, 36),
                         PBL_IF_ROUND_ELSE(83, 73),
                         bounds.size.w - PBL_IF_ROUND_ELSE(70, 56),
                         PBL_IF_ROUND_ELSE(96, 78)), true);
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_stress_detail(GContext *ctx, const AppState *state,
                               GRect bounds, int32_t now) {
  draw_header(ctx, bounds, "Stress · 7 days", COLOR_STRESS);
  GRect chart = GRect(PBL_IF_ROUND_ELSE(38, 24),
                      PBL_IF_ROUND_ELSE(68, 50),
                      bounds.size.w - PBL_IF_ROUND_ELSE(76, 48),
                      PBL_IF_ROUND_ELSE(88, 75));
  draw_text(ctx, "Stress", s_fonts.tiny, COLOR_STRESS,
            GRect(chart.origin.x, chart.origin.y - 20,
                  chart.size.w / 2, 18), GTextAlignmentLeft);
  draw_text(ctx, "Recovery", s_fonts.tiny, COLOR_RECOVERY,
            GRect(chart.origin.x + chart.size.w / 2, chart.origin.y - 20,
                  chart.size.w / 2, 18), GTextAlignmentRight);
  int maximum = 1;
  for (int index = 0; index < HISTORY_DAYS; index++) {
    if (state->summary.stress_history[index] > maximum)
      maximum = state->summary.stress_history[index];
    if (state->summary.recovery_history[index] > maximum)
      maximum = state->summary.recovery_history[index];
  }
  int baseline = chart.origin.y + chart.size.h;
  graphics_context_set_stroke_color(ctx, COLOR_TRACK);
  graphics_draw_line(ctx, GPoint(chart.origin.x, baseline),
                     GPoint(chart.origin.x + chart.size.w, baseline));
  int slot = chart.size.w / HISTORY_DAYS;
  int bar_width = PBL_IF_ROUND_ELSE(6, 5);
  for (int index = 0; index < HISTORY_DAYS; index++) {
    int x = chart.origin.x + index * slot + slot / 2 - bar_width - 1;
    int high = state->summary.stress_history[index] *
      chart.size.h / maximum;
    int recovery = state->summary.recovery_history[index] *
      chart.size.h / maximum;
    graphics_context_set_fill_color(ctx, COLOR_STRESS);
    graphics_fill_rect(ctx, GRect(x, baseline - high, bar_width, high), 1,
                       GCornerNone);
    graphics_context_set_fill_color(ctx, COLOR_RECOVERY);
    graphics_fill_rect(ctx,
                       GRect(x + bar_width + 2, baseline - recovery,
                             bar_width, recovery), 1,
                       GCornerNone);
  }
  int half = bounds.size.w / 2;
  char stress_average[16];
  char recovery_average[16];
  format_duration(average_minutes(state->summary.stress_history),
                  stress_average, sizeof(stress_average));
  format_duration(average_minutes(state->summary.recovery_history),
                  recovery_average, sizeof(recovery_average));
  int averages_y = baseline + 5;
  draw_text(ctx, stress_average, s_fonts.body_bold, GColorWhite,
            GRect(0, averages_y, half, 24), GTextAlignmentCenter);
  draw_text(ctx, recovery_average, s_fonts.body_bold, GColorWhite,
            GRect(half, averages_y, half, 24), GTextAlignmentCenter);
  draw_text(ctx, "Average stress", s_fonts.tiny, COLOR_STRESS,
            GRect(0, averages_y + 23, half, 18), GTextAlignmentCenter);
  draw_text(ctx, "Average recovery", s_fonts.tiny, COLOR_RECOVERY,
            GRect(half, averages_y + 23, half, 18), GTextAlignmentCenter);
  draw_footer(ctx, state, bounds, now);
  draw_current_time(ctx, bounds, now);
}

static void draw_empty(GContext *ctx, const AppState *state,
                       GRect bounds, int32_t now) {
  draw_header(ctx, bounds, "RingView", COLOR_MUTED);
  const char *status = status_text(state);
  draw_text(ctx, status[0] ? status : "Waiting for data",
            s_fonts.body_bold,
            state->data_state == DATA_STATE_AUTH_REQUIRED ?
              COLOR_STRESS : GColorWhite,
            GRect(PBL_IF_ROUND_ELSE(35, 18), bounds.size.h / 2 - 28,
                  bounds.size.w - PBL_IF_ROUND_ELSE(70, 36), 56),
            GTextAlignmentCenter);
  draw_current_time(ctx, bounds, now);
}

static void draw_primary(GContext *ctx, const AppState *state,
                         GRect bounds, int32_t now,
                         MetricScreen previous_metric,
                         uint16_t transition_progress) {
  char secondary[24];
  switch (state->metric) {
    case METRIC_READINESS:
      if (state->summary.temperature_tenths == TEMPERATURE_MISSING) {
        snprintf(secondary, sizeof(secondary), "Temp --");
      } else {
        int value = state->summary.temperature_tenths;
        snprintf(secondary, sizeof(secondary), "Temp %s%d.%d C",
                 value >= 0 ? "+" : "-", value >= 0 ? value / 10 : -value / 10,
                 value >= 0 ? value % 10 : -value % 10);
      }
      draw_score_primary(ctx, state, bounds, state->summary.readiness_score,
                         "Readiness", secondary, COLOR_READINESS, now,
                         previous_metric, transition_progress);
      break;
    case METRIC_SLEEP:
      format_duration(state->summary.sleep_total_minutes,
                      secondary, sizeof(secondary));
      draw_score_primary(ctx, state, bounds, state->summary.sleep_score,
                         "Sleep", secondary, COLOR_SLEEP, now,
                         previous_metric, transition_progress);
      break;
    case METRIC_ACTIVITY:
      snprintf(secondary, sizeof(secondary), "%ld steps",
               (long)state->summary.steps);
      draw_score_primary(ctx, state, bounds, state->summary.activity_score,
                         "Activity", secondary, COLOR_ACTIVITY, now,
                         previous_metric, transition_progress);
      break;
    case METRIC_HEART_RATE:
      draw_heart_primary(ctx, state, bounds, now, previous_metric,
                         transition_progress);
      break;
    case METRIC_STRESS:
      draw_stress_primary(ctx, state, bounds, now, previous_metric,
                          transition_progress);
      break;
    default:
      break;
  }
}

static void draw_detail(GContext *ctx, const AppState *state,
                        GRect bounds, int32_t now) {
  switch (state->metric) {
    case METRIC_READINESS:
      draw_score_history(ctx, state, bounds, "Readiness · 7 days",
                         state->summary.readiness_history,
                         COLOR_READINESS, false, now);
      break;
    case METRIC_SLEEP:
      if (state->detail_page == 0)
        draw_sleep_stages(ctx, state, bounds, now);
      else
        draw_score_history(ctx, state, bounds, "Sleep · 7 days",
                           state->summary.sleep_history, COLOR_SLEEP,
                           true, now);
      break;
    case METRIC_ACTIVITY:
      draw_score_history(ctx, state, bounds, "Activity · 7 days",
                         state->summary.activity_history,
                         COLOR_ACTIVITY, false, now);
      break;
    case METRIC_HEART_RATE:
      draw_heart_detail(ctx, state, bounds, now);
      break;
    case METRIC_STRESS:
      draw_stress_detail(ctx, state, bounds, now);
      break;
    default:
      break;
  }
}

void ui_draw(GContext *ctx, const AppState *state, GRect bounds,
             int32_t now, MetricScreen previous_metric,
             uint16_t transition_progress) {
  graphics_context_set_fill_color(ctx, COLOR_BACKGROUND);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_antialiased(ctx, true);
  if (!state->has_data) {
    draw_empty(ctx, state, bounds, now);
    return;
  }
  if (state->detail_mode)
    draw_detail(ctx, state, bounds, now);
  else
    draw_primary(ctx, state, bounds, now, previous_metric,
                 transition_progress);
}
