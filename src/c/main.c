#include <pebble.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define SCREEN_W PBL_DISPLAY_WIDTH
#define SCREEN_H PBL_DISPLAY_HEIGHT

#if defined(PBL_HEALTH) && (defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_DIORITE))
  #define HAS_HR_SENSOR 1
#else
  #define HAS_HR_SENSOR 0
#endif

#if defined(_PBL_API_EXISTS_speaker_play_notes)
  #define HAS_SPEAKER 1
#else
  #define HAS_SPEAKER 0
#endif

// Timing constants (ms)
#define HR_MEASURE_TIMEOUT_MS  20000
#define HR_BLINK_INTERVAL_MS     400
#define HR_RESULT_HOLD_SEC        60
#define HR_CONFIRM_TOLERANCE_BPM   5

// Haptic / audio step timings (ms)
#define SHOW_FIRST_DELAY_MS      220
#define SHOW_MINUTE_DELAY_MS     950
#define ZERO_HOLD_DELAY_MS       950
#define GAP_AFTER_HUNDRED_MS     650
#define GAP_AFTER_TEN_MS         600
#define GAP_AFTER_ONE_MS         550
#define GROUP_PAUSE_MS           250
#define FINISH_HOLD_MS           450

#define SPEAKER_VOLUME            85

#if defined(PBL_ROUND)
  #define ZONE_SPLIT_Y ((SCREEN_H / 2) + 4)
#else
  #define ZONE_SPLIT_Y ((SCREEN_H * 56) / 100)
#endif

typedef enum {
  DISPLAY_NORMAL = 0,
  DISPLAY_ZOOM_HOUR,
  DISPLAY_ZOOM_MINUTE,
  DISPLAY_ZOOM_HR,
  DISPLAY_ZOOM_HR_EMPTY,
  DISPLAY_ZOOM_BATTERY,
} DisplayMode;

typedef enum {
  STEP_SHOW_HOUR = 0,
  STEP_SHOW_MINUTE,
  STEP_SHOW_HR,
  STEP_SHOW_BATTERY,
  STEP_HUNDRED,
  STEP_TEN,
  STEP_ONE,
  STEP_GROUP_PAUSE,
  STEP_FINISH,
} VibeStepType;

#define MAX_VIBE_STEPS 48

// Haptic patterns (durations in ms: ON, OFF, ON, ...)
static const uint32_t PAT_LAUNCH[]     = { 45 };
#if HAS_HR_SENSOR
static const uint32_t PAT_HR_START[]   = { 45, 55, 45 };
static const uint32_t PAT_HR_TIMEOUT[] = { 60, 50, 60, 50, 320 };
#endif
static const uint32_t PAT_HUNDRED[]    = { 90, 65, 90, 65, 90 };
static const uint32_t PAT_TEN[]        = { 95, 75, 95 };
static const uint32_t PAT_ONE[]        = { 115 };
static const uint32_t PAT_CANCEL[]     = { 80, 70, 80, 70, 260 };

// Speaker note patterns (MIDI notes: 69=A4, 74=D5, 76=E5, 79=G5, 81=A5, 83=B5; 0=rest)
#if HAS_SPEAKER
static const SpeakerNote NOTES_MODE_BEEP[] = {
  { .midi_note = 83, .waveform = SpeakerWaveformTriangle, .duration_ms = 75, .velocity = 0, .reserved = 0 },
};
static const SpeakerNote NOTES_HUNDRED[] = {
  { .midi_note = 69, .waveform = SpeakerWaveformTriangle, .duration_ms = 85, .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 60, .velocity = 0, .reserved = 0 },
  { .midi_note = 69, .waveform = SpeakerWaveformTriangle, .duration_ms = 85, .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 60, .velocity = 0, .reserved = 0 },
  { .midi_note = 69, .waveform = SpeakerWaveformTriangle, .duration_ms = 85, .velocity = 0, .reserved = 0 },
};
static const SpeakerNote NOTES_TEN[] = {
  { .midi_note = 74, .waveform = SpeakerWaveformTriangle, .duration_ms = 90, .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 70, .velocity = 0, .reserved = 0 },
  { .midi_note = 74, .waveform = SpeakerWaveformTriangle, .duration_ms = 90, .velocity = 0, .reserved = 0 },
};
static const SpeakerNote NOTES_ONE[] = {
  { .midi_note = 81, .waveform = SpeakerWaveformTriangle, .duration_ms = 100, .velocity = 0, .reserved = 0 },
};
static const SpeakerNote NOTES_CANCEL[] = {
  { .midi_note = 74, .waveform = SpeakerWaveformTriangle, .duration_ms = 70,  .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 40,  .velocity = 0, .reserved = 0 },
  { .midi_note = 67, .waveform = SpeakerWaveformTriangle, .duration_ms = 140, .velocity = 0, .reserved = 0 },
};
#if HAS_HR_SENSOR
static const SpeakerNote NOTES_HR_START[] = {
  { .midi_note = 76, .waveform = SpeakerWaveformTriangle, .duration_ms = 45, .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 45, .velocity = 0, .reserved = 0 },
  { .midi_note = 81, .waveform = SpeakerWaveformTriangle, .duration_ms = 45, .velocity = 0, .reserved = 0 },
};
static const SpeakerNote NOTES_HR_TIMEOUT[] = {
  { .midi_note = 79, .waveform = SpeakerWaveformTriangle, .duration_ms = 60,  .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 50,  .velocity = 0, .reserved = 0 },
  { .midi_note = 74, .waveform = SpeakerWaveformTriangle, .duration_ms = 60,  .velocity = 0, .reserved = 0 },
  { .midi_note = 0,  .waveform = SpeakerWaveformTriangle, .duration_ms = 50,  .velocity = 0, .reserved = 0 },
  { .midi_note = 67, .waveform = SpeakerWaveformTriangle, .duration_ms = 220, .velocity = 0, .reserved = 0 },
};
#endif
#endif

// UI state
static Window *s_window;
static Layer *s_canvas;

static GFont s_font_time;
#if HAS_HR_SENSOR
static GFont s_font_hr;
#else
static GFont s_font_bat;
#endif

static DisplayMode s_display_mode = DISPLAY_NORMAL;
static bool s_flash_active = false;
static GColor s_flash_color;
static AppTimer *s_flash_timer = NULL;

// Output mode (false = vibration [default], true = speaker beep; auto-resets after readout)
#if HAS_SPEAKER
static bool s_sound_mode = false;
#endif

// Time state
static int s_hour_display = 0;
static int s_minute_display = 0;
static int s_readout_hour = 0;
static int s_readout_minute = 0;
#if HAS_HR_SENSOR
static int s_readout_hr = 0;
#else
static int s_bat_percent = 0;
static bool s_bat_charging = false;
static int s_readout_bat = 0;
#endif

// Readout sequencer state
static VibeStepType s_steps[MAX_VIBE_STEPS];
static int s_step_count = 0;
static int s_step_index = 0;
static bool s_vibrating = false;
static AppTimer *s_step_timer = NULL;

// Heart rate state
#if HAS_HR_SENSOR
static bool s_health_subscribed = false;
static int s_hr = -1;
static bool s_hr_measuring = false;
static HealthValue s_hr_raw_at_start = 0;
static HealthValue s_hr_candidate = 0;
static int s_hr_same_count = 0;
static uint64_t s_hr_measure_start_ms = 0;
static time_t s_hr_measured_at = 0;
static bool s_hr_blink_dim = false;
static AppTimer *s_hr_measure_timer = NULL;
static AppTimer *s_hr_blink_timer = NULL;

static void start_hr_readout(int bpm);

static uint64_t now_ms(void) {
  time_t sec;
  uint16_t ms;
  time_ms(&sec, &ms);
  return (uint64_t)sec * 1000ULL + (uint64_t)ms;
}
#endif

static uint32_t pattern_total_ms(const uint32_t *segments, uint32_t count) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < count; i++) {
    total += segments[i];
  }
  return total;
}

#if HAS_SPEAKER
static uint32_t notes_total_ms(const SpeakerNote *notes, uint32_t count) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < count; i++) {
    total += notes[i].duration_ms;
  }
  return total;
}
#endif

static void flash_end_cb(void *context) {
  s_flash_timer = NULL;
  s_flash_active = false;
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void trigger_flash(GColor color, uint32_t duration_ms) {
  if (s_flash_timer) {
    app_timer_cancel(s_flash_timer);
    s_flash_timer = NULL;
  }
  s_flash_active = true;
  s_flash_color = color;
  if (s_canvas) layer_mark_dirty(s_canvas);
  s_flash_timer = app_timer_register(duration_ms > 40 ? duration_ms : 40, flash_end_cb, NULL);
}

static void play_vibe_pattern(const uint32_t *segments, uint32_t count, GColor flash_color, bool wake_light) {
  vibes_cancel();
  VibePattern pat = {
    .durations = segments,
    .num_segments = count,
  };
  vibes_enqueue_custom_pattern(pat);
  if (wake_light) {
    light_enable_interaction();
  }
  trigger_flash(flash_color, pattern_total_ms(segments, count));
}

#if HAS_SPEAKER
static void play_sound_notes(const SpeakerNote *notes, uint32_t count, GColor flash_color, bool wake_light) {
  speaker_stop();
  speaker_play_notes(notes, count, SPEAKER_VOLUME);
  if (wake_light) {
    light_enable_interaction();
  }
  trigger_flash(flash_color, notes_total_ms(notes, count));
}

static void reset_sound_mode(void) {
  if (s_sound_mode) {
    s_sound_mode = false;
    if (s_canvas) layer_mark_dirty(s_canvas);
  }
}
#endif

static void update_time_values(const struct tm *tick_time) {
  int h = tick_time->tm_hour;
  if (!clock_is_24h_style()) {
    h = h % 12;
    if (h == 0) h = 12;
  }
  s_hour_display = h;
  s_minute_display = tick_time->tm_min;
}

// ============================================================================
// Heart Rate management (emery / HRM platforms)
// ============================================================================
#if HAS_HR_SENSOR
static void restore_system_hr(void) {
  if (health_service_set_heart_rate_sample_period(0)) {
    APP_LOG(APP_LOG_LEVEL_INFO, "HR sampling restored to system default");
  } else {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Failed to restore HR sampling to system default");
  }
}

static void stop_hr_blink(void) {
  if (s_hr_blink_timer) {
    app_timer_cancel(s_hr_blink_timer);
    s_hr_blink_timer = NULL;
  }
  s_hr_blink_dim = false;
}

static void hr_blink_cb(void *context) {
  s_hr_blink_timer = NULL;
  if (!s_hr_measuring) {
    s_hr_blink_dim = false;
    return;
  }
  s_hr_blink_dim = !s_hr_blink_dim;
  if (s_canvas) layer_mark_dirty(s_canvas);
  s_hr_blink_timer = app_timer_register(HR_BLINK_INTERVAL_MS, hr_blink_cb, NULL);
}

static void stop_hr_measurement(void) {
  if (s_hr_measure_timer) {
    app_timer_cancel(s_hr_measure_timer);
    s_hr_measure_timer = NULL;
  }
  stop_hr_blink();
  if (s_hr_measuring) {
    s_hr_measuring = false;
    restore_system_hr();
    if (s_canvas) layer_mark_dirty(s_canvas);
  }
}

static void refresh_stored_hr(void) {
  time_t now = time(NULL);
  if (s_hr_measuring) return;
  if (s_hr_measured_at > 0 && (now - s_hr_measured_at) < HR_RESULT_HOLD_SEC) return;

  HealthValue val = 0;
  HealthServiceAccessibilityMask mask =
      health_service_metric_accessible(HealthMetricHeartRateBPM, now, now);
  if (mask & HealthServiceAccessibilityMaskAvailable) {
    val = health_service_peek_current_value(HealthMetricHeartRateBPM);
  }
  if (val <= 0) {
    HealthServiceAccessibilityMask raw_mask =
        health_service_metric_accessible(HealthMetricHeartRateRawBPM, now, now);
    if (raw_mask & HealthServiceAccessibilityMaskAvailable) {
      val = health_service_peek_current_value(HealthMetricHeartRateRawBPM);
    }
  }
  if (val > 0) {
    s_hr = (int)val;
  }
}

static void hr_measure_timeout_cb(void *context) {
  s_hr_measure_timer = NULL;
  stop_hr_blink();
  if (s_hr_measuring) {
    s_hr_measuring = false;
    restore_system_hr();
    refresh_stored_hr();
#if HAS_SPEAKER
    if (s_sound_mode) {
      play_sound_notes(NOTES_HR_TIMEOUT, ARRAY_LENGTH(NOTES_HR_TIMEOUT),
                       PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), false);
      reset_sound_mode();
    } else
#endif
    {
      play_vibe_pattern(PAT_HR_TIMEOUT, ARRAY_LENGTH(PAT_HR_TIMEOUT),
                        PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), false);
    }
    APP_LOG(APP_LOG_LEVEL_INFO, "HR measurement timed out after 20s");
    if (s_canvas) layer_mark_dirty(s_canvas);
  }
}

static bool start_hr_measurement(void) {
  if (!s_health_subscribed) return false;
  stop_hr_measurement();

  s_hr_raw_at_start = health_service_peek_current_value(HealthMetricHeartRateRawBPM);
  s_hr_candidate = 0;
  s_hr_same_count = 0;
  s_hr_measure_start_ms = now_ms();

  if (!health_service_set_heart_rate_sample_period(1)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "HR sample period(1) declined");
    return false;
  }

  s_hr_measuring = true;
  s_hr_measure_timer = app_timer_register(HR_MEASURE_TIMEOUT_MS, hr_measure_timeout_cb, NULL);
  if (!s_hr_measure_timer) {
    s_hr_measuring = false;
    restore_system_hr();
    return false;
  }

  s_hr_blink_dim = false;
  s_hr_blink_timer = app_timer_register(HR_BLINK_INTERVAL_MS, hr_blink_cb, NULL);
  APP_LOG(APP_LOG_LEVEL_INFO, "HR live measurement started (raw_at_start=%d)", (int)s_hr_raw_at_start);
  if (s_canvas) layer_mark_dirty(s_canvas);
  return true;
}

static void health_handler(HealthEventType event, void *context) {
  if (event == HealthEventHeartRateUpdate && s_hr_measuring) {
    HealthValue raw = health_service_peek_current_value(HealthMetricHeartRateRawBPM);
    if (raw <= 0) {
      raw = health_service_peek_current_value(HealthMetricHeartRateBPM);
    }
    uint64_t elapsed = now_ms() - s_hr_measure_start_ms;
    APP_LOG(APP_LOG_LEVEL_DEBUG, "HR update: raw=%d elapsed=%u", (int)raw, (unsigned)elapsed);

    if (raw > 0) {
      bool accepted = false;
      if (raw != s_hr_raw_at_start) {
        if ((s_hr_candidate > 0 && abs((int)raw - (int)s_hr_candidate) <= HR_CONFIRM_TOLERANCE_BPM) ||
            elapsed >= 3000) {
          accepted = true;
        } else {
          s_hr_candidate = raw;
        }
      } else if (elapsed >= 2000) {
        s_hr_same_count++;
        if (s_hr_same_count >= 2 || elapsed >= 4000) {
          accepted = true;
        }
      }

      if (accepted) {
        s_hr = (int)raw;
        s_hr_measured_at = time(NULL);
        stop_hr_measurement();  // Restore factory HR sample period immediately
        start_hr_readout(s_hr); // Immediately dictate fresh HR
        return;
      }
    }
  }

  refresh_stored_hr();
  if (s_canvas) layer_mark_dirty(s_canvas);
}
#endif

// ============================================================================
// Haptic / Speaker Readout Sequencer
// ============================================================================
static void push_step(VibeStepType step) {
  if (s_step_count < MAX_VIBE_STEPS) {
    s_steps[s_step_count++] = step;
  }
}

static void push_number_steps(int number) {
  if (number <= 0) return;
  int hundreds = number / 100;
  int tens = (number % 100) / 10;
  int ones = number % 10;
  for (int i = 0; i < hundreds; i++) {
    push_step(STEP_HUNDRED);
  }
  if (hundreds > 0 && (tens > 0 || ones > 0)) {
    push_step(STEP_GROUP_PAUSE);
  }
  for (int i = 0; i < tens; i++) {
    push_step(STEP_TEN);
  }
  if (tens > 0 && ones > 0) {
    push_step(STEP_GROUP_PAUSE);
  }
  for (int i = 0; i < ones; i++) {
    push_step(STEP_ONE);
  }
}

static void stop_readout_timers(void) {
  if (s_step_timer) {
    app_timer_cancel(s_step_timer);
    s_step_timer = NULL;
  }
  vibes_cancel();
#if HAS_SPEAKER
  speaker_stop();
#endif
}

static void return_to_normal_cb(void *context) {
  s_step_timer = NULL;
  s_vibrating = false;
  s_display_mode = DISPLAY_NORMAL;
#if HAS_SPEAKER
  reset_sound_mode();
#endif
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void cancel_readout(bool play_cancel_cue) {
  stop_readout_timers();
  s_vibrating = false;
  s_step_count = 0;
  s_step_index = 0;
  s_display_mode = DISPLAY_NORMAL;

  if (play_cancel_cue) {
#if HAS_SPEAKER
    if (s_sound_mode) {
      play_sound_notes(NOTES_CANCEL, ARRAY_LENGTH(NOTES_CANCEL),
                       PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    } else
#endif
    {
      play_vibe_pattern(PAT_CANCEL, ARRAY_LENGTH(PAT_CANCEL),
                        PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    }
  }
#if HAS_SPEAKER
  reset_sound_mode();
#endif
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void run_next_step(void *context);

static void schedule_next_step(uint32_t delay_ms) {
  if (s_step_timer) {
    app_timer_cancel(s_step_timer);
  }
  s_step_timer = app_timer_register(delay_ms, run_next_step, NULL);
}

#if !HAS_HR_SENSOR
static void battery_handler(BatteryChargeState state) {
  s_bat_percent = state.charge_percent;
  s_bat_charging = state.is_charging || state.is_plugged;
  if (s_canvas) layer_mark_dirty(s_canvas);
}
#endif

static GColor current_readout_flash_color(bool is_ten) {
#if defined(PBL_COLOR)
  switch (s_display_mode) {
    case DISPLAY_ZOOM_HOUR:
      return is_ten ? GColorPurple : GColorBlue;
    case DISPLAY_ZOOM_MINUTE:
      return is_ten ? GColorIslamicGreen : GColorMidnightGreen;
    case DISPLAY_ZOOM_HR:
    case DISPLAY_ZOOM_HR_EMPTY:
      return is_ten ? GColorRed : GColorDarkCandyAppleRed;
#if !HAS_HR_SENSOR
    case DISPLAY_ZOOM_BATTERY:
      if (s_readout_bat <= 15) return is_ten ? GColorRed : GColorDarkCandyAppleRed;
      if (s_readout_bat < 70)  return is_ten ? GColorYellow : GColorChromeYellow;
      return is_ten ? GColorGreen : GColorIslamicGreen;
#endif
    default:
      return is_ten ? GColorPurple : GColorBlue;
  }
#else
  (void)is_ten;
  return GColorWhite;
#endif
}

static void run_next_step(void *context) {
  s_step_timer = NULL;
  if (!s_vibrating || s_step_index >= s_step_count) {
    s_vibrating = false;
    s_display_mode = DISPLAY_NORMAL;
#if HAS_SPEAKER
    reset_sound_mode();
#endif
    if (s_canvas) layer_mark_dirty(s_canvas);
    return;
  }

  VibeStepType step = s_steps[s_step_index++];
  uint32_t next_delay = 0;

  switch (step) {
    case STEP_SHOW_HOUR:
      s_display_mode = DISPLAY_ZOOM_HOUR;
      light_enable_interaction();
      if (s_canvas) layer_mark_dirty(s_canvas);
      next_delay = (s_readout_hour == 0) ? ZERO_HOLD_DELAY_MS : SHOW_FIRST_DELAY_MS;
      break;

    case STEP_SHOW_MINUTE:
      s_display_mode = DISPLAY_ZOOM_MINUTE;
      light_enable_interaction();
      if (s_canvas) layer_mark_dirty(s_canvas);
      next_delay = (s_readout_minute == 0) ? ZERO_HOLD_DELAY_MS : SHOW_MINUTE_DELAY_MS;
      break;

    case STEP_SHOW_HR:
      s_display_mode = DISPLAY_ZOOM_HR;
      light_enable_interaction();
      if (s_canvas) layer_mark_dirty(s_canvas);
      next_delay = SHOW_FIRST_DELAY_MS;
      break;

    case STEP_SHOW_BATTERY:
      s_display_mode = DISPLAY_ZOOM_BATTERY;
      light_enable_interaction();
      if (s_canvas) layer_mark_dirty(s_canvas);
      next_delay = SHOW_FIRST_DELAY_MS;
      break;

    case STEP_HUNDRED:
#if HAS_SPEAKER
      if (s_sound_mode) {
        play_sound_notes(NOTES_HUNDRED, ARRAY_LENGTH(NOTES_HUNDRED),
                         current_readout_flash_color(true), true);
        next_delay = notes_total_ms(NOTES_HUNDRED, ARRAY_LENGTH(NOTES_HUNDRED)) + GAP_AFTER_HUNDRED_MS;
      } else
#endif
      {
        play_vibe_pattern(PAT_HUNDRED, ARRAY_LENGTH(PAT_HUNDRED),
                          current_readout_flash_color(true), true);
        next_delay = pattern_total_ms(PAT_HUNDRED, ARRAY_LENGTH(PAT_HUNDRED)) + GAP_AFTER_HUNDRED_MS;
      }
      break;

    case STEP_TEN:
#if HAS_SPEAKER
      if (s_sound_mode) {
        play_sound_notes(NOTES_TEN, ARRAY_LENGTH(NOTES_TEN),
                         current_readout_flash_color(true), true);
        next_delay = notes_total_ms(NOTES_TEN, ARRAY_LENGTH(NOTES_TEN)) + GAP_AFTER_TEN_MS;
      } else
#endif
      {
        play_vibe_pattern(PAT_TEN, ARRAY_LENGTH(PAT_TEN),
                          current_readout_flash_color(true), true);
        next_delay = pattern_total_ms(PAT_TEN, ARRAY_LENGTH(PAT_TEN)) + GAP_AFTER_TEN_MS;
      }
      break;

    case STEP_ONE:
#if HAS_SPEAKER
      if (s_sound_mode) {
        play_sound_notes(NOTES_ONE, ARRAY_LENGTH(NOTES_ONE),
                         current_readout_flash_color(false), true);
        next_delay = notes_total_ms(NOTES_ONE, ARRAY_LENGTH(NOTES_ONE)) + GAP_AFTER_ONE_MS;
      } else
#endif
      {
        play_vibe_pattern(PAT_ONE, ARRAY_LENGTH(PAT_ONE),
                          current_readout_flash_color(false), true);
        next_delay = pattern_total_ms(PAT_ONE, ARRAY_LENGTH(PAT_ONE)) + GAP_AFTER_ONE_MS;
      }
      break;

    case STEP_GROUP_PAUSE:
      next_delay = GROUP_PAUSE_MS;
      break;

    case STEP_FINISH:
      s_vibrating = false;
      s_display_mode = DISPLAY_NORMAL;
#if HAS_SPEAKER
      reset_sound_mode();
#endif
      if (s_canvas) layer_mark_dirty(s_canvas);
      return;
  }

  if (s_step_index < s_step_count) {
    schedule_next_step(next_delay);
  } else {
    s_step_timer = app_timer_register(FINISH_HOLD_MS, return_to_normal_cb, NULL);
  }
}

static void start_time_readout(void) {
  stop_readout_timers();
  s_step_count = 0;
  s_step_index = 0;

  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  if (t) update_time_values(t);

  s_readout_hour = s_hour_display;
  s_readout_minute = s_minute_display;

  push_step(STEP_SHOW_HOUR);
  push_number_steps(s_readout_hour);
  push_step(STEP_SHOW_MINUTE);
  push_number_steps(s_readout_minute);
  push_step(STEP_FINISH);

  s_vibrating = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "Start time readout: %02d:%02d", s_readout_hour, s_readout_minute);
  run_next_step(NULL);
}

#if HAS_HR_SENSOR
static void start_hr_readout(int bpm) {
  stop_readout_timers();
  s_step_count = 0;
  s_step_index = 0;

  if (bpm <= 0) {
    s_vibrating = false;
    s_display_mode = DISPLAY_ZOOM_HR_EMPTY;
#if HAS_SPEAKER
    if (s_sound_mode) {
      play_sound_notes(NOTES_CANCEL, ARRAY_LENGTH(NOTES_CANCEL),
                       PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    } else
#endif
    {
      play_vibe_pattern(PAT_CANCEL, ARRAY_LENGTH(PAT_CANCEL),
                        PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    }
    if (s_canvas) layer_mark_dirty(s_canvas);
    s_step_timer = app_timer_register(1200, return_to_normal_cb, NULL);
    APP_LOG(APP_LOG_LEVEL_INFO, "HR readout requested, but no HR available");
    return;
  }

  s_readout_hr = bpm;
  push_step(STEP_SHOW_HR);
  push_number_steps(s_readout_hr);
  push_step(STEP_FINISH);

  s_vibrating = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "Start HR readout: %d BPM", s_readout_hr);
  run_next_step(NULL);
}
#else
static void start_battery_readout(void) {
  stop_readout_timers();
  s_step_count = 0;
  s_step_index = 0;

  BatteryChargeState state = battery_state_service_peek();
  s_bat_percent = state.charge_percent;
  s_bat_charging = state.is_charging || state.is_plugged;
  s_readout_bat = s_bat_percent;

  push_step(STEP_SHOW_BATTERY);
  push_number_steps(s_readout_bat);
  push_step(STEP_FINISH);

  s_vibrating = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "Start battery readout: %d%%", s_readout_bat);
  run_next_step(NULL);
}
#endif

// ============================================================================
// Button handlers
// ============================================================================
static void play_launch_vibe(void) {
  play_vibe_pattern(PAT_LAUNCH, ARRAY_LENGTH(PAT_LAUNCH),
                    PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack), true);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_vibrating) {
    cancel_readout(true);
    return;
  }
#if HAS_HR_SENSOR
  if (s_hr_measuring) {
    stop_hr_measurement();
  }
#endif
  start_time_readout();
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_vibrating) {
    cancel_readout(true);
    return;
  }
#if HAS_HR_SENSOR
  if (s_hr_measuring) {
    stop_hr_measurement();
    start_hr_readout(s_hr);
    return;
  }
#if HAS_SPEAKER
  if (s_sound_mode) {
    play_sound_notes(NOTES_HR_START, ARRAY_LENGTH(NOTES_HR_START),
                     PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite), true);
  } else
#endif
  {
    play_vibe_pattern(PAT_HR_START, ARRAY_LENGTH(PAT_HR_START),
                      PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite), true);
  }
  if (!start_hr_measurement()) {
    start_hr_readout(s_hr);
  }
#else
  start_battery_readout();
#endif
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_vibrating) {
    cancel_readout(true);
    return;
  }
#if HAS_HR_SENSOR
  if (s_hr_measuring) {
    stop_hr_measurement();
#if HAS_SPEAKER
    if (s_sound_mode) {
      play_sound_notes(NOTES_CANCEL, ARRAY_LENGTH(NOTES_CANCEL),
                       PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
      reset_sound_mode();
    } else
#endif
    {
      play_vibe_pattern(PAT_CANCEL, ARRAY_LENGTH(PAT_CANCEL),
                        PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    }
    return;
  }
#endif

#if HAS_SPEAKER
  s_sound_mode = !s_sound_mode;
  if (s_sound_mode) {
    play_sound_notes(NOTES_MODE_BEEP, ARRAY_LENGTH(NOTES_MODE_BEEP),
                     PBL_IF_COLOR_ELSE(GColorBlack, GColorBlack), true);
  } else {
    play_vibe_pattern(PAT_LAUNCH, ARRAY_LENGTH(PAT_LAUNCH),
                      PBL_IF_COLOR_ELSE(GColorBlack, GColorBlack), true);
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
#endif
}

static void long_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_vibrating) {
    cancel_readout(false);
  }
#if HAS_HR_SENSOR
  if (s_hr_measuring) {
    stop_hr_measurement();
  }
#endif
#if HAS_SPEAKER
  reset_sound_mode();
#endif
  play_launch_vibe();
}

static void back_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_vibrating || s_display_mode != DISPLAY_NORMAL) {
    cancel_readout(true);
    return;
  }
#if HAS_HR_SENSOR
  if (s_hr_measuring) {
    stop_hr_measurement();
#if HAS_SPEAKER
    if (s_sound_mode) {
      play_sound_notes(NOTES_CANCEL, ARRAY_LENGTH(NOTES_CANCEL),
                       PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
      reset_sound_mode();
    } else
#endif
    {
      play_vibe_pattern(PAT_CANCEL, ARRAY_LENGTH(PAT_CANCEL),
                        PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite), true);
    }
    return;
  }
#endif
  window_stack_pop(true);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click_handler);

  window_long_click_subscribe(BUTTON_ID_UP, 500, long_click_handler, NULL);
  window_long_click_subscribe(BUTTON_ID_DOWN, 500, long_click_handler, NULL);
  window_long_click_subscribe(BUTTON_ID_SELECT, 500, long_click_handler, NULL);
}

// ============================================================================
// Drawing (High-Contrast Low-Vision UI + Full-Screen Zoom + Mode Icon)
// ============================================================================
#if HAS_HR_SENSOR
static void draw_heart(GContext *ctx, GPoint center, int r, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  int cr = (r * 55) / 100;
  int lobe_dx = (r * 46) / 100;
  int lobe_y = center.y - (r * 26) / 100;

  graphics_fill_circle(ctx, GPoint(center.x - lobe_dx, lobe_y), cr);
  graphics_fill_circle(ctx, GPoint(center.x + lobe_dx, lobe_y), cr);

  // Exact 45-degree tangent join between bottom of both circles and heart tip
  int tang_off = (cr * 71) / 100;
  int tx = lobe_dx + tang_off;
  int ty = lobe_y + tang_off;
  int tip_y = ty + tx;

  GPoint pts[4] = {
    GPoint(center.x - tx, ty),
    GPoint(center.x, lobe_y - (cr / 5)),
    GPoint(center.x + tx, ty),
    GPoint(center.x, tip_y),
  };
  GPathInfo info = {
    .num_points = 4,
    .points = pts,
  };
  GPath *poly = gpath_create(&info);
  if (poly) {
    gpath_draw_filled(ctx, poly);
    gpath_destroy(poly);
  }
}
#endif

#if HAS_SPEAKER
static void draw_mode_icon(GContext *ctx, GPoint center, bool sound_mode) {
  int cx = center.x;
  int cy = center.y;

  if (sound_mode) {
    // Speaker icon in bright yellow
    GColor col = PBL_IF_COLOR_ELSE(GColorYellow, GColorWhite);
    graphics_context_set_fill_color(ctx, col);
    graphics_context_set_stroke_color(ctx, col);
    graphics_context_set_stroke_width(ctx, 2);

    // Speaker base box
    graphics_fill_rect(ctx, GRect(cx - 10, cy - 4, 5, 9), 0, GCornerNone);
    // Speaker horn triangle
    GPoint horn[3] = {
      GPoint(cx - 6, cy),
      GPoint(cx + 1, cy - 8),
      GPoint(cx + 1, cy + 8),
    };
    GPathInfo info = { .num_points = 3, .points = horn };
    GPath *p = gpath_create(&info);
    if (p) {
      gpath_draw_filled(ctx, p);
      gpath_destroy(p);
    }
    // Two sound wave arcs
    graphics_draw_arc(ctx, GRect(cx - 1, cy - 5, 10, 11), GOvalScaleModeFitCircle,
                      DEG_TO_TRIGANGLE(40), DEG_TO_TRIGANGLE(140));
    graphics_draw_arc(ctx, GRect(cx - 1, cy - 9, 15, 19), GOvalScaleModeFitCircle,
                      DEG_TO_TRIGANGLE(35), DEG_TO_TRIGANGLE(145));
  } else {
    // Vibration icon: watch/rect with double side waves in crisp light gray
    GColor col = PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite);
    graphics_context_set_fill_color(ctx, col);
    graphics_context_set_stroke_color(ctx, col);
    graphics_context_set_stroke_width(ctx, 2);

    // Center body
    graphics_fill_rect(ctx, GRect(cx - 4, cy - 7, 9, 15), 2, GCornersAll);
    // Left wave lines
    graphics_draw_line(ctx, GPoint(cx - 8, cy - 5), GPoint(cx - 8, cy + 5));
    graphics_draw_line(ctx, GPoint(cx - 12, cy - 3), GPoint(cx - 12, cy + 3));
    // Right wave lines
    graphics_draw_line(ctx, GPoint(cx + 8, cy - 5), GPoint(cx + 8, cy + 5));
    graphics_draw_line(ctx, GPoint(cx + 12, cy - 3), GPoint(cx + 12, cy + 3));
  }
}
#endif

#if !HAS_HR_SENSOR
static void draw_dithered_rect(GContext *ctx, GRect r, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);
  for (int y = r.origin.y; y < r.origin.y + r.size.h; y++) {
    for (int x = r.origin.x + (y & 1); x < r.origin.x + r.size.w; x += 2) {
      graphics_draw_pixel(ctx, GPoint(x, y));
    }
  }
}

static void draw_battery_icon(GContext *ctx, GRect body, int percent, bool charging,
                              GColor color, bool bw_dither_fill, bool bw_flash_solid) {
  int border = (body.size.h >= 40) ? 4 : 2;
  int radius = (body.size.h >= 40) ? 6 : 3;
  int nub_w = (body.size.h >= 40) ? 9 : 4;
  int nub_h = (body.size.h * 44) / 100;
  int nub_y = body.origin.y + (body.size.h - nub_h) / 2;

  // Crisp solid rounded border (outer fill + inner black cutout -> zero corner dots)
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, body, radius, GCornersAll);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(
      ctx,
      GRect(body.origin.x + border, body.origin.y + border,
            body.size.w - (border * 2), body.size.h - (border * 2)),
      radius > border ? radius - border : 0, GCornersAll);

  // Positive terminal nub on right
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(body.origin.x + body.size.w, nub_y, nub_w, nub_h),
                     2, GCornerTopRight | GCornerBottomRight);

  // Inner charge bar
  int pad = border + ((body.size.h >= 40) ? 4 : 2);
  int inner_w = body.size.w - (pad * 2);
  int inner_h = body.size.h - (pad * 2);
  if (inner_w <= 0 || inner_h <= 0) return;

  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  int fill_w = (inner_w * percent) / 100;
  if (percent > 0 && fill_w < 3) fill_w = 3;

  GRect full_inner = GRect(body.origin.x + pad, body.origin.y + pad, inner_w, inner_h);
  GRect fill_rect = GRect(body.origin.x + pad, body.origin.y + pad, fill_w, inner_h);

  if (bw_flash_solid) {
    // Bold bright pulse flash on B&W: fill whole interior white
    graphics_context_set_fill_color(ctx, color);
    graphics_fill_rect(ctx, full_inner, 2, GCornersAll);
  } else if (bw_dither_fill) {
    // Resting B&W shade: 50% halftone gray proportional charge bar
    if (fill_w > 0) {
      draw_dithered_rect(ctx, fill_rect, color);
    }
  } else {
    if (fill_w > 0) {
      graphics_context_set_fill_color(ctx, color);
      graphics_fill_rect(ctx, fill_rect, 2, GCornersAll);
    }
  }

  // Subtle charging indicator (center bar notch if charging)
  if (charging && body.size.h >= 40) {
    int cx = body.origin.x + body.size.w / 2;
    int cy = body.origin.y + body.size.h / 2;
    graphics_context_set_fill_color(ctx, bw_flash_solid ? GColorBlack : GColorWhite);
    graphics_fill_rect(ctx, GRect(cx - 2, cy - 10, 4, 20), 0, GCornerNone);
    graphics_fill_rect(ctx, GRect(cx - 10, cy - 2, 20, 4), 0, GCornerNone);
  }
}
#endif

static uint32_t zoom_glyph_res_id(char ch, bool use_3digit) {
  if (use_3digit) {
    if (ch >= '0' && ch <= '9') {
      static const uint32_t k_z3[10] = {
        RESOURCE_ID_ZOOM3_0, RESOURCE_ID_ZOOM3_1, RESOURCE_ID_ZOOM3_2, RESOURCE_ID_ZOOM3_3,
        RESOURCE_ID_ZOOM3_4, RESOURCE_ID_ZOOM3_5, RESOURCE_ID_ZOOM3_6, RESOURCE_ID_ZOOM3_7,
        RESOURCE_ID_ZOOM3_8, RESOURCE_ID_ZOOM3_9,
      };
      return k_z3[ch - '0'];
    }
#if defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_DIORITE) || defined(PBL_PLATFORM_GABBRO)
    return RESOURCE_ID_ZOOM3_DASH;
#else
    return RESOURCE_ID_ZOOM_DASH;
#endif
  }
  if (ch >= '0' && ch <= '9') {
    static const uint32_t k_z[10] = {
      RESOURCE_ID_ZOOM_0, RESOURCE_ID_ZOOM_1, RESOURCE_ID_ZOOM_2, RESOURCE_ID_ZOOM_3,
      RESOURCE_ID_ZOOM_4, RESOURCE_ID_ZOOM_5, RESOURCE_ID_ZOOM_6, RESOURCE_ID_ZOOM_7,
      RESOURCE_ID_ZOOM_8, RESOURCE_ID_ZOOM_9,
    };
    return k_z[ch - '0'];
  }
  if (ch == ':') return RESOURCE_ID_ZOOM_COLON;
  return RESOURCE_ID_ZOOM_DASH;
}

static void draw_zoom_string(GContext *ctx, const char *str, GRect bounds, int y_shift,
                             bool use_3digit, bool invert_black) {
  GBitmap *bmps[4] = { NULL, NULL, NULL, NULL };
  int count = 0;
  int total_w = 0;
  int max_h = 0;
  int gap = use_3digit ? 5 : 6;

  for (int i = 0; str[i] != '\0' && count < 4; i++) {
    uint32_t res_id = zoom_glyph_res_id(str[i], use_3digit);
    bmps[count] = gbitmap_create_with_resource(res_id);
    if (bmps[count]) {
      GRect b = gbitmap_get_bounds(bmps[count]);
      total_w += b.size.w;
      if (b.size.h > max_h) max_h = b.size.h;
      count++;
    }
  }
  if (count == 0) return;

  total_w += gap * (count - 1);
  // Tighten gap slightly if needed to keep wall-to-wall inside screen width
  while (total_w > bounds.size.w - 4 && gap > 2) {
    gap--;
    total_w -= (count - 1);
  }

  int x = bounds.origin.x + (bounds.size.w - total_w) / 2;
  int y = bounds.origin.y + (bounds.size.h - max_h) / 2 + y_shift;

  graphics_context_set_compositing_mode(ctx, invert_black ? GCompOpClear : GCompOpOr);
  for (int i = 0; i < count; i++) {
    GRect b = gbitmap_get_bounds(bmps[i]);
    graphics_draw_bitmap_in_rect(ctx, bmps[i], GRect(x, y, b.size.w, b.size.h));
    x += b.size.w + gap;
    gbitmap_destroy(bmps[i]);
  }
  graphics_context_set_compositing_mode(ctx, GCompOpAssign);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  bool is_hr_zoom = (s_display_mode == DISPLAY_ZOOM_HR || s_display_mode == DISPLAY_ZOOM_HR_EMPTY);
  bool is_bat_zoom = (s_display_mode == DISPLAY_ZOOM_BATTERY);
  GColor bg_color = GColorBlack;
  GColor fg_color = GColorWhite;
  bool invert_bw_digits = false;
  if (s_flash_active && !is_hr_zoom && !is_bat_zoom) {
    bg_color = s_flash_color;
#if !defined(PBL_COLOR)
    if (gcolor_equal(bg_color, GColorWhite)) {
      fg_color = GColorBlack;
      invert_bw_digits = true;
    }
#endif
  }

  graphics_context_set_fill_color(ctx, bg_color);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_text_color(ctx, fg_color);

  // Zoomed readout view (wall-to-wall 1-bit digit bitmaps)
  if (s_display_mode != DISPLAY_NORMAL) {
    char num_buf[12];
    bool use_3digit = false;

    switch (s_display_mode) {
      case DISPLAY_ZOOM_HOUR:
        if (clock_is_24h_style()) {
          snprintf(num_buf, sizeof(num_buf), "%02d:", s_readout_hour);
        } else {
          snprintf(num_buf, sizeof(num_buf), "%d:", s_readout_hour);
        }
        break;
      case DISPLAY_ZOOM_MINUTE:
        snprintf(num_buf, sizeof(num_buf), ":%02d", s_readout_minute);
        break;
#if HAS_HR_SENSOR
      case DISPLAY_ZOOM_HR:
        snprintf(num_buf, sizeof(num_buf), "%d", s_readout_hr);
        use_3digit = true;
        break;
      case DISPLAY_ZOOM_HR_EMPTY:
        snprintf(num_buf, sizeof(num_buf), "--");
        use_3digit = true;
        break;
#else
      case DISPLAY_ZOOM_BATTERY:
        snprintf(num_buf, sizeof(num_buf), "%d", s_readout_bat);
        use_3digit = true;
        break;
#endif
      default:
        num_buf[0] = '\0';
        break;
    }

#if HAS_HR_SENSOR
    if (is_hr_zoom) {
#if defined(PBL_COLOR)
      int heart_r = (bounds.size.w >= 180) ? 98 : 70;
      GColor heart_bg = s_flash_active ? s_flash_color : GColorBulgarianRose;
      draw_heart(ctx, GPoint(bounds.size.w / 2, bounds.size.h / 2 - 4), heart_r, heart_bg);
      draw_zoom_string(ctx, num_buf, bounds, -4, use_3digit, false);
#else
      // 1-bit B&W (e.g. Pebble 2 HR diorite): hollow heart + white digits at rest,
      // solid white heart + black digits on pulse flash!
      int heart_r = 70;
      GPoint center = GPoint(bounds.size.w / 2, bounds.size.h / 2 - 2);
      draw_heart(ctx, center, heart_r, GColorWhite);
      if (!s_flash_active) {
        draw_heart(ctx, center, heart_r - 8, GColorBlack);
      }
      draw_zoom_string(ctx, num_buf, bounds, -2, use_3digit, s_flash_active);
#endif
      return;
    }
#endif

#if !HAS_HR_SENSOR
    if (is_bat_zoom) {
      // Top half: big flashing battery icon; Bottom half: big battery number (HR-style 3-digit size)
#if defined(PBL_PLATFORM_GABBRO)
      int bat_w = 120;
      int bat_h = 58;
      int nub_w = 10;
      int bat_x = (bounds.size.w - (bat_w + nub_w)) / 2;
      int bat_y = 38;
      GRect bot_bounds = GRect(0, 108, bounds.size.w, 110);
#elif defined(PBL_ROUND)
      int bat_w = 84;
      int bat_h = 42;
      int nub_w = 8;
      int bat_x = (bounds.size.w - (bat_w + nub_w)) / 2;
      int bat_y = 26;
      GRect bot_bounds = GRect(0, 76, bounds.size.w, 76);
#else
      int half_h = bounds.size.h / 2;
      int bat_w = (bounds.size.w * 70) / 100;
      int bat_h = (half_h * 64) / 100;
      int nub_w = (bat_h >= 40) ? 9 : 4;
      int bat_x = (bounds.size.w - (bat_w + nub_w)) / 2;
      int bat_y = (half_h - bat_h) / 2 + 2;
      GRect bot_bounds = GRect(0, half_h, bounds.size.w, bounds.size.h - half_h);
#endif

#if defined(PBL_COLOR)
      GColor bat_col;
      if (s_flash_active) {
        bat_col = s_flash_color;
      } else if (s_readout_bat <= 15) {
        bat_col = GColorBulgarianRose;
      } else if (s_readout_bat < 70) {
        bat_col = GColorWindsorTan;
      } else {
        bat_col = GColorDarkGreen;
      }
      draw_battery_icon(ctx, GRect(bat_x, bat_y, bat_w, bat_h),
                        s_readout_bat, s_bat_charging, bat_col, false, false);
#else
      draw_battery_icon(ctx, GRect(bat_x, bat_y, bat_w, bat_h),
                        s_readout_bat, s_bat_charging, GColorWhite,
                        !s_flash_active, s_flash_active);
#endif
      draw_zoom_string(ctx, num_buf, bot_bounds, 0, true, false);
      return;
    }
#endif

    draw_zoom_string(ctx, num_buf, bounds, 0, use_3digit, invert_bw_digits);
    return;
  }

  // Normal clock view
  char time_buf[8];
  if (clock_is_24h_style()) {
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d", s_hour_display, s_minute_display);
  } else {
    snprintf(time_buf, sizeof(time_buf), "%d:%02d", s_hour_display, s_minute_display);
  }

#if HAS_HR_SENSOR
  // HR-equipped watches (emery 200x228 color, diorite 144x168 B&W)
  bool is_large = (bounds.size.w >= 180);
  graphics_draw_text(ctx, time_buf, s_font_time,
                     GRect(0, is_large ? 28 : 22, bounds.size.w, is_large ? 72 : 54),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite));
  graphics_context_set_stroke_width(ctx, PBL_IF_COLOR_ELSE(2, 1));
#if HAS_SPEAKER
  graphics_draw_line(ctx, GPoint(16, ZONE_SPLIT_Y), GPoint(bounds.size.w - 44, ZONE_SPLIT_Y));
  draw_mode_icon(ctx, GPoint(bounds.size.w - 22, ZONE_SPLIT_Y), s_sound_mode);
#else
  graphics_draw_line(ctx, GPoint(is_large ? 20 : 14, ZONE_SPLIT_Y),
                     GPoint(bounds.size.w - (is_large ? 20 : 14), ZONE_SPLIT_Y));
#endif

  // Bottom = Heart + BPM (DOWN button)
  char hr_buf[12];
  if (s_hr > 0) {
    snprintf(hr_buf, sizeof(hr_buf), "%d", s_hr);
  } else {
    snprintf(hr_buf, sizeof(hr_buf), "--");
  }

  GColor heart_color = fg_color;
  GColor hr_text_color = fg_color;
  bool hide_heart_blink = false;
  if (s_hr_measuring) {
#if defined(PBL_COLOR)
    heart_color = s_hr_blink_dim ? GColorDarkCandyAppleRed : GColorRed;
    hr_text_color = s_hr_blink_dim ? GColorLightGray : GColorWhite;
#else
    hide_heart_blink = s_hr_blink_dim;
#endif
  }

  int hr_center_y = ZONE_SPLIT_Y + ((bounds.size.h - ZONE_SPLIT_Y) / 2);
  GSize text_sz = graphics_text_layout_get_content_size(
      hr_buf, s_font_hr, GRect(0, 0, bounds.size.w, is_large ? 64 : 44),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int heart_r = is_large ? 16 : 12;
  int gap = is_large ? 14 : 10;
  int total_w = (heart_r * 2) + gap + text_sz.w;
  int start_x = (bounds.size.w - total_w) / 2;

  if (!hide_heart_blink) {
    draw_heart(ctx, GPoint(start_x + heart_r, hr_center_y + 2), heart_r, heart_color);
  }

  graphics_context_set_text_color(ctx, hr_text_color);
  graphics_draw_text(ctx, hr_buf, s_font_hr,
                     GRect(start_x + (heart_r * 2) + gap,
                           hr_center_y - (is_large ? 30 : 22),
                           text_sz.w + 8, is_large ? 60 : 44),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#else
  // Non-HR watches (aplite, basalt, chalk, flint, gabbro):
  // Top = Time (UP), divider (+ speaker/vibe icon if HAS_SPEAKER), Bottom = Battery (DOWN)
#if defined(PBL_PLATFORM_GABBRO)
  int time_y = 54;
  int time_h = 72;
  int div_left = 24;
  int bat_center_y = 182;
  int icon_w = 46;
  int icon_h = 26;
  int nub_w = 6;
  int gap = 14;
  int bat_text_h = 60;
  int bat_text_yoff = 30;
  int mode_icon_x = bounds.size.w - 28;
  int div_right = bounds.size.w - 52;
#elif defined(PBL_ROUND)
  int time_y = 36;
  int time_h = 54;
  int div_left = 20;
  int bat_center_y = 128;
  int icon_w = 34;
  int icon_h = 20;
  int nub_w = 4;
  int gap = 10;
  int bat_text_h = 44;
  int bat_text_yoff = 22;
  int mode_icon_x = bounds.size.w - 22;
  int div_right = bounds.size.w - 20;
#else
  int time_y = 22;
  int time_h = 54;
  int div_left = 14;
  int bat_center_y = ZONE_SPLIT_Y + ((bounds.size.h - ZONE_SPLIT_Y) / 2);
  int icon_w = 34;
  int icon_h = 20;
  int nub_w = 4;
  int gap = 10;
  int bat_text_h = 44;
  int bat_text_yoff = 22;
  int mode_icon_x = bounds.size.w - 18;
  int div_right = HAS_SPEAKER ? (bounds.size.w - 38) : (bounds.size.w - 14);
#endif

  graphics_draw_text(ctx, time_buf, s_font_time,
                     GRect(0, time_y, bounds.size.w, time_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite));
  graphics_context_set_stroke_width(ctx, PBL_IF_COLOR_ELSE(2, 1));
  graphics_draw_line(ctx, GPoint(div_left, ZONE_SPLIT_Y),
                     GPoint(div_right, ZONE_SPLIT_Y));
#if HAS_SPEAKER
  draw_mode_icon(ctx, GPoint(mode_icon_x, ZONE_SPLIT_Y), s_sound_mode);
#else
  (void)mode_icon_x;
#endif

  char bat_buf[12];
  snprintf(bat_buf, sizeof(bat_buf), "%d", s_bat_percent);
  GSize text_sz = graphics_text_layout_get_content_size(
      bat_buf, s_font_bat, GRect(0, 0, bounds.size.w, bat_text_h),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);

  int total_w = icon_w + nub_w + gap + text_sz.w;
  int start_x = (bounds.size.w - total_w) / 2;

  draw_battery_icon(ctx, GRect(start_x, bat_center_y - (icon_h / 2) + 1, icon_w, icon_h),
                    s_bat_percent, s_bat_charging, fg_color, false, false);

  graphics_context_set_text_color(ctx, fg_color);
  graphics_draw_text(ctx, bat_buf, s_font_bat,
                     GRect(start_x + icon_w + nub_w + gap, bat_center_y - bat_text_yoff,
                           text_sz.w + 8, bat_text_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#endif
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time_values(tick_time);
#if HAS_HR_SENSOR
  refresh_stored_hr();
#endif
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

#if defined(PBL_PLATFORM_EMERY)
  s_font_time = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TIME_56));
  s_font_hr = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_HR_48));
#elif defined(PBL_PLATFORM_GABBRO)
  s_font_time = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TIME_56));
  s_font_bat = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_HR_48));
#elif HAS_HR_SENSOR
  s_font_time = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TIME_42));
  s_font_hr = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_BAT_34));
#else
  s_font_time = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_TIME_42));
  s_font_bat = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_BAT_34));
#endif

  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);
}

static void window_unload(Window *window) {
  layer_destroy(s_canvas);
  s_canvas = NULL;

  fonts_unload_custom_font(s_font_time);
#if HAS_HR_SENSOR
  fonts_unload_custom_font(s_font_hr);
#else
  fonts_unload_custom_font(s_font_bat);
#endif
}

static void init(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config_provider);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  if (t) update_time_values(t);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);

#if HAS_HR_SENSOR
  s_health_subscribed = health_service_events_subscribe(health_handler, NULL);
  refresh_stored_hr();
#else
  BatteryChargeState bat = battery_state_service_peek();
  s_bat_percent = bat.charge_percent;
  s_bat_charging = bat.is_charging || bat.is_plugged;
  battery_state_service_subscribe(battery_handler);
#endif

  play_launch_vibe();
}

static void deinit(void) {
  stop_readout_timers();
  if (s_flash_timer) {
    app_timer_cancel(s_flash_timer);
    s_flash_timer = NULL;
  }

#if HAS_HR_SENSOR
  stop_hr_measurement();
  if (s_health_subscribed) {
    health_service_events_unsubscribe();
    s_health_subscribed = false;
  }
#else
  battery_state_service_unsubscribe();
#endif

  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
