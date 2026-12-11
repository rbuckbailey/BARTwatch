// BARTwatch
// Dan Tsui (original), port by Buck Bailey and Gemini

#include <pebble.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TRAINS 12
#define MAX_STATIONS 64
#define MAX_LINE_COLORS 6
#define MAX_DETAIL_TRAINS 8
#define CLOCK_POSITION_TOP 0
#define CLOCK_POSITION_BOTTOM 1
#define CLOCK_STYLE_DIGITAL 0
#define CLOCK_STYLE_ANALOG 1
#define LABEL_SIZE_SMALL 0
#define LABEL_SIZE_MEDIUM 1
#define LABEL_SIZE_LARGE 2
#define COUNTDOWN_SIZE_SMALL 0
#define COUNTDOWN_SIZE_MEDIUM 1
#define COUNTDOWN_SIZE_LARGE 2
#define DEFAULT_SECTION_STATION 0
#define DEFAULT_SECTION_ANNOUNCEMENTS 1
#define DEFAULT_SECTION_FAVORITES 2
#define DEFAULT_SECTION_NORTHBOUND 3
#define DEFAULT_SECTION_SOUTHBOUND 4
#define ANNOUNCEMENT_FONT_SMALL 0
#define ANNOUNCEMENT_FONT_MEDIUM 1
#define ANNOUNCEMENT_FONT_LARGE 2
#define ANNOUNCEMENT_TEXT_SIZE 864
#define ARRIVAL_TIME_INVALID 0xffff
#define PERSIST_KEY_CLOCK_POSITION 1
#define PERSIST_KEY_CLOCK_STYLE 2
#define PERSIST_KEY_CLOCK_LARGE 3
#define PERSIST_KEY_COLOR_BLIND 4
#define PERSIST_KEY_CLOCK_DIGITAL 5
#define PERSIST_KEY_CLOCK_ANALOG 6
#define PERSIST_KEY_LABEL_SIZE 7
#define PERSIST_KEY_COUNTDOWN_SIZE 8
#define PERSIST_KEY_FOLLOW_VIBRATION 9
#define PERSIST_KEY_FOLLOW_ALERT_MINUTES 10
#define PERSIST_KEY_FOLLOW_ALERT_VIBRATION 11
#define PERSIST_KEY_DARK_MODE 12

typedef struct {
  char station[5];
  uint16_t next_time;
  uint16_t following_time;
} ArrivalStop;

typedef struct {
  uint16_t minutes;
  uint32_t color;
  char platform[8];
} TrainEstimate;

typedef struct {
  char title[28];
  char subtitle[32];
  char arrival[256];
  char line_names[64];
  char platform[16];
  char following_platform[16];
  GColor color;
  GColor line_colors[MAX_LINE_COLORS];
  uint8_t line_count;
  char term_abbr[8];
  TrainEstimate estimates[MAX_DETAIL_TRAINS];
  uint8_t estimate_count;
  int next_minutes;
  int following_minutes;
  time_t received_at;
} TrainItem;

typedef struct {
  char abbr[8];
  char name[36];
  char subtitle[28];
} StationItem;

static Window *s_main_window;
static MenuLayer *s_main_menu;

static Window *s_station_window;
static MenuLayer *s_station_menu;

static Window *s_announcement_window;
static Layer *s_announcement_border_layer;
static ScrollLayer *s_announcement_scroll_layer;
static TextLayer *s_announcement_title_layer;
static TextLayer *s_announcement_text_layer;

static Window *s_detail_window;
static Layer *s_detail_layer;
static AppTimer *s_detail_timer;
static AppTimer *s_detail_selection_timer;
static GFont s_countdown_fonts[3];
static TrainItem s_detail_item;
static int s_detail_next_minutes;
static int s_detail_following_minutes;
static int s_detail_direction;
static int s_detail_item_index;
static int s_detail_highlighted_train;
static int s_detail_followed_train = -1;
static bool s_detail_is_following;
static bool s_detail_is_station_following;
static int s_detail_station_index = -1;
static bool s_detail_selection_visible;
static bool s_detail_arrivals_loaded;
static uint16_t s_detail_request_id;
static int s_arrival_highlighted = -1;
static int s_arrival_scroll_offset;
static int s_arrival_visible_rows = 1;
static int s_station_arrival_scroll_offset;
static int s_station_arrival_visible_rows = 1;
static int s_train_scroll_offset;
static int s_train_visible_rows = 1;
static time_t s_follow_started_at;
static int s_last_vibration_elapsed = -1;
static uint8_t s_follow_vibration_interval;
static uint8_t s_follow_alert_minutes;
static bool s_follow_alert_vibration = true;
static bool s_follow_alert_fired;
static bool s_detail_waiting_for_fallback;
static ArrivalStop s_detail_arrivals[MAX_STATIONS];
static int s_detail_arrival_count;
static char s_detail_platform[16];
static uint8_t s_clock_position = CLOCK_POSITION_TOP;
static uint8_t s_clock_style = CLOCK_STYLE_DIGITAL;
static bool s_clock_large = false;
static bool s_clock_digital_enabled = true;
static bool s_clock_analog_enabled = false;
static bool s_color_blind_mode = false;
static bool s_dark_mode = false;
static uint8_t s_label_size = LABEL_SIZE_MEDIUM;
static uint8_t s_countdown_size = COUNTDOWN_SIZE_LARGE;
static uint8_t s_announcement_font_size = ANNOUNCEMENT_FONT_MEDIUM;

static void detail_update_countdown(time_t now);
static void detail_check_station_alert(void);
static void detail_selection_timeout(void *context);
static void detail_hide_selection_bar(void);
static int detail_clock_band_depth(GRect bounds);

static char s_current_station_name[40] = "Locating (GPS)...";
static char s_current_station_sub[28] = "Select for Station List";

static TrainItem s_pinned_trains[MAX_TRAINS];
static int s_pinned_count = 0;

static TrainItem s_north_trains[MAX_TRAINS];
static int s_north_count = 0;

static TrainItem s_south_trains[MAX_TRAINS];
static int s_south_count = 0;
static int s_announcement_count = 0;
static bool s_announcements_enabled = true;
static int s_default_section = DEFAULT_SECTION_ANNOUNCEMENTS;
static bool s_default_selection_pending = true;
static bool s_favorites_state_received;
static bool s_announcements_state_received;
static char s_announcement_type[16];
static char s_announcement_summary[64];
static char s_announcement_text[ANNOUNCEMENT_TEXT_SIZE];

static StationItem s_stations[MAX_STATIONS];
static int s_station_count = 0;
static bool s_gps_sorted = false;

// --- Built-in Alphabetical Station List ---
typedef struct {
  const char *abbr;
  const char *name;
} DefaultStation;

static const DefaultStation s_default_stations[] = {
  {"12TH", "12th St. Oakland"},
  {"16TH", "16th St. Mission"},
  {"19TH", "19th St. Oakland"},
  {"24TH", "24th St. Mission"},
  {"ANTC", "Antioch"},
  {"ASHB", "Ashby"},
  {"BALB", "Balboa Park"},
  {"BAYF", "Bay Fair"},
  {"BERY", "Berryessa/North SJ"},
  {"CAST", "Castro Valley"},
  {"CIVC", "Civic Center/UN Plaza"},
  {"COLS", "Coliseum"},
  {"COLM", "Colma"},
  {"CONC", "Concord"},
  {"DALY", "Daly City"},
  {"DBRK", "Downtown Berkeley"},
  {"DUBL", "Dublin/Pleasanton"},
  {"DELN", "El Cerrito del Norte"},
  {"PLZA", "El Cerrito Plaza"},
  {"EMBR", "Embarcadero"},
  {"FRMT", "Fremont"},
  {"FTVL", "Fruitvale"},
  {"GLEN", "Glen Park"},
  {"HAYW", "Hayward"},
  {"LAFY", "Lafayette"},
  {"LAKE", "Lake Merritt"},
  {"MCAR", "MacArthur"},
  {"MLBR", "Millbrae"},
  {"MLPT", "Milpitas"},
  {"MONT", "Montgomery St."},
  {"NBRK", "North Berkeley"},
  {"NCON", "North Concord"},
  {"OAKL", "Oakland Airport"},
  {"ORIN", "Orinda"},
  {"PCTR", "Pittsburg Center"},
  {"PITT", "Pittsburg/Bay Point"},
  {"PHIL", "Pleasant Hill"},
  {"POWL", "Powell St."},
  {"RICH", "Richmond"},
  {"ROCK", "Rockridge"},
  {"SBRN", "San Bruno"},
  {"SFIA", "SFO Airport"},
  {"SANL", "San Leandro"},
  {"SHAY", "South Hayward"},
  {"SSAN", "South San Francisco"},
  {"UCTY", "Union City"},
  {"WCRK", "Walnut Creek"},
  {"WARM", "Warm Springs"},
  {"WDUB", "West Dublin/Pleasanton"},
  {"WOAK", "West Oakland"}
};

static void load_default_alphabetical_stations(void) {
  int num_defaults = sizeof(s_default_stations) / sizeof(s_default_stations[0]);
  s_station_count = num_defaults + 1;
  s_gps_sorted = false;

  snprintf(s_stations[0].abbr, sizeof(s_stations[0].abbr), "GPS");
  snprintf(s_stations[0].name, sizeof(s_stations[0].name), "Nearest Station (GPS)");
  snprintf(s_stations[0].subtitle, sizeof(s_stations[0].subtitle), "Auto-detect closest");

  for (int i = 0; i < num_defaults; i++) {
    snprintf(s_stations[i + 1].abbr, sizeof(s_stations[i + 1].abbr), "%s", s_default_stations[i].abbr);
    snprintf(s_stations[i + 1].name, sizeof(s_stations[i + 1].name), "%s", s_default_stations[i].name);
    snprintf(s_stations[i + 1].subtitle, sizeof(s_stations[i + 1].subtitle), "%s", s_default_stations[i].abbr);
  }
}

static void send_cmd(int cmd, const char *abbr) {
  DictionaryIterator *iter;
  AppMessageResult res = app_message_outbox_begin(&iter);
  if (res == APP_MSG_OK) {
    dict_write_int(iter, MESSAGE_KEY_CMD, &cmd, sizeof(int), true);
    if (abbr) {
      dict_write_cstring(iter, MESSAGE_KEY_STATION_ABBR, abbr);
    }
    app_message_outbox_send();
  } else {
    snprintf(s_current_station_sub, sizeof(s_current_station_sub), "Phone link err: %d", (int)res);
    menu_layer_reload_data(s_main_menu);
  }
}

static void request_followed_train_arrivals(void) {
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Unable to request train arrivals: %d", (int)result);
    s_detail_arrivals_loaded = true;
    layer_mark_dirty(s_detail_layer);
    return;
  }

  int cmd = 13;
  int direction = s_detail_direction;
  int item_index = s_detail_item_index;
  int train_index = s_detail_followed_train;
  int request_id = s_detail_request_id;
  int train_target_minute = (int)(time(NULL) / 60) + s_detail_next_minutes;
  dict_write_int(iter, MESSAGE_KEY_CMD, &cmd, sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_DIR_INDEX, &direction, sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_ITEM_INDEX, &item_index, sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_TRAIN_INDEX, &train_index, sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_TRAIN_TARGET_MINUTE, &train_target_minute,
                 sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_REQUEST_ID, &request_id, sizeof(int), true);
  dict_write_cstring(iter, MESSAGE_KEY_ITEM_TERM_ABBR, s_detail_item.term_abbr);
  result = app_message_outbox_send();
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Unable to send train-arrival request: %d", (int)result);
    s_detail_arrivals_loaded = true;
    layer_mark_dirty(s_detail_layer);
  }
}

static void detail_resume_with_next_estimate(TrainItem *item, int item_index) {
  if (!s_detail_layer || !s_detail_is_following ||
      !s_detail_waiting_for_fallback ||
      strcmp(item->term_abbr, s_detail_item.term_abbr) != 0) return;

  s_detail_item = *item;
  s_detail_item_index = item_index;
  int next_index = -1;
  for (int i = 0; i < item->estimate_count; i++) {
    if (item->estimates[i].minutes != ARRIVAL_TIME_INVALID &&
        item->estimates[i].minutes > 0) {
      next_index = i;
      break;
    }
  }
  if (next_index < 0 && item->estimate_count == 0 &&
      item->next_minutes > 0) {
    next_index = 0;
  }
  if (next_index < 0) return;

  time_t now = time(NULL);
  s_detail_followed_train = next_index;
  s_detail_waiting_for_fallback = false;
  s_detail_request_id++;
  s_detail_arrivals_loaded = false;
  s_detail_arrival_count = 0;
  s_arrival_highlighted = 0;
  s_arrival_scroll_offset = 0;
  s_follow_started_at = now;
  s_last_vibration_elapsed = -1;
  s_follow_alert_fired = false;
  detail_update_countdown(now);
  detail_check_station_alert();
  request_followed_train_arrivals();
}

static int count_arrival_lines(const char *arrival) {
  if (!arrival || arrival[0] == '\0') return 0;
  int lines = 1;
  for (const char *p = arrival; *p; p++) {
    if (*p == '\n') lines++;
  }
  return lines;
}

static bool main_has_announcement(void) {
  return s_announcements_enabled && s_announcement_count > 0 &&
    s_announcement_text[0] != '\0';
}

static int main_train_section_offset(void) {
  return main_has_announcement() ? 1 : 0;
}

static uint16_t main_get_num_sections(MenuLayer *menu_layer, void *data) {
  return (s_pinned_count > 0 ? 4 : 3) + main_train_section_offset();
}

static uint16_t main_default_section_index(void) {
  int offset = main_train_section_offset();
  int northbound = offset + (s_pinned_count > 0 ? 2 : 1);
  switch (s_default_section) {
    case DEFAULT_SECTION_STATION:
      return 0;
    case DEFAULT_SECTION_ANNOUNCEMENTS:
      if (main_has_announcement()) return 1;
      return s_pinned_count > 0 ? offset + 1 : northbound;
    case DEFAULT_SECTION_FAVORITES:
      return s_pinned_count > 0 ? offset + 1 : northbound;
    case DEFAULT_SECTION_SOUTHBOUND:
      return offset + (s_pinned_count > 0 ? 3 : 2);
    case DEFAULT_SECTION_NORTHBOUND:
    default:
      return northbound;
  }
}

static void main_apply_default_selection(void) {
  if (!s_main_menu || !s_default_selection_pending ||
      !s_favorites_state_received || !s_announcements_state_received) return;
  menu_layer_set_selected_index(
    s_main_menu, MenuIndex(main_default_section_index(), 0),
    MenuRowAlignCenter, false);
  s_default_selection_pending = false;
}

static uint16_t main_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  if (section_index == 0) return 1;
  if (main_has_announcement() && section_index == 1) return 1;
  int train_section = section_index - main_train_section_offset();
  if (s_pinned_count > 0) {
    if (train_section == 1) return s_pinned_count;
    if (train_section == 2) return s_north_count > 0 ? s_north_count : 1;
    if (train_section == 3) return s_south_count > 0 ? s_south_count : 1;
  } else {
    if (train_section == 1) return s_north_count > 0 ? s_north_count : 1;
    if (train_section == 2) return s_south_count > 0 ? s_south_count : 1;
  }
  return 0;
}

static int16_t main_get_header_height(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static GColor theme_bg_color(void) {
  return s_dark_mode ? GColorBlack : GColorWhite;
}

static GColor theme_fg_color(void) {
  return s_dark_mode ? GColorWhite : GColorBlack;
}

static GColor theme_header_color(void) {
  if (s_dark_mode) {
    return PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite);
  }
  return PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);
}

static GColor menu_row_text_color(const Layer *cell_layer) {
  bool is_selected = menu_cell_layer_is_highlighted(cell_layer);
  return is_selected ? theme_bg_color() : theme_fg_color();
}

static void apply_menu_theme(Window *window, MenuLayer *menu) {
  GColor bg = theme_bg_color();
  GColor fg = theme_fg_color();
  if (window) {
    window_set_background_color(window, bg);
  }
  if (menu) {
    menu_layer_set_normal_colors(menu, bg, fg);
    menu_layer_set_highlight_colors(menu, fg, bg);
    layer_mark_dirty(menu_layer_get_layer(menu));
  }
}

static void draw_menu_header(GContext *ctx, const Layer *cell_layer, const char *title) {
#if defined(PBL_ROUND)
  GRect bounds = layer_get_bounds(cell_layer);
  graphics_context_set_text_color(ctx, theme_header_color());
  graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(8, 0, bounds.size.w - 16, bounds.size.h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
#else
  if (s_dark_mode) {
    GRect bounds = layer_get_bounds(cell_layer);
    graphics_context_set_text_color(ctx, theme_header_color());
    graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                       GRect(4, -2, bounds.size.w - 8, bounds.size.h + 2),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else {
    menu_cell_basic_header_draw(ctx, cell_layer, title);
  }
#endif
}

static void draw_menu_basic_row(GContext *ctx, const Layer *cell_layer,
                                const char *title, const char *subtitle) {
#if defined(PBL_ROUND)
  GRect bounds = layer_get_bounds(cell_layer);
  graphics_context_set_text_color(ctx, menu_row_text_color(cell_layer));
  graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     GRect(8, 0, bounds.size.w - 16, 24),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  if (subtitle && subtitle[0] != '\0') {
    graphics_draw_text(ctx, subtitle, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(8, 23, bounds.size.w - 16, bounds.size.h - 23),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
#else
  menu_cell_basic_draw(ctx, cell_layer, title, subtitle, NULL);
#endif
}

static int16_t main_get_cell_height(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (main_has_announcement() && cell_index->section == 1) return 48;
  int train_section = cell_index->section - main_train_section_offset();
  if (s_pinned_count > 0 && train_section == 1) {
    TrainItem *item = &s_pinned_trains[cell_index->row];
    int arr_lines = count_arrival_lines(item->arrival);
    if (arr_lines > 0) {
      // 26px top title+dep line + 16px per arrival row + 6px bottom breathing room
      return 32 + (arr_lines * 16);
    }
  }
  return 44;
}

static void main_draw_header(GContext *ctx, const Layer *cell_layer, uint16_t section_index, void *data) {
  const char *title = "";
  if (section_index == 0) {
    title = "Station (Select to Pick)";
  } else if (main_has_announcement() && section_index == 1) {
    static char announcement_header[32];
    snprintf(announcement_header, sizeof(announcement_header),
             "BART Alerts (%d)", s_announcement_count);
    title = announcement_header;
  } else {
    section_index -= main_train_section_offset();
    if (s_pinned_count > 0) {
      if (section_index == 1) title = "Favorite Routes";
      else if (section_index == 2) title = "Northbound";
      else if (section_index == 3) title = "Southbound";
    } else {
      if (section_index == 1) title = "Northbound";
      else if (section_index == 2) title = "Southbound";
    }
  }
  draw_menu_header(ctx, cell_layer, title);
}

// --- Helper: Draw Left-Bezel Curved Arc on Round Screens (or Bar on Rect) ---
static void draw_single_line_color_indicator(GContext *ctx, const Layer *cell_layer, GRect bounds, GColor color) {
#if defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, color);
#if defined(PBL_ROUND)
  GRect screen_rect = layer_convert_rect_to_screen(cell_layer, bounds);
  int16_t screen_w = PBL_DISPLAY_WIDTH;
  int16_t screen_h = PBL_DISPLAY_HEIGHT;
  int16_t cy = screen_h / 2;

  int16_t y_top = screen_rect.origin.y + 4;
  int16_t y_bot = screen_rect.origin.y + screen_rect.size.h - 4;
  if (y_bot <= y_top) return;

  int16_t inset = 4;
  int16_t r = cy - inset;
  if (y_top < inset) y_top = inset;
  if (y_bot > screen_h - inset) y_bot = screen_h - inset;
  if (y_bot <= y_top) return;

  int16_t dy_top = y_top - cy;
  int16_t dy_bot = y_bot - cy;

  int32_t r_sq = (int32_t)r * r;
  int32_t sq_top = r_sq - (int32_t)dy_top * dy_top;
  int32_t sq_bot = r_sq - (int32_t)dy_bot * dy_bot;
  if (sq_top < 0) sq_top = 0;
  if (sq_bot < 0) sq_bot = 0;

  int16_t x_top = 0, x_bot = 0;
  while ((int32_t)(x_top + 1) * (x_top + 1) <= sq_top) x_top++;
  while ((int32_t)(x_bot + 1) * (x_bot + 1) <= sq_bot) x_bot++;

  int32_t angle_bot = (atan2_lookup(dy_bot, -x_bot) + (TRIG_MAX_ANGLE / 4)) % TRIG_MAX_ANGLE;
  int32_t angle_top = (atan2_lookup(dy_top, -x_top) + (TRIG_MAX_ANGLE / 4)) % TRIG_MAX_ANGLE;
  if (angle_top <= angle_bot) angle_top += TRIG_MAX_ANGLE;

  GRect arc_rect = GRect(-screen_rect.origin.x + inset,
                         -screen_rect.origin.y + inset,
                         screen_w - (inset * 2),
                         screen_h - (inset * 2));
  graphics_fill_radial(ctx, arc_rect, GOvalScaleModeFitCircle, 6, angle_bot, angle_top);
#else
  int16_t stripe_height = bounds.size.h - 2;
  if (stripe_height < 1) stripe_height = 1;
  graphics_fill_rect(ctx, GRect(4, bounds.origin.y + 1, 5, stripe_height), 2, GCornersAll);
#endif
#endif
}

static void draw_line_color_indicator(GContext *ctx, const Layer *cell_layer, GRect bounds, TrainItem *item) {
  if (item->line_count > 1) {
    int16_t stripe_height = bounds.size.h / item->line_count;
    for (int i = 0; i < item->line_count; i++) {
      int16_t y = bounds.origin.y + i * stripe_height;
      int16_t height = i == item->line_count - 1
        ? bounds.size.h - i * stripe_height : stripe_height;
#if defined(PBL_COLOR)
      graphics_context_set_fill_color(ctx, item->line_colors[i]);
      graphics_fill_rect(ctx, GRect(PBL_IF_ROUND_ELSE(12, 4), y, 4, height), 0, GCornerNone);
#endif
    }
    return;
  }

  int count = 1;
  int16_t stripe_height = bounds.size.h / count;
  int16_t y = bounds.origin.y;

  for (int i = 0; i < count; i++) {
    int16_t segment_height = (i == count - 1) ? bounds.size.h - (stripe_height * i) : stripe_height;
    GRect segment = GRect(bounds.origin.x, y, bounds.size.w, segment_height);
    GColor color = item->line_count > 0 ? item->line_colors[i] : item->color;
    draw_single_line_color_indicator(ctx, cell_layer, segment, color);
    y += segment_height;
  }
}

static void main_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  GRect bounds = layer_get_bounds(cell_layer);

  if (cell_index->section == 0) {
    draw_menu_basic_row(ctx, cell_layer, s_current_station_name, s_current_station_sub);
    return;
  }
  if (main_has_announcement() && cell_index->section == 1) {
    draw_menu_basic_row(ctx, cell_layer, s_announcement_type, s_announcement_summary);
    return;
  }

  TrainItem *list = NULL;
  int count = 0;
  int train_section = cell_index->section - main_train_section_offset();

  if (s_pinned_count > 0) {
    if (train_section == 1) { list = s_pinned_trains; count = s_pinned_count; }
    else if (train_section == 2) { list = s_north_trains; count = s_north_count; }
    else if (train_section == 3) { list = s_south_trains; count = s_south_count; }
  } else {
    if (train_section == 1) { list = s_north_trains; count = s_north_count; }
    else if (train_section == 2) { list = s_south_trains; count = s_south_count; }
  }

  if (!list || count == 0) {
    draw_menu_basic_row(ctx, cell_layer, "Waiting for schedule...", "Or press Select above");
    return;
  }

  TrainItem *item = &list[cell_index->row];
  graphics_context_set_text_color(ctx, menu_row_text_color(cell_layer));

  GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);
  int x_pad = PBL_IF_ROUND_ELSE(32, 14);
  int text_w = bounds.size.w - (x_pad * 2);

  if (item->arrival[0] != '\0') {
    // Line 1: Route + Departures (bold); Lines 2+: Destination Arrivals (regular Gothic 14)
    int arr_h = bounds.size.h - 22;
    graphics_draw_text(ctx, item->title, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(x_pad, 1, text_w, 22), GTextOverflowModeTrailingEllipsis, align, NULL);
    graphics_draw_text(ctx, item->arrival, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(x_pad, 22, text_w, arr_h), GTextOverflowModeWordWrap, align, NULL);
  } else {
    graphics_draw_text(ctx, item->title, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(x_pad, 0, text_w, 26), GTextOverflowModeTrailingEllipsis, align, NULL);
    graphics_draw_text(ctx, item->subtitle, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       GRect(x_pad, 23, text_w, 20), GTextOverflowModeTrailingEllipsis, align, NULL);
  }

  draw_line_color_indicator(ctx, cell_layer, bounds, item);
}

static void detail_update_countdown(time_t now) {
  if (s_detail_is_following && s_detail_waiting_for_fallback) {
    s_detail_next_minutes = -1;
    s_detail_following_minutes = -1;
    s_detail_platform[0] = '\0';
    return;
  }

  int elapsed_minutes = (int)((now - s_detail_item.received_at) / 60);
  if (elapsed_minutes < 0) elapsed_minutes = 0;

  int train_index = s_detail_is_following
    ? s_detail_followed_train : s_detail_highlighted_train;
  if (s_detail_item.estimate_count > 0) {
    if (train_index < 0 || train_index >= s_detail_item.estimate_count) {
      train_index = 0;
    }
    TrainEstimate *estimate = &s_detail_item.estimates[train_index];
    if (estimate->minutes == ARRIVAL_TIME_INVALID) {
      s_detail_next_minutes = -1;
    } else {
      s_detail_next_minutes = (int)estimate->minutes - elapsed_minutes;
      if (s_detail_next_minutes < 0) s_detail_next_minutes = 0;
    }
    if (train_index + 1 < s_detail_item.estimate_count) {
      uint16_t following = s_detail_item.estimates[train_index + 1].minutes;
      if (following == ARRIVAL_TIME_INVALID) {
        s_detail_following_minutes = -1;
      } else {
        s_detail_following_minutes = (int)following - elapsed_minutes;
        if (s_detail_following_minutes < 0) s_detail_following_minutes = 0;
      }
    } else {
      s_detail_following_minutes = -1;
    }
    snprintf(s_detail_platform, sizeof(s_detail_platform), "%s", estimate->platform);
    return;
  }

  s_detail_next_minutes = s_detail_item.next_minutes;
  s_detail_following_minutes = s_detail_item.following_minutes;
  if (s_detail_next_minutes >= 0) s_detail_next_minutes -= elapsed_minutes;
  if (s_detail_following_minutes >= 0) s_detail_following_minutes -= elapsed_minutes;
  snprintf(s_detail_platform, sizeof(s_detail_platform), "%s", s_detail_item.platform);
}

static void detail_check_station_alert(void) {
  if (!s_detail_is_following || s_detail_waiting_for_fallback ||
      s_follow_alert_fired || s_follow_alert_minutes == 0 ||
      s_detail_next_minutes <= 0 ||
      s_detail_next_minutes > s_follow_alert_minutes) return;

  s_follow_alert_fired = true;
  if (s_follow_alert_vibration) {
    vibes_double_pulse();
  }
}

static void main_select_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (cell_index->section == 0) {
    send_cmd(10, NULL);
    window_stack_push(s_station_window, true);
    return;
  }
  if (main_has_announcement() && cell_index->section == 1) {
    window_stack_push(s_announcement_window, true);
    return;
  }

  TrainItem *list = NULL;
  int count = 0;
  int train_section = cell_index->section - main_train_section_offset();
  if (s_pinned_count > 0) {
    if (train_section == 1) { list = s_pinned_trains; count = s_pinned_count; }
    else if (train_section == 2) { list = s_north_trains; count = s_north_count; }
    else if (train_section == 3) { list = s_south_trains; count = s_south_count; }
  } else {
    if (train_section == 1) { list = s_north_trains; count = s_north_count; }
    else if (train_section == 2) { list = s_south_trains; count = s_south_count; }
  }

  if (!list || cell_index->row >= count) return;
  TrainItem *item = &list[cell_index->row];
  if (strcmp(item->title, "No Trains") == 0 || strcmp(item->title, "Unavailable") == 0) return;

  s_detail_item = *item;
  if (s_pinned_count > 0 && train_section == 1) {
    s_detail_direction = 2;
  } else if (s_pinned_count > 0) {
    s_detail_direction = train_section == 2 ? 0 : 1;
  } else {
    s_detail_direction = train_section == 1 ? 0 : 1;
  }
  s_detail_item_index = cell_index->row;
  s_detail_highlighted_train = 0;
  s_detail_followed_train = -1;
  s_detail_is_following = false;
  s_detail_is_station_following = false;
  s_detail_station_index = -1;
  detail_hide_selection_bar();
  s_detail_waiting_for_fallback = false;
  s_follow_alert_fired = false;
  s_detail_arrivals_loaded = false;
  s_detail_arrival_count = 0;
  s_detail_request_id++;
  s_arrival_highlighted = -1;
  s_arrival_scroll_offset = 0;
  s_arrival_visible_rows = 1;
  s_train_scroll_offset = 0;
  s_train_visible_rows = 1;
  detail_update_countdown(time(NULL));
  window_stack_push(s_detail_window, true);
}

static void main_select_long_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  vibes_short_pulse();
  send_cmd(12, NULL);
}

static GFont announcement_font(void) {
  if (s_announcement_font_size == ANNOUNCEMENT_FONT_SMALL) {
    return fonts_get_system_font(FONT_KEY_GOTHIC_14);
  }
  if (s_announcement_font_size == ANNOUNCEMENT_FONT_LARGE) {
    return fonts_get_system_font(FONT_KEY_GOTHIC_24);
  }
  return fonts_get_system_font(FONT_KEY_GOTHIC_18);
}

static GRect announcement_content_bounds(GRect bounds) {
  int band_depth = detail_clock_band_depth(bounds);
#if defined(PBL_ROUND)
  int diameter = bounds.size.w < bounds.size.h
    ? bounds.size.w : bounds.size.h;
  int inner_diameter = diameter - (2 * (band_depth + 2));
  int safe_side = inner_diameter * 7 / 10;
  if (safe_side < 1) safe_side = 1;
  return GRect((bounds.size.w - safe_side) / 2,
               (bounds.size.h - safe_side) / 2,
               safe_side, safe_side);
#else
  int inset = band_depth + 4;
  int width = bounds.size.w - (2 * inset);
  int height = bounds.size.h - (2 * inset);
  if (width < 1) width = 1;
  if (height < 1) height = 1;
  return GRect(inset, inset, width, height);
#endif
}

static void announcement_border_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  int diameter = bounds.size.w < bounds.size.h
    ? bounds.size.w : bounds.size.h;
  int band_depth = detail_clock_band_depth(bounds);
  if (band_depth > diameter / 2) band_depth = diameter / 2;

  graphics_context_set_fill_color(ctx, GColorYellow);
#if defined(PBL_ROUND)
  graphics_fill_circle(ctx, GPoint(bounds.size.w / 2, bounds.size.h / 2),
                       diameter / 2);
#else
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
#endif
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 2);
  for (int x = -bounds.size.h; x < bounds.size.w; x += 8) {
    graphics_draw_line(ctx, GPoint(x, 0),
                       GPoint(x + bounds.size.h, bounds.size.h));
  }

  graphics_context_set_fill_color(ctx, theme_bg_color());
#if defined(PBL_ROUND)
  int inner_radius = diameter / 2 - band_depth;
  if (inner_radius > 0) {
    graphics_fill_circle(ctx, GPoint(bounds.size.w / 2, bounds.size.h / 2),
                         inner_radius);
  }
#else
  GRect inner = GRect(band_depth, band_depth,
                      bounds.size.w - (2 * band_depth),
                      bounds.size.h - (2 * band_depth));
  if (inner.size.w > 0 && inner.size.h > 0) {
    graphics_fill_rect(ctx, inner, 0, GCornerNone);
  }
#endif
}

static void announcement_view_update(void) {
  if (s_announcement_window) {
    window_set_background_color(s_announcement_window, theme_bg_color());
  }
  if (!s_announcement_title_layer || !s_announcement_text_layer ||
      !s_announcement_scroll_layer) return;

  GColor fg = theme_fg_color();
  text_layer_set_background_color(s_announcement_title_layer, GColorClear);
  text_layer_set_text_color(s_announcement_title_layer, fg);
  text_layer_set_background_color(s_announcement_text_layer, GColorClear);
  text_layer_set_text_color(s_announcement_text_layer, fg);
  scroll_layer_set_shadow_hidden(s_announcement_scroll_layer, s_dark_mode);
  text_layer_set_text(s_announcement_title_layer, "Announcements");
  text_layer_set_text(s_announcement_text_layer, s_announcement_text);
  GRect bounds = layer_get_bounds(
    window_get_root_layer(s_announcement_window));
  GRect content = announcement_content_bounds(bounds);
  layer_set_frame(text_layer_get_layer(s_announcement_title_layer),
                  GRect(content.origin.x, content.origin.y, content.size.w, 20));
  int16_t scroll_height = content.size.h - 22;
  if (scroll_height < 1) scroll_height = 1;
  layer_set_frame(scroll_layer_get_layer(s_announcement_scroll_layer),
                  GRect(content.origin.x, content.origin.y + 22,
                        content.size.w, scroll_height));
  layer_set_frame(text_layer_get_layer(s_announcement_text_layer),
                  GRect(4, 0, content.size.w - 8, scroll_height));
  if (s_announcement_border_layer) {
    layer_mark_dirty(s_announcement_border_layer);
  }

  GFont font = announcement_font();
  text_layer_set_font(s_announcement_text_layer, font);

  GRect viewport = layer_get_bounds(
    scroll_layer_get_layer(s_announcement_scroll_layer));
  int16_t text_width = viewport.size.w - 8;
  if (text_width < 1) text_width = 1;
  GSize text_size = graphics_text_layout_get_content_size(
    s_announcement_text, font, GRect(0, 0, text_width, 10000),
    GTextOverflowModeWordWrap, GTextAlignmentLeft);
  if (text_size.h < viewport.size.h) text_size.h = viewport.size.h;
  text_layer_set_size(s_announcement_text_layer,
                      GSize(text_width, text_size.h));
  scroll_layer_set_content_size(s_announcement_scroll_layer,
                                GSize(viewport.size.w, text_size.h));
  scroll_layer_set_content_offset(s_announcement_scroll_layer, GPoint(0, 0),
                                  false);
}

static void announcement_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  s_announcement_border_layer = layer_create(bounds);
  layer_set_update_proc(s_announcement_border_layer,
                        announcement_border_update);
  layer_add_child(window_layer, s_announcement_border_layer);

  GRect content = announcement_content_bounds(bounds);
  s_announcement_title_layer = text_layer_create(
    GRect(content.origin.x, content.origin.y, content.size.w, 20));
  text_layer_set_font(s_announcement_title_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_announcement_title_layer,
                                GTextAlignmentCenter);
  layer_add_child(window_layer,
                  text_layer_get_layer(s_announcement_title_layer));

  int16_t scroll_height = content.size.h - 22;
  if (scroll_height < 1) scroll_height = 1;
  GRect scroll_bounds = GRect(content.origin.x, content.origin.y + 22,
                              content.size.w, scroll_height);
  s_announcement_scroll_layer = scroll_layer_create(scroll_bounds);
  s_announcement_text_layer = text_layer_create(
    GRect(4, 0, scroll_bounds.size.w - 8, scroll_bounds.size.h));
  text_layer_set_font(s_announcement_text_layer, announcement_font());
  text_layer_set_overflow_mode(s_announcement_text_layer,
                               GTextOverflowModeWordWrap);
  scroll_layer_add_child(s_announcement_scroll_layer,
                         text_layer_get_layer(s_announcement_text_layer));
  scroll_layer_set_click_config_onto_window(s_announcement_scroll_layer,
                                            window);
  layer_add_child(window_layer,
                  scroll_layer_get_layer(s_announcement_scroll_layer));
  announcement_view_update();
}

static void announcement_window_unload(Window *window) {
  if (s_announcement_text_layer) {
    text_layer_destroy(s_announcement_text_layer);
    s_announcement_text_layer = NULL;
  }
  if (s_announcement_scroll_layer) {
    scroll_layer_destroy(s_announcement_scroll_layer);
    s_announcement_scroll_layer = NULL;
  }
  if (s_announcement_title_layer) {
    text_layer_destroy(s_announcement_title_layer);
    s_announcement_title_layer = NULL;
  }
  if (s_announcement_border_layer) {
    layer_destroy(s_announcement_border_layer);
    s_announcement_border_layer = NULL;
  }
}

// --- Station Picker Menu Callbacks ---
static int16_t stn_get_header_height(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static void stn_draw_header(GContext *ctx, const Layer *cell_layer, uint16_t section_index, void *data) {
  draw_menu_header(ctx, cell_layer, s_gps_sorted ? "Stations (Nearest)" : "Stations (A-Z)");
}

static uint16_t stn_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return s_station_count;
}

static void stn_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  StationItem *stn = &s_stations[cell_index->row];
  draw_menu_basic_row(ctx, cell_layer, stn->name, stn->subtitle);
}

static void stn_select_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  StationItem *stn = &s_stations[cell_index->row];

  snprintf(s_current_station_name, sizeof(s_current_station_name), "%s", stn->name);
  snprintf(s_current_station_sub, sizeof(s_current_station_sub), "Fetching %s...", stn->abbr);
  s_pinned_count = 0;
  s_north_count = 0;
  s_south_count = 0;

  send_cmd(11, stn->abbr);
  window_stack_pop(true);
  menu_layer_set_selected_index(s_main_menu, MenuIndex(1, 0), MenuRowAlignCenter, false);
  menu_layer_reload_data(s_main_menu);
}

// --- Inbound AppMessage Handler ---
static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *cmd_t = dict_find(iter, MESSAGE_KEY_CMD);
  if (!cmd_t) return;
  int cmd = cmd_t->value->int32;

  if (cmd == 1) {
    Tuple *name_t = dict_find(iter, MESSAGE_KEY_STATION_NAME);
    Tuple *abbr_t = dict_find(iter, MESSAGE_KEY_STATION_ABBR);
    Tuple *alert_t = dict_find(iter, MESSAGE_KEY_FOLLOW_ALERT_MINUTES);
    if (name_t) snprintf(s_current_station_name, sizeof(s_current_station_name), "%s", name_t->value->cstring);
    if (abbr_t) snprintf(s_current_station_sub, sizeof(s_current_station_sub), "%s", abbr_t->value->cstring);
    if (alert_t) {
      int minutes = alert_t->value->int32;
      if (minutes == 0 || minutes == 5 || minutes == 10 ||
          minutes == 15 || minutes == 20 || minutes == 30 ||
          minutes == 45 || minutes == 60) {
        s_follow_alert_minutes = minutes;
        persist_write_int(PERSIST_KEY_FOLLOW_ALERT_MINUTES, minutes);
      }
    }
    if (s_detail_layer) {
      detail_update_countdown(time(NULL));
      detail_check_station_alert();
      layer_mark_dirty(s_detail_layer);
    }
    menu_layer_reload_data(s_main_menu);

  } else if (cmd == 6) {
    Tuple *count_t = dict_find(iter, MESSAGE_KEY_ANNOUNCEMENT_COUNT);
    Tuple *type_t = dict_find(iter, MESSAGE_KEY_ANNOUNCEMENT_TYPE);
    Tuple *summary_t = dict_find(iter, MESSAGE_KEY_ANNOUNCEMENT_SUMMARY);
    Tuple *text_t = dict_find(iter, MESSAGE_KEY_ANNOUNCEMENT_TEXT);
    s_announcement_count = count_t ? count_t->value->int32 : 0;
    if (s_announcement_count < 0) s_announcement_count = 0;
    if (type_t) {
      snprintf(s_announcement_type, sizeof(s_announcement_type), "%s",
               type_t->value->cstring);
    } else {
      s_announcement_type[0] = '\0';
    }
    if (summary_t) {
      snprintf(s_announcement_summary, sizeof(s_announcement_summary), "%s",
               summary_t->value->cstring);
    } else {
      s_announcement_summary[0] = '\0';
    }
    if (text_t) {
      snprintf(s_announcement_text, sizeof(s_announcement_text), "%s",
               text_t->value->cstring);
    } else {
      s_announcement_text[0] = '\0';
    }
    s_announcements_state_received = true;
    announcement_view_update();
    menu_layer_reload_data(s_main_menu);
    main_apply_default_selection();

  } else if (cmd == 4) {
    Tuple *position_t = dict_find(iter, MESSAGE_KEY_CLOCK_POSITION);
    Tuple *style_t = dict_find(iter, MESSAGE_KEY_CLOCK_STYLE);
    Tuple *large_clock_t = dict_find(iter, MESSAGE_KEY_CLOCK_LARGE);
    Tuple *color_blind_t = dict_find(iter, MESSAGE_KEY_COLOR_BLIND);
    Tuple *dark_mode_t = dict_find(iter, MESSAGE_KEY_DARK_MODE);
    Tuple *digital_clock_t = dict_find(iter, MESSAGE_KEY_CLOCK_DIGITAL);
    Tuple *analog_clock_t = dict_find(iter, MESSAGE_KEY_CLOCK_ANALOG);
    Tuple *label_size_t = dict_find(iter, MESSAGE_KEY_LABEL_SIZE);
    Tuple *countdown_size_t = dict_find(iter, MESSAGE_KEY_COUNTDOWN_SIZE);
    Tuple *vibration_t = dict_find(iter, MESSAGE_KEY_FOLLOW_VIBRATION);
    Tuple *alert_minutes_t = dict_find(iter, MESSAGE_KEY_FOLLOW_ALERT_MINUTES);
    Tuple *alert_vibration_t = dict_find(iter, MESSAGE_KEY_FOLLOW_ALERT_VIBRATION);
    Tuple *announcements_enabled_t =
      dict_find(iter, MESSAGE_KEY_ANNOUNCEMENTS_ENABLED);
    Tuple *default_section_t = dict_find(iter, MESSAGE_KEY_DEFAULT_SECTION);
    Tuple *announcement_font_size_t =
      dict_find(iter, MESSAGE_KEY_ANNOUNCEMENT_FONT_SIZE);
    if (position_t) {
      int position = position_t->value->int32;
      if (position == CLOCK_POSITION_TOP || position == CLOCK_POSITION_BOTTOM) {
        s_clock_position = position;
        persist_write_int(PERSIST_KEY_CLOCK_POSITION, position);
      }
    }
    if (style_t && !digital_clock_t && !analog_clock_t) {
      int style = style_t->value->int32;
      if (style == CLOCK_STYLE_DIGITAL || style == CLOCK_STYLE_ANALOG) {
        s_clock_style = style;
        s_clock_digital_enabled = style == CLOCK_STYLE_DIGITAL;
        s_clock_analog_enabled = style == CLOCK_STYLE_ANALOG;
      }
    }
    if (digital_clock_t) {
      s_clock_digital_enabled = digital_clock_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_CLOCK_DIGITAL, s_clock_digital_enabled);
    }
    if (analog_clock_t) {
      s_clock_analog_enabled = analog_clock_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_CLOCK_ANALOG, s_clock_analog_enabled);
    }
    if (large_clock_t) {
      s_clock_large = large_clock_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_CLOCK_LARGE, s_clock_large);
    }
    if (color_blind_t) {
      s_color_blind_mode = color_blind_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_COLOR_BLIND, s_color_blind_mode);
    }
    if (dark_mode_t) {
      s_dark_mode = dark_mode_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_DARK_MODE, s_dark_mode);
    }
    if (label_size_t) {
      int size = label_size_t->value->int32;
      if (size >= LABEL_SIZE_SMALL && size <= LABEL_SIZE_LARGE) {
        s_label_size = size;
        persist_write_int(PERSIST_KEY_LABEL_SIZE, size);
      }
    }
    if (countdown_size_t) {
      int size = countdown_size_t->value->int32;
      if (size >= COUNTDOWN_SIZE_SMALL && size <= COUNTDOWN_SIZE_LARGE) {
        s_countdown_size = size;
        persist_write_int(PERSIST_KEY_COUNTDOWN_SIZE, size);
      }
    }
    if (vibration_t) {
      int interval = vibration_t->value->int32;
      if (interval == 0 || interval == 1 || interval == 5 ||
          interval == 10 || interval == 15 || interval == 30) {
        s_follow_vibration_interval = interval;
        persist_write_int(PERSIST_KEY_FOLLOW_VIBRATION, interval);
      }
    }
    if (alert_minutes_t) {
      int minutes = alert_minutes_t->value->int32;
      if (minutes == 0 || minutes == 5 || minutes == 10 || minutes == 15 ||
          minutes == 20 || minutes == 30 || minutes == 45 || minutes == 60) {
        s_follow_alert_minutes = minutes;
        persist_write_int(PERSIST_KEY_FOLLOW_ALERT_MINUTES, minutes);
      }
    }
    if (alert_vibration_t) {
      s_follow_alert_vibration = alert_vibration_t->value->int32 != 0;
      persist_write_bool(PERSIST_KEY_FOLLOW_ALERT_VIBRATION,
                         s_follow_alert_vibration);
    }
    if (announcements_enabled_t) {
      s_announcements_enabled =
        announcements_enabled_t->value->int32 != 0;
    }
    if (default_section_t) {
      int section = default_section_t->value->int32;
      if (section >= DEFAULT_SECTION_STATION &&
          section <= DEFAULT_SECTION_SOUTHBOUND) {
        s_default_section = section;
      }
    }
    if (announcement_font_size_t) {
      int size = announcement_font_size_t->value->int32;
      if (size >= ANNOUNCEMENT_FONT_SMALL &&
          size <= ANNOUNCEMENT_FONT_LARGE) {
        s_announcement_font_size = size;
      }
    }
    s_default_selection_pending = true;
    s_favorites_state_received = false;
    s_announcements_state_received = false;
    apply_menu_theme(s_main_window, s_main_menu);
    apply_menu_theme(s_station_window, s_station_menu);
    menu_layer_reload_data(s_main_menu);
    main_apply_default_selection();
    announcement_view_update();
    if (s_detail_layer) {
      detail_check_station_alert();
      layer_mark_dirty(s_detail_layer);
    }

  } else if (cmd == 5) {
    Tuple *request_t = dict_find(iter, MESSAGE_KEY_REQUEST_ID);
    Tuple *count_t = dict_find(iter, MESSAGE_KEY_ARRIVAL_COUNT);
    Tuple *offset_t = dict_find(iter, MESSAGE_KEY_ARRIVAL_OFFSET);
    Tuple *data_t = dict_find(iter, MESSAGE_KEY_ARRIVAL_DATA);
    if (!request_t || !count_t || !offset_t || !data_t ||
        !s_detail_layer || !s_detail_is_following ||
        request_t->value->int32 != s_detail_request_id) return;

    int arrival_index = offset_t->value->int32;
    int total_count = count_t->value->int32;
    if (arrival_index < 0 || arrival_index > MAX_STATIONS ||
        total_count < 0 || total_count > MAX_STATIONS ||
        arrival_index > total_count) return;
    if (arrival_index == 0) {
      memset(s_detail_arrivals, 0, sizeof(s_detail_arrivals));
      s_detail_arrival_count = total_count;
      s_detail_arrivals_loaded = false;
    }

    const char *cursor = data_t->value->cstring;
    bool invalid_data = false;
    while (*cursor && arrival_index < total_count) {
      const char *station_end = strchr(cursor, ',');
      if (!station_end) {
        invalid_data = true;
        break;
      }
      size_t station_length = station_end - cursor;
      if (station_length == 0 || station_length >= sizeof(s_detail_arrivals[0].station)) {
        APP_LOG(APP_LOG_LEVEL_WARNING, "Invalid arrival station in message");
        invalid_data = true;
        break;
      }

      char *next_end;
      long next_time = strtol(station_end + 1, &next_end, 10);
      if (next_end == station_end + 1 || *next_end != ',') {
        APP_LOG(APP_LOG_LEVEL_WARNING, "Invalid next arrival time in message");
        invalid_data = true;
        break;
      }
      char *following_end;
      long following_time = strtol(next_end + 1, &following_end, 10);
      if (following_end == next_end + 1 ||
          (*following_end != ';' && *following_end != '\0')) {
        APP_LOG(APP_LOG_LEVEL_WARNING, "Invalid following arrival time in message");
        invalid_data = true;
        break;
      }

      ArrivalStop *stop = &s_detail_arrivals[arrival_index];
      memcpy(stop->station, cursor, station_length);
      stop->station[station_length] = '\0';
      stop->next_time = next_time >= 0 && next_time < 1440
        ? (uint16_t)next_time : ARRIVAL_TIME_INVALID;
      stop->following_time = following_time >= 0 && following_time < 1440
        ? (uint16_t)following_time : ARRIVAL_TIME_INVALID;
      arrival_index++;
      cursor = *following_end == ';' ? following_end + 1 : following_end;
    }
    if (invalid_data) {
      s_detail_arrival_count = 0;
      s_detail_arrivals_loaded = true;
    } else if (arrival_index >= total_count) {
      s_detail_arrivals_loaded = true;
    }
    layer_mark_dirty(s_detail_layer);

  } else if (cmd == 2) {
    Tuple *dir_t = dict_find(iter, MESSAGE_KEY_DIR_INDEX);
    Tuple *idx_t = dict_find(iter, MESSAGE_KEY_ITEM_INDEX);
    Tuple *cnt_t = dict_find(iter, MESSAGE_KEY_ITEM_COUNT);
    Tuple *tit_t = dict_find(iter, MESSAGE_KEY_ITEM_TITLE);
    Tuple *sub_t = dict_find(iter, MESSAGE_KEY_ITEM_SUBTITLE);
    Tuple *arr_t = dict_find(iter, MESSAGE_KEY_ITEM_ARRIVAL);
    Tuple *col_t = dict_find(iter, MESSAGE_KEY_LINE_COLOR);
    Tuple *next_t = dict_find(iter, MESSAGE_KEY_ITEM_NEXT_MINUTES);
    Tuple *following_t = dict_find(iter, MESSAGE_KEY_ITEM_FOLLOWING_MINUTES);
    Tuple *line_names_t = dict_find(iter, MESSAGE_KEY_ITEM_LINE_NAMES);
    Tuple *line_colors_t = dict_find(iter, MESSAGE_KEY_ITEM_LINE_COLORS);
    Tuple *platform_t = dict_find(iter, MESSAGE_KEY_ITEM_PLATFORM);
    Tuple *following_platform_t = dict_find(iter, MESSAGE_KEY_ITEM_FOLLOWING_PLATFORM);
    Tuple *term_t = dict_find(iter, MESSAGE_KEY_ITEM_TERM_ABBR);
    Tuple *estimate_data_t = dict_find(iter, MESSAGE_KEY_ITEM_TRAIN_DATA);

    if (!dir_t || !idx_t || !cnt_t) return;
    int dir = dir_t->value->int32;
    int idx = idx_t->value->int32;
    int cnt = cnt_t->value->int32;

    if (dir == 2 && cnt == 0) {
      s_pinned_count = 0;
      s_favorites_state_received = true;
      menu_layer_reload_data(s_main_menu);
      main_apply_default_selection();
      return;
    }

    if (idx < 0 || idx >= MAX_TRAINS) return;

    TrainItem *target = NULL;
    if (dir == 0) {
      s_north_count = cnt;
      target = &s_north_trains[idx];
    } else if (dir == 1) {
      s_south_count = cnt;
      target = &s_south_trains[idx];
    } else if (dir == 2) {
      s_pinned_count = cnt;
      s_favorites_state_received = true;
      target = &s_pinned_trains[idx];
    }

    if (!target) return;
    if (tit_t) snprintf(target->title, sizeof(target->title), "%s", tit_t->value->cstring);
    if (sub_t) snprintf(target->subtitle, sizeof(target->subtitle), "%s", sub_t->value->cstring);
    if (arr_t) snprintf(target->arrival, sizeof(target->arrival), "%s", arr_t->value->cstring);
    else target->arrival[0] = '\0';
    if (line_names_t) snprintf(target->line_names, sizeof(target->line_names), "%s", line_names_t->value->cstring);
    else target->line_names[0] = '\0';
    if (platform_t) snprintf(target->platform, sizeof(target->platform), "%s", platform_t->value->cstring);
    else target->platform[0] = '\0';
    if (following_platform_t) {
      snprintf(target->following_platform, sizeof(target->following_platform), "%s",
               following_platform_t->value->cstring);
    } else {
      target->following_platform[0] = '\0';
    }
    if (term_t) snprintf(target->term_abbr, sizeof(target->term_abbr), "%s",
                         term_t->value->cstring);
    else target->term_abbr[0] = '\0';
    target->estimate_count = 0;
    if (estimate_data_t) {
      const char *cursor = estimate_data_t->value->cstring;
      while (*cursor && target->estimate_count < MAX_DETAIL_TRAINS) {
        char *minutes_end;
        long minutes = strtol(cursor, &minutes_end, 10);
        if (minutes_end == cursor || *minutes_end != ',') break;
        const char *platform_start = minutes_end + 1;
        const char *platform_end = strchr(platform_start, ',');
        if (!platform_end) break;
        char *color_end;
        unsigned long color = strtoul(platform_end + 1, &color_end, 10);
        if (color_end == platform_end + 1 ||
            (*color_end != ',' && *color_end != ';' && *color_end != '\0')) break;
        if (*color_end != ';' && *color_end != '\0') break;

        TrainEstimate *estimate = &target->estimates[target->estimate_count];
        estimate->minutes = minutes >= 0 && minutes < ARRIVAL_TIME_INVALID
          ? (uint16_t)minutes : ARRIVAL_TIME_INVALID;
        size_t platform_length = platform_end - platform_start;
        if (platform_length >= sizeof(estimate->platform)) {
          platform_length = sizeof(estimate->platform) - 1;
        }
        memcpy(estimate->platform, platform_start, platform_length);
        estimate->platform[platform_length] = '\0';
        estimate->color = color <= 0xffffff ? (uint32_t)color : 0xffffff;
        target->estimate_count++;
        cursor = *color_end == ';' ? color_end + 1 : color_end;
      }
    }
    target->next_minutes = next_t ? next_t->value->int32 : -1;
    target->following_minutes = following_t ? following_t->value->int32 : -1;
    target->received_at = time(NULL);
    target->line_count = 0;

#if defined(PBL_COLOR)
    target->color = col_t ? GColorFromHEX(col_t->value->int32) : GColorWhite;
#else
    target->color = GColorBlack;
#endif
    if (line_colors_t) {
      const char *cursor = line_colors_t->value->cstring;
      while (*cursor && target->line_count < MAX_LINE_COLORS) {
        char *end;
        unsigned long color = strtoul(cursor, &end, 10);
        if (end == cursor) break;
#if defined(PBL_COLOR)
        target->line_colors[target->line_count] = GColorFromHEX(color);
#else
        target->line_colors[target->line_count] = GColorBlack;
#endif
        target->line_count++;
        if (*end != ',') break;
        cursor = end + 1;
      }
      if (target->line_count > 0) target->color = target->line_colors[0];
    }
    menu_layer_reload_data(s_main_menu);
    main_apply_default_selection();
    if (s_detail_waiting_for_fallback && dir == s_detail_direction) {
      detail_resume_with_next_estimate(target, idx);
    }

  } else if (cmd == 3) {
    Tuple *idx_t = dict_find(iter, MESSAGE_KEY_ITEM_INDEX);
    Tuple *cnt_t = dict_find(iter, MESSAGE_KEY_ITEM_COUNT);
    Tuple *name_t = dict_find(iter, MESSAGE_KEY_STATION_NAME);
    Tuple *abbr_t = dict_find(iter, MESSAGE_KEY_STATION_ABBR);
    Tuple *sub_t = dict_find(iter, MESSAGE_KEY_ITEM_SUBTITLE);

    if (!idx_t || !cnt_t) return;
    int idx = idx_t->value->int32;
    if (idx < 0 || idx >= MAX_STATIONS) return;

    s_station_count = cnt_t->value->int32 > MAX_STATIONS ? MAX_STATIONS : cnt_t->value->int32;
    if (name_t) snprintf(s_stations[idx].name, sizeof(s_stations[idx].name), "%s", name_t->value->cstring);
    if (abbr_t) snprintf(s_stations[idx].abbr, sizeof(s_stations[idx].abbr), "%s", abbr_t->value->cstring);
    if (sub_t) {
      snprintf(s_stations[idx].subtitle, sizeof(s_stations[idx].subtitle), "%s", sub_t->value->cstring);
    }

    if (idx == s_station_count - 1) {
      s_gps_sorted = true;
      if (s_station_menu) menu_layer_reload_data(s_station_menu);
    }
  }
}

// --- Windows Setup ---
static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_main_menu = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_main_menu, NULL, (MenuLayerCallbacks){
    .get_num_sections = main_get_num_sections,
    .get_num_rows = main_get_num_rows,
    .get_header_height = main_get_header_height,
    .get_cell_height = main_get_cell_height,
    .draw_header = main_draw_header,
    .draw_row = main_draw_row,
    .select_click = main_select_click,
    .select_long_click = main_select_long_click,
  });
  menu_layer_set_center_focused(s_main_menu, PBL_IF_ROUND_ELSE(true, false));
  apply_menu_theme(window, s_main_menu);
  menu_layer_set_selected_index(s_main_menu,
                                MenuIndex(main_default_section_index(), 0),
                                MenuRowAlignCenter, false);
  menu_layer_set_click_config_onto_window(s_main_menu, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_main_menu));
}

static void main_window_unload(Window *window) {
  menu_layer_destroy(s_main_menu);
  s_main_menu = NULL;
}

static void station_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_station_menu = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_station_menu, NULL, (MenuLayerCallbacks){
    .get_header_height = stn_get_header_height,
    .draw_header = stn_draw_header,
    .get_num_rows = stn_get_num_rows,
    .draw_row = stn_draw_row,
    .select_click = stn_select_click,
  });
  menu_layer_set_center_focused(s_station_menu, PBL_IF_ROUND_ELSE(true, false));
  apply_menu_theme(window, s_station_menu);
  menu_layer_set_click_config_onto_window(s_station_menu, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_station_menu));
}

static void station_window_unload(Window *window) {
  menu_layer_destroy(s_station_menu);
  s_station_menu = NULL;
}

static void detail_advance_after_missed_train(time_t now) {
  if (!s_detail_is_following || s_detail_waiting_for_fallback ||
      s_detail_next_minutes > 0) return;

  int elapsed = (int)((now - s_detail_item.received_at) / 60);
  if (elapsed < 0) elapsed = 0;
  for (int i = s_detail_followed_train + 1;
       i < s_detail_item.estimate_count; i++) {
    uint16_t minutes = s_detail_item.estimates[i].minutes;
    if (minutes == ARRIVAL_TIME_INVALID || (int)minutes - elapsed <= 0) continue;

    s_detail_followed_train = i;
    s_follow_started_at = now;
    s_last_vibration_elapsed = -1;
    s_follow_alert_fired = false;
    s_detail_request_id++;
    s_detail_arrivals_loaded = false;
    s_detail_arrival_count = 0;
    s_arrival_highlighted = 0;
    s_arrival_scroll_offset = 0;
    detail_update_countdown(now);
    detail_check_station_alert();
    request_followed_train_arrivals();
    layer_mark_dirty(s_detail_layer);
    return;
  }

  s_detail_waiting_for_fallback = true;
  detail_update_countdown(now);
  send_cmd(12, NULL);
}

static void detail_update_timer_callback(void *data) {
  s_detail_timer = NULL;
  time_t now = time(NULL);
  detail_update_countdown(now);
  detail_advance_after_missed_train(now);
  detail_check_station_alert();
  if (s_detail_is_following && s_follow_vibration_interval > 0 &&
      s_detail_next_minutes > 0 && s_follow_started_at > 0) {
    int elapsed = (int)((now - s_follow_started_at) / 60);
    if (elapsed > 0 && elapsed % s_follow_vibration_interval == 0 &&
        elapsed != s_last_vibration_elapsed) {
      vibes_short_pulse();
      s_last_vibration_elapsed = elapsed;
    }
  }
  layer_mark_dirty(s_detail_layer);
  uint32_t delay = (60 - (now % 60)) * 1000;
  s_detail_timer = app_timer_register(delay, detail_update_timer_callback, NULL);
}

static int detail_label_font_ceiling(void) {
  if (s_label_size == LABEL_SIZE_SMALL) return 18;
  if (s_label_size == LABEL_SIZE_MEDIUM) return 24;
  return 34;
}

static GRect detail_safe_text_rect(GRect bounds, int inset, int y, int height) {
#if defined(PBL_ROUND)
  int center_x = bounds.size.w / 2;
  int center_y = bounds.size.h / 2;
  int radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2 - inset - 2;
  int top_delta = abs(y + 2 - center_y);
  int bottom_delta = abs(y + height - 3 - center_y);
  int delta = top_delta > bottom_delta ? top_delta : bottom_delta;
  if (radius <= 0 || delta >= radius) return GRect(center_x, y, 0, height);

  int32_t radius_squared = (int32_t)radius * radius;
  int32_t delta_squared = (int32_t)delta * delta;
  int half_width = 0;
  while ((int32_t)(half_width + 1) * (half_width + 1) + delta_squared <= radius_squared) {
    half_width++;
  }
  int width = half_width * 2 - 6;
  if (width < 0) width = 0;
  return GRect(center_x - width / 2, y, width, height);
#else
  int x_pad = inset + 3;
  int width = bounds.size.w - x_pad * 2;
  return GRect(x_pad, y, width, height);
#endif
}

static GFont detail_font_for_texts_at_size(const char **texts, int text_count,
                                           int max_width, int max_height,
                                           int size, int *font_height) {
  static const char *keys[] = {
    FONT_KEY_GOTHIC_28, FONT_KEY_GOTHIC_24, FONT_KEY_GOTHIC_18,
    FONT_KEY_GOTHIC_14, FONT_KEY_GOTHIC_09
  };
  int first = size == LABEL_SIZE_LARGE ? 0
    : size == LABEL_SIZE_MEDIUM ? 2
    : size == LABEL_SIZE_SMALL ? 3 : 4;
  for (int i = first; i < 5; i++) {
    GFont font = fonts_get_system_font(keys[i]);
    GSize line_size = graphics_text_layout_get_content_size(
      "Ag", font, GRect(0, 0, 500, 100),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
    if (line_size.h > max_height) continue;
    bool fits = true;
    for (int j = 0; j < text_count; j++) {
      GSize text_size = graphics_text_layout_get_content_size(
        texts[j], font, GRect(0, 0, 500, 100),
        GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
      if (text_size.w > max_width || text_size.h > max_height) {
        fits = false;
        break;
      }
    }
    if (fits) {
      *font_height = line_size.h;
      return font;
    }
  }
  GSize fallback_size = graphics_text_layout_get_content_size(
    "Ag", fonts_get_system_font(FONT_KEY_GOTHIC_14), GRect(0, 0, 500, 100),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  *font_height = fallback_size.h;
  return fonts_get_system_font(FONT_KEY_GOTHIC_14);
}

static GFont detail_font_for_texts(const char **texts, int text_count,
                                   int max_width, int max_height, int *font_height) {
  return detail_font_for_texts_at_size(texts, text_count, max_width, max_height,
                                       s_label_size, font_height);
}

static void detail_draw_selection_bar(GContext *ctx, GRect bounds, int inset,
                                      int y, int height) {
  if (height <= 0) return;
  graphics_context_set_fill_color(ctx, GColorWhite);
#if defined(PBL_ROUND)
  int diameter = bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h;
  int radius = diameter / 2 - inset + 1;
  if (radius <= 0) return;
  int center_x = bounds.size.w / 2;
  int center_y = bounds.size.h / 2;
  int radius_squared = radius * radius;
  for (int row = 0; row < height; row++) {
    int row_y = y + row;
    if (row_y < 0 || row_y >= bounds.size.h) continue;
    int delta_y = abs(row_y - center_y);
    int delta_y_squared = delta_y * delta_y;
    if (delta_y_squared >= radius_squared) continue;
    int half_width = 0;
    while ((half_width + 1) * (half_width + 1) + delta_y_squared <=
           radius_squared) {
      half_width++;
    }
    if (half_width > 0) {
      graphics_fill_rect(ctx,
                         GRect(center_x - half_width, row_y,
                               half_width * 2, 1),
                         0, GCornerNone);
    }
  }
#else
  graphics_fill_rect(ctx, GRect(inset, y, bounds.size.w - inset * 2, height),
                     0, GCornerNone);
#endif
}

static void detail_draw_arrival_pair(GContext *ctx, int y, const char *station,
                                     const char *next_time, const char *following_time,
                                     GRect bounds, int inset, int max_font_height,
                                     bool highlighted, int *height) {
  bool has_following = following_time[0] != '\0';
  GRect safe_rect = detail_safe_text_rect(bounds, inset, y, max_font_height);
  GRect following_rect = detail_safe_text_rect(bounds, inset, y + max_font_height,
                                                max_font_height);
  int safe_width = safe_rect.size.w;
  if (has_following && following_rect.size.w < safe_width) {
    safe_width = following_rect.size.w;
  }
  safe_rect = GRect(bounds.size.w / 2 - safe_width / 2, y, safe_width, max_font_height);
  int safe_station_width = safe_rect.size.w / 2;
  const char *row_texts[] = {
    station, next_time, station, following_time
  };
  int row_text_count = has_following ? 4 : 2;
  int row_height = 14;
  int font_size = highlighted ? s_label_size : (int)s_label_size - 1;
  GFont row_font = detail_font_for_texts_at_size(
    row_texts, row_text_count, safe_station_width, max_font_height, font_size,
    &row_height);
  if (highlighted) {
    detail_draw_selection_bar(ctx, bounds, inset, y,
                              row_height * (has_following ? 2 : 1));
  }
  GRect station_rect = GRect(safe_rect.origin.x, y, safe_station_width, row_height);
  GRect time_rect = GRect(safe_rect.origin.x + safe_station_width, y,
                          safe_rect.size.w - safe_station_width, row_height);

  graphics_context_set_text_color(ctx, highlighted ? GColorBlack : GColorWhite);
  graphics_draw_text(ctx, station, row_font, station_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, next_time, row_font, time_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  *height = row_height;

  if (has_following) {
    graphics_context_set_text_color(ctx, highlighted ? GColorBlack : GColorDarkGray);
    graphics_draw_text(ctx, station, row_font,
                       GRect(safe_rect.origin.x, y + row_height,
                             safe_station_width, row_height),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_draw_text(ctx, following_time, row_font,
                       GRect(safe_rect.origin.x + safe_station_width, y + row_height,
                             safe_rect.size.w - safe_station_width, row_height),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    *height += row_height;
  }
}

#if defined(PBL_ROUND)
static int detail_clock_scale(GRect bounds) {
  int scale = bounds.size.w >= 180 && bounds.size.h >= 180 ? 3 : 2;
  return s_clock_large ? scale + 1 : scale;
}
#endif

static int detail_clock_band_depth(GRect bounds) {
#if defined(PBL_ROUND)
  return 5 * detail_clock_scale(bounds);
#else
  return s_clock_large ? 30 : 22;
#endif
}

static int detail_border_gap(GRect bounds) {
  (void)bounds;
  return 1;
}

static int detail_border_depth(GRect bounds, int count) {
  int gap = detail_border_gap(bounds);
  int depth = detail_clock_band_depth(bounds);
  int minimum_depth = count + (count - 1) * gap;
  return depth > minimum_depth ? depth : minimum_depth;
}

static int detail_border_segment_width(GRect bounds, int count, int segment) {
  int available = detail_border_depth(bounds, count)
    - (count - 1) * detail_border_gap(bounds);
  int base = available / count;
  return base + (segment < available % count ? 1 : 0);
}

static int detail_border_segment_inset(GRect bounds, int count, int segment) {
  int inset = 0;
  for (int i = 0; i < segment; i++) {
    inset += detail_border_segment_width(bounds, count, i) + detail_border_gap(bounds);
  }
  return inset;
}

static int detail_border_content_inset(GRect bounds, int count) {
  return 2 + detail_border_depth(bounds, count);
}

#if !defined(PBL_ROUND)
static void detail_fill_round_rect(GContext *ctx, GRect bounds, int radius) {
  int max_radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2;
  if (radius > max_radius) radius = max_radius;
  if (radius <= 0) {
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    return;
  }

  if (bounds.size.w > radius * 2) {
    graphics_fill_rect(ctx,
                       GRect(bounds.origin.x + radius, bounds.origin.y,
                             bounds.size.w - radius * 2, bounds.size.h),
                       0, GCornerNone);
  }
  if (bounds.size.h > radius * 2) {
    graphics_fill_rect(ctx,
                       GRect(bounds.origin.x, bounds.origin.y + radius,
                             bounds.size.w, bounds.size.h - radius * 2),
                       0, GCornerNone);
  }

  graphics_fill_circle(ctx, GPoint(bounds.origin.x + radius,
                                   bounds.origin.y + radius), radius);
  graphics_fill_circle(ctx, GPoint(bounds.origin.x + bounds.size.w - radius - 1,
                                   bounds.origin.y + radius), radius);
  graphics_fill_circle(ctx, GPoint(bounds.origin.x + radius,
                                   bounds.origin.y + bounds.size.h - radius - 1), radius);
  graphics_fill_circle(ctx, GPoint(bounds.origin.x + bounds.size.w - radius - 1,
                                   bounds.origin.y + bounds.size.h - radius - 1), radius);
}
#endif

static void detail_draw_border(GContext *ctx, GRect bounds) {
  int count = s_detail_item.line_count > 0 ? s_detail_item.line_count : 1;
  for (int i = 0; i < count; i++) {
    GColor color = s_detail_item.line_count > 0
      ? s_detail_item.line_colors[i] : s_detail_item.color;
    graphics_context_set_stroke_color(ctx, color);
    graphics_context_set_fill_color(ctx, color);
    int inset = detail_border_segment_inset(bounds, count, i);
    int width = detail_border_segment_width(bounds, count, i);
    GRect frame = GRect(inset, inset, bounds.size.w - inset * 2, bounds.size.h - inset * 2);
#if defined(PBL_ROUND)
    graphics_fill_radial(ctx, frame, GOvalScaleModeFitCircle, width, 0, TRIG_MAX_ANGLE);
#else
    int outer_radius = 8 - inset;
    if (outer_radius < 3) outer_radius = 3;
    int inner_radius = outer_radius - width;
    if (inner_radius < 3) inner_radius = 3;
    detail_fill_round_rect(ctx, frame, outer_radius);
    GRect inner = GRect(frame.origin.x + width, frame.origin.y + width,
                        frame.size.w - width * 2, frame.size.h - width * 2);
    if (inner.size.w > 0 && inner.size.h > 0) {
      graphics_context_set_fill_color(ctx, GColorBlack);
      detail_fill_round_rect(ctx, inner, inner_radius);
    }
#endif
  }
}

static int detail_clock_reserve(GRect bounds) {
  (void)bounds;
  if (!s_clock_digital_enabled) return 0;
  return 3;
}

static void detail_get_clock_text(char *text, size_t size) {
  time_t now = time(NULL);
  struct tm *local_time = localtime(&now);
  if (!local_time) {
    snprintf(text, size, "--:--");
    return;
  }

  if (clock_is_24h_style()) {
    snprintf(text, size, "%02d:%02d", local_time->tm_hour, local_time->tm_min);
  } else {
    int hour = local_time->tm_hour % 12;
    if (hour == 0) hour = 12;
    snprintf(text, size, "%d:%02d", hour, local_time->tm_min);
  }
}

#if defined(PBL_ROUND)
static uint8_t detail_clock_glyph_row(char character, int row) {
  static const uint8_t digits[10][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7},
    {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2},
    {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}
  };
  if (character >= '0' && character <= '9') return digits[character - '0'][row];
  if (character == ':' && (row == 1 || row == 3)) return 2;
  if (character == '-' && row == 2) return 7;
  return 0;
}

static void detail_draw_curved_clock(GContext *ctx, GRect bounds, const char *text) {
  int scale = detail_clock_scale(bounds);
  int glyph_height = 5 * scale;
  int advance = 4 * scale;
  int text_width = strlen(text) * advance;
  int orbit = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2
    - glyph_height / 2;
  if (orbit <= 0) return;

  int center_x = bounds.size.w / 2;
  int center_y = bounds.size.h / 2;
  graphics_context_set_fill_color(ctx, GColorWhite);
  for (int i = 0; text[i]; i++) {
    int tangent_offset = i * advance + advance / 2 - text_width / 2;
    int arc_angle = tangent_offset * 10430 / orbit;
    int32_t x_offset = sin_lookup(arc_angle) * orbit / TRIG_MAX_RATIO;
    int32_t y_offset = cos_lookup(arc_angle) * orbit / TRIG_MAX_RATIO;
    int glyph_x = center_x + x_offset;
    int glyph_y = center_y + (s_clock_position == CLOCK_POSITION_TOP ? -y_offset : y_offset);
    int orientation = s_clock_position == CLOCK_POSITION_TOP ? arc_angle : -arc_angle;
    int32_t sine = sin_lookup(orientation);
    int32_t cosine = cos_lookup(orientation);

    for (int row = 0; row < 5; row++) {
      uint8_t pixels = detail_clock_glyph_row(text[i], row);
      for (int column = 0; column < 3; column++) {
        if (!(pixels & (1 << (2 - column)))) continue;
        int local_x = (column - 1) * scale;
        int local_y = (row - 2) * scale;
        int pixel_x = glyph_x
          + (local_x * cosine - local_y * sine) / TRIG_MAX_RATIO;
        int pixel_y = glyph_y
          + (local_x * sine + local_y * cosine) / TRIG_MAX_RATIO;
        graphics_fill_rect(ctx, GRect(pixel_x - scale / 2, pixel_y - scale / 2,
                                      scale, scale), 0, GCornerNone);
      }
    }
  }
}

static void detail_draw_round_tick(GContext *ctx, GRect bounds, int outer_inset,
                                   int ring_depth, int angle_degrees,
                                   int width_degrees, GColor color) {
  int32_t center_angle = DEG_TO_TRIGANGLE(angle_degrees);
  int32_t half_width = DEG_TO_TRIGANGLE(width_degrees) / 2;
  GRect frame = GRect(outer_inset, outer_inset,
                      bounds.size.w - outer_inset * 2,
                      bounds.size.h - outer_inset * 2);
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_radial(ctx, frame, GOvalScaleModeFitCircle, ring_depth,
                       center_angle - half_width, center_angle + half_width);
}
#else
static void detail_draw_rect_tick(GContext *ctx, GRect bounds, int outer_inset,
                                 int ring_depth, int angle_degrees,
                                 int width_degrees, GColor color) {
  int width = bounds.size.w - outer_inset * 2;
  int height = bounds.size.h - outer_inset * 2;
  int perimeter = 2 * (width + height);
  int quarter_length = perimeter / 4;
  int angle = angle_degrees % 360;
  if (angle < 0) angle += 360;
  int quadrant = angle / 90;
  int offset = (angle % 90) * quarter_length / 90;
  int marker_length = width_degrees * perimeter / 360;
  if (marker_length < 1) marker_length = 1;

  GRect marker;
  if (quadrant == 0 && offset < width / 2) {
    marker = GRect(outer_inset + width / 2 + offset - marker_length / 2, outer_inset,
                   marker_length, ring_depth);
  } else if (quadrant == 0) {
    marker = GRect(outer_inset + width - ring_depth,
                   outer_inset + offset - width / 2, ring_depth, marker_length);
  } else if (quadrant == 1 && offset < height / 2) {
    marker = GRect(outer_inset + width - ring_depth,
                   outer_inset + height / 2 + offset - marker_length / 2,
                   ring_depth, marker_length);
  } else if (quadrant == 1) {
    marker = GRect(outer_inset + width - (offset - height / 2) - marker_length / 2,
                   outer_inset + height - ring_depth, marker_length, ring_depth);
  } else if (quadrant == 2 && offset < width / 2) {
    marker = GRect(outer_inset + width / 2 - offset - marker_length / 2,
                   outer_inset + height - ring_depth, marker_length, ring_depth);
  } else if (quadrant == 2) {
    marker = GRect(outer_inset,
                   outer_inset + height - (offset - width / 2) - marker_length / 2,
                   ring_depth, marker_length);
  } else if (offset < height / 2) {
    marker = GRect(outer_inset, outer_inset + height / 2 - offset - marker_length / 2,
                   ring_depth, marker_length);
  } else {
    marker = GRect(outer_inset + width / 2 - (offset - height / 2) - marker_length / 2,
                   outer_inset, marker_length, ring_depth);
  }
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, marker, 0, GCornerNone);
}
#endif

static void detail_draw_analog_clock(GContext *ctx, GRect bounds, int color_count) {
  int ring_depth = detail_border_depth(bounds, color_count);
  time_t now = time(NULL);
  struct tm *local_time = localtime(&now);
  if (!local_time) return;

  for (int hour = 0; hour < 12; hour++) {
    int mark_width = hour % 3 == 0 ? 4 : 2;
#if defined(PBL_ROUND)
    detail_draw_round_tick(ctx, bounds, 0, ring_depth, hour * 30, mark_width, GColorBlack);
#else
    detail_draw_rect_tick(ctx, bounds, 0, ring_depth, hour * 30, mark_width, GColorBlack);
#endif
  }

  int hour_angle = ((local_time->tm_hour % 12) * 60 + local_time->tm_min) / 2;
  int minute_angle = local_time->tm_min * 6;
  int minute_depth = (ring_depth + 1) / 2;
  int hour_depth = ring_depth - minute_depth;
  if (hour_depth == 0) {
    hour_depth = 1;
    minute_depth = ring_depth - hour_depth;
  }
#if defined(PBL_ROUND)
  detail_draw_round_tick(ctx, bounds, minute_depth, hour_depth,
                        hour_angle, 5, GColorWhite);
  detail_draw_round_tick(ctx, bounds, 0, minute_depth,
                        minute_angle, 2, GColorWhite);
#else
  detail_draw_rect_tick(ctx, bounds, minute_depth, hour_depth,
                        hour_angle, 5, GColorWhite);
  detail_draw_rect_tick(ctx, bounds, 0, minute_depth,
                        minute_angle, 2, GColorWhite);
#endif
}

static void detail_draw_clock(GContext *ctx, GRect bounds, int color_count) {
  if (s_clock_analog_enabled) {
    detail_draw_analog_clock(ctx, bounds, color_count);
  }
  if (!s_clock_digital_enabled) return;

  char text[8];
  detail_get_clock_text(text, sizeof(text));
#if defined(PBL_ROUND)
  int scale = detail_clock_scale(bounds);
  int glyph_height = 5 * scale;
  int advance = 4 * scale;
  int text_width = strlen(text) * advance;
  int ring_depth = detail_border_depth(bounds, color_count);
  int orbit = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2
    - glyph_height / 2;
  int cutout_depth = ring_depth + 2;
  if (orbit > 0) {
    int half_angle = (text_width / 2 + 4) * 10430 / orbit;
    int center_angle = s_clock_position == CLOCK_POSITION_TOP
      ? 0 : TRIG_MAX_ANGLE / 2;
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_radial(ctx, bounds, GOvalScaleModeFitCircle, cutout_depth,
                         center_angle - half_angle, center_angle + half_angle);
  }
  detail_draw_curved_clock(ctx, bounds, text);
#else
  int clock_height = detail_clock_band_depth(bounds);
  int ring_depth = detail_border_depth(bounds, color_count);
  int notch_height = ring_depth;
  int y = s_clock_position == CLOCK_POSITION_TOP
    ? 0 : bounds.size.h - clock_height;
  GFont clock_font = fonts_get_system_font(
    s_clock_large ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  GSize text_size = graphics_text_layout_get_content_size(
    text, clock_font,
    GRect(0, 0, bounds.size.w, clock_height), GTextOverflowModeTrailingEllipsis,
    GTextAlignmentCenter);
  int notch_width = text_size.w + 8;
  if (notch_width > bounds.size.w) notch_width = bounds.size.w;
  int notch_x = (bounds.size.w - notch_width) / 2;
  int notch_y = s_clock_position == CLOCK_POSITION_TOP
    ? 0 : bounds.size.h - ring_depth;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(notch_x, notch_y, notch_width, notch_height),
                     0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, text, clock_font,
                     GRect(0, y, bounds.size.w, clock_height),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
#endif
}

static void detail_draw_color_label(GContext *ctx, GRect bounds, int color_count) {
  const char *label = s_detail_item.line_names;
  if (!s_color_blind_mode || !label[0]) return;

  int ring_depth = detail_border_depth(bounds, color_count);
  int max_width = bounds.size.w - 8;
#if defined(PBL_ROUND)
  max_width /= 2;
#endif
  const char *label_texts[] = {label};
  int font_height = 14;
  GFont font = detail_font_for_texts(label_texts, 1, max_width, ring_depth, &font_height);
  GSize text_size = graphics_text_layout_get_content_size(
    label, font, GRect(0, 0, max_width, ring_depth),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
  int notch_width = text_size.w + 6;
  if (notch_width > max_width) notch_width = max_width;
  int x = (bounds.size.w - notch_width) / 2;
  bool at_top = !s_clock_digital_enabled ||
    s_clock_position == CLOCK_POSITION_BOTTOM;
  int y = at_top ? (ring_depth - font_height) / 2
                 : bounds.size.h - ring_depth + (ring_depth - font_height) / 2;

#if defined(PBL_ROUND)
  int radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2;
  int orbit = radius - ring_depth / 2;
  int half_angle = (notch_width / 2 + 3) * 10430 / orbit;
  int center_angle = at_top ? 0 : TRIG_MAX_ANGLE / 2;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_radial(ctx, bounds, GOvalScaleModeFitCircle, ring_depth + 1,
                       center_angle - half_angle, center_angle + half_angle);
#else
  int notch_y = at_top ? 0 : bounds.size.h - ring_depth;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(x, notch_y, notch_width, ring_depth), 0, GCornerNone);
#endif
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, label, font, GRect(x, y, notch_width, font_height),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void detail_format_arrival_time(uint16_t minutes, char *text, size_t size) {
  if (minutes == ARRIVAL_TIME_INVALID || minutes >= 1440) {
    snprintf(text, size, "--");
    return;
  }

  int hour = minutes / 60;
  int minute = minutes % 60;
  if (clock_is_24h_style()) {
    snprintf(text, size, "%02d:%02d", hour, minute);
  } else {
    char meridiem = hour >= 12 ? 'p' : 'a';
    hour %= 12;
    if (hour == 0) hour = 12;
    snprintf(text, size, "%d:%02d%c", hour, minute, meridiem);
  }
}

static bool detail_get_arrival_values(int row, char *station, size_t station_size,
                                      char *next_time, size_t next_time_size,
                                      char *following_time, size_t following_time_size) {
  if (!s_detail_arrivals_loaded || row < 0 || row >= s_detail_arrival_count) {
    return false;
  }
  ArrivalStop *stop = &s_detail_arrivals[row];
  snprintf(station, station_size, "%s", stop->station);
  detail_format_arrival_time(stop->next_time, next_time, next_time_size);
  if (stop->following_time != ARRIVAL_TIME_INVALID) {
    detail_format_arrival_time(stop->following_time, following_time,
                               following_time_size);
  } else {
    following_time[0] = '\0';
  }
  return true;
}

static bool detail_get_candidate_arrivals(int index, char *text,
                                          size_t text_size) {
  if (!text || text_size == 0 || index < 0 ||
      index >= s_detail_item.estimate_count || !s_detail_item.arrival[0]) {
    return false;
  }
  TrainEstimate *estimate = &s_detail_item.estimates[index];
  if (estimate->minutes == ARRIVAL_TIME_INVALID) return false;

  text[0] = '\0';
  const char *line = s_detail_item.arrival;
  while (*line) {
    const char *line_end = strchr(line, '\n');
    if (!line_end) line_end = line + strlen(line);
    const char *separator = memchr(line, ':', line_end - line);
    if (separator && separator > line && separator - line < 8) {
      const char *duration_start = memchr(separator + 1, '(',
                                          line_end - (separator + 1));
      if (duration_start) {
        char *duration_end;
        long trip_minutes = strtol(duration_start + 1, &duration_end, 10);
        if (duration_end != duration_start + 1 && duration_end < line_end &&
            *duration_end == 'm' && trip_minutes >= 0) {
          time_t arrival_epoch = s_detail_item.received_at +
            ((long)estimate->minutes + trip_minutes) * 60;
          struct tm *arrival_tm = localtime(&arrival_epoch);
          if (arrival_tm) {
            char arrival_time[12];
            detail_format_arrival_time(
              (uint16_t)(arrival_tm->tm_hour * 60 + arrival_tm->tm_min),
              arrival_time, sizeof(arrival_time));
            size_t used = strlen(text);
            int written = snprintf(text + used, text_size - used,
                                   "%s%.*s %s", used ? ", " : "",
                                   (int)(separator - line), line, arrival_time);
            if (written < 0 || (size_t)written >= text_size - used) break;
          }
        }
      } else if (line_end - line > 3 && strncmp(line, "To ", 3) == 0) {
        size_t used = strlen(text);
        int written = snprintf(text + used, text_size - used, "%s%.*s --",
                               used ? ", " : "", (int)(line_end - line - 3),
                               line + 3);
        if (written < 0 || (size_t)written >= text_size - used) break;
      }
    }
    line = *line_end ? line_end + 1 : line_end;
  }
  return text[0] != '\0';
}

static int detail_current_arrival_count(void) {
  return s_detail_arrivals_loaded ? s_detail_arrival_count : 0;
}

static const char *detail_station_name(const char *abbr) {
  for (int i = 0; i < s_station_count; i++) {
    if (strcmp(s_stations[i].abbr, abbr) == 0) return s_stations[i].name;
  }
  int default_count = sizeof(s_default_stations) / sizeof(s_default_stations[0]);
  for (int i = 0; i < default_count; i++) {
    if (strcmp(s_default_stations[i].abbr, abbr) == 0) {
      return s_default_stations[i].name;
    }
  }
  return abbr;
}

static int detail_station_arrival_count(int station_index) {
  if (!s_detail_arrivals_loaded || station_index < 0 ||
      station_index >= s_detail_arrival_count) return 0;
  ArrivalStop *stop = &s_detail_arrivals[station_index];
  if (s_detail_item.estimate_count == 0) {
    return (stop->next_time != ARRIVAL_TIME_INVALID ? 1 : 0) +
      (stop->following_time != ARRIVAL_TIME_INVALID ? 1 : 0);
  }
  if (s_detail_followed_train < 0 ||
      s_detail_followed_train >= s_detail_item.estimate_count ||
      stop->next_time == ARRIVAL_TIME_INVALID) return 0;

  int count = 0;
  for (int i = s_detail_followed_train;
       i < s_detail_item.estimate_count; i++) {
    if (s_detail_item.estimates[i].minutes != ARRIVAL_TIME_INVALID) count++;
  }
  return count;
}

static bool detail_get_station_train_times(int station_index, int row,
                                           char *text, size_t text_size) {
  if (!s_detail_arrivals_loaded || station_index < 0 ||
      station_index >= s_detail_arrival_count || row < 0 ||
      !text || text_size == 0) return false;
  ArrivalStop *stop = &s_detail_arrivals[station_index];
  uint16_t arrival_minutes = ARRIVAL_TIME_INVALID;
  int departure_minutes = -1;
  if (s_detail_item.estimate_count == 0) {
    int current_row = 0;
    if (stop->next_time != ARRIVAL_TIME_INVALID) {
      if (current_row++ == row) {
        arrival_minutes = stop->next_time;
        departure_minutes = s_detail_next_minutes;
      }
    }
    if (current_row <= row && stop->following_time != ARRIVAL_TIME_INVALID) {
      if (current_row == row) {
        arrival_minutes = stop->following_time;
        departure_minutes = s_detail_following_minutes;
      }
      current_row++;
    }
    if (current_row <= row) return false;
  } else {
    if (s_detail_followed_train < 0 ||
        s_detail_followed_train >= s_detail_item.estimate_count ||
        stop->next_time == ARRIVAL_TIME_INVALID) return false;
    uint16_t followed_minutes =
      s_detail_item.estimates[s_detail_followed_train].minutes;
    if (followed_minutes == ARRIVAL_TIME_INVALID) return false;
    int current_row = 0;
    for (int i = s_detail_followed_train;
         i < s_detail_item.estimate_count; i++) {
      uint16_t estimate_minutes = s_detail_item.estimates[i].minutes;
      if (estimate_minutes == ARRIVAL_TIME_INVALID) continue;
      if (current_row++ != row) continue;
      int elapsed_minutes = (int)((time(NULL) - s_detail_item.received_at) / 60);
      if (elapsed_minutes < 0) elapsed_minutes = 0;
      departure_minutes = (int)estimate_minutes - elapsed_minutes;
      if (departure_minutes < 0) departure_minutes = 0;
      int minutes = (int)stop->next_time +
        (int)estimate_minutes - (int)followed_minutes;
      minutes %= 1440;
      if (minutes < 0) minutes += 1440;
      arrival_minutes = (uint16_t)minutes;
      break;
    }
    if (current_row <= row) return false;
  }
  if (arrival_minutes == ARRIVAL_TIME_INVALID || departure_minutes < 0) {
    return false;
  }
  char arrival_time[12];
  detail_format_arrival_time(arrival_minutes, arrival_time, sizeof(arrival_time));
  int written = snprintf(text, text_size, "%dm - %s", departure_minutes,
                         arrival_time);
  return written >= 0 && (size_t)written < text_size;
}

static int detail_candidate_count(void) {
  if (s_detail_item.estimate_count > 0) return s_detail_item.estimate_count;
  return s_detail_item.next_minutes >= 0
    ? (s_detail_item.following_minutes >= 0 ? 2 : 1) : 0;
}

static void detail_hide_selection_bar(void) {
  s_detail_selection_visible = false;
  if (s_detail_selection_timer) {
    app_timer_cancel(s_detail_selection_timer);
    s_detail_selection_timer = NULL;
  }
}

static void detail_show_selection_bar(void) {
  s_detail_selection_visible = true;
  if (s_detail_selection_timer) {
    app_timer_cancel(s_detail_selection_timer);
  }
  s_detail_selection_timer = app_timer_register(4000, detail_selection_timeout, NULL);
  if (!s_detail_selection_timer) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Unable to schedule selection-bar timeout");
  }
}

static void detail_selection_timeout(void *context) {
  (void)context;
  s_detail_selection_timer = NULL;
  s_detail_selection_visible = false;
  if (s_detail_layer) layer_mark_dirty(s_detail_layer);
}

static void detail_move_arrival_highlight(int direction) {
  if (s_detail_is_station_following) {
    int count = detail_station_arrival_count(s_detail_station_index);
    if (count <= 0) return;
    int visible = s_station_arrival_visible_rows > 0
      ? s_station_arrival_visible_rows : 1;
    int max_offset = count > visible ? count - visible : 0;
    if (direction > 0) {
      s_station_arrival_scroll_offset =
        s_station_arrival_scroll_offset < max_offset
          ? s_station_arrival_scroll_offset + 1 : 0;
    } else {
      s_station_arrival_scroll_offset =
        s_station_arrival_scroll_offset > 0
          ? s_station_arrival_scroll_offset - 1 : max_offset;
    }
    layer_mark_dirty(s_detail_layer);
    return;
  }

  if (!s_detail_selection_visible) {
    detail_show_selection_bar();
    layer_mark_dirty(s_detail_layer);
    return;
  }
  detail_show_selection_bar();

  if (!s_detail_is_following) {
    int count = detail_candidate_count();
    if (count <= 0) return;
    int current = s_detail_highlighted_train;
    if (current < 0 || current >= count) {
      current = direction > 0 ? 0 : count - 1;
    } else {
      current = (current + direction + count) % count;
    }
    s_detail_highlighted_train = current;
    detail_update_countdown(time(NULL));

    int visible = s_train_visible_rows > 0 ? s_train_visible_rows : 1;
    if (current < s_train_scroll_offset) {
      s_train_scroll_offset = current;
    } else if (current >= s_train_scroll_offset + visible) {
      s_train_scroll_offset = current - visible + 1;
    }
    layer_mark_dirty(s_detail_layer);
    return;
  }

  int count = detail_current_arrival_count();
  if (count <= 0) return;

  int current = s_arrival_highlighted;
  if (current < 0) {
    current = direction > 0 ? 0 : count - 1;
  } else {
    current = (current + direction + count) % count;
  }
  s_arrival_highlighted = current;

  int visible = s_arrival_visible_rows > 0 ? s_arrival_visible_rows : 1;
  if (current < s_arrival_scroll_offset) {
    s_arrival_scroll_offset = current;
  } else if (current >= s_arrival_scroll_offset + visible) {
    s_arrival_scroll_offset = current - visible + 1;
  }
  layer_mark_dirty(s_detail_layer);
}

static void detail_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  detail_move_arrival_highlight(-1);
}

static void detail_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  detail_move_arrival_highlight(1);
}

static void detail_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  if (s_detail_is_station_following) return;
  if (!s_detail_selection_visible) {
    detail_show_selection_bar();
    layer_mark_dirty(s_detail_layer);
    return;
  }
  if (s_detail_is_following) {
    int count = detail_current_arrival_count();
    if (s_arrival_highlighted < 0 || s_arrival_highlighted >= count) return;
    s_detail_station_index = s_arrival_highlighted;
    s_station_arrival_scroll_offset = 0;
    s_detail_is_station_following = true;
    detail_hide_selection_bar();
  } else {
    int count = detail_candidate_count();
    if (count <= 0) {
      detail_hide_selection_bar();
      return;
    }
    if (s_detail_highlighted_train < 0 ||
        s_detail_highlighted_train >= count) {
      s_detail_highlighted_train = 0;
    }
    s_detail_followed_train = s_detail_highlighted_train;
    s_detail_is_following = true;
    s_detail_is_station_following = false;
    s_detail_waiting_for_fallback = false;
    s_detail_request_id++;
    s_detail_arrivals_loaded = false;
    s_detail_arrival_count = 0;
    s_arrival_highlighted = 0;
    s_arrival_scroll_offset = 0;
    s_follow_started_at = time(NULL);
    s_last_vibration_elapsed = -1;
    s_follow_alert_fired = false;
    detail_update_countdown(s_follow_started_at);
    if (s_detail_next_minutes > 0) {
      detail_check_station_alert();
      request_followed_train_arrivals();
      layer_mark_dirty(s_detail_layer);
    } else {
      detail_advance_after_missed_train(s_follow_started_at);
    }
    detail_hide_selection_bar();
  }
  detail_update_countdown(time(NULL));
  layer_mark_dirty(s_detail_layer);
}

static void detail_back_click_handler(ClickRecognizerRef recognizer, void *context) {
  (void)recognizer;
  (void)context;
  if (s_detail_is_station_following) {
    s_detail_is_station_following = false;
    s_arrival_highlighted = s_detail_station_index;
    s_arrival_scroll_offset = 0;
    if (s_arrival_highlighted >= s_arrival_visible_rows) {
      s_arrival_scroll_offset =
        s_arrival_highlighted - s_arrival_visible_rows + 1;
    }
    detail_show_selection_bar();
  } else if (s_detail_is_following) {
    int followed_train = s_detail_followed_train;
    s_detail_is_following = false;
    s_detail_is_station_following = false;
    s_detail_waiting_for_fallback = false;
    s_detail_request_id++;
    s_detail_arrivals_loaded = false;
    s_detail_arrival_count = 0;
    s_detail_highlighted_train = followed_train;
    s_detail_followed_train = -1;
    s_follow_started_at = 0;
    s_last_vibration_elapsed = -1;
    s_follow_alert_fired = false;
    detail_hide_selection_bar();
    detail_update_countdown(time(NULL));
  } else {
    detail_hide_selection_bar();
    menu_layer_set_selected_index(s_main_menu, MenuIndex(0, 0),
                                  MenuRowAlignCenter, false);
    window_stack_pop(true);
    return;
  }
  layer_mark_dirty(s_detail_layer);
}

static void detail_click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, detail_back_click_handler);
  window_single_click_subscribe(BUTTON_ID_UP, detail_up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, detail_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, detail_select_click_handler);
}

static int detail_candidate_minutes(int index) {
  int elapsed = (int)((time(NULL) - s_detail_item.received_at) / 60);
  if (elapsed < 0) elapsed = 0;
  if (index >= 0 && index < s_detail_item.estimate_count) {
    uint16_t minutes = s_detail_item.estimates[index].minutes;
    if (minutes == ARRIVAL_TIME_INVALID) return -1;
    int remaining = (int)minutes - elapsed;
    return remaining > 0 ? remaining : 0;
  }
  if (index == 0) return s_detail_next_minutes;
  if (index == 1) return s_detail_following_minutes;
  return -1;
}

static void detail_draw_train_candidate(GContext *ctx, int index, int y,
                                        GRect bounds, int inset, int max_height,
                                        bool selected, int *row_height) {
  char text[160];
  char arrival_text[128];
  bool has_favorite_arrivals = detail_get_candidate_arrivals(
    index, arrival_text, sizeof(arrival_text));
  int minutes = detail_candidate_minutes(index);
  const char *platform = index < s_detail_item.estimate_count
    ? s_detail_item.estimates[index].platform : "";
  if (minutes >= 0 && has_favorite_arrivals) {
    snprintf(text, sizeof(text), "%dm %s %s", minutes,
             s_detail_item.term_abbr, arrival_text);
  } else if (minutes >= 0 && platform[0]) {
    snprintf(text, sizeof(text), "%dm %s P%s", minutes,
             s_detail_item.term_abbr, platform);
  } else if (minutes >= 0) {
    snprintf(text, sizeof(text), "%dm %s", minutes, s_detail_item.term_abbr);
  } else {
    snprintf(text, sizeof(text), "%s --", s_detail_item.term_abbr);
  }

  GRect safe_rect = detail_safe_text_rect(bounds, inset, y, max_height);
  int font_height = 14;
  int font_size = selected ? s_label_size : (int)s_label_size - 1;
  GFont font = detail_font_for_texts_at_size(
    (const char *[]){text}, 1, safe_rect.size.w, max_height, font_size,
    &font_height);
  *row_height = font_height + 2;
  if (selected) {
    detail_draw_selection_bar(ctx, bounds, inset, y, *row_height);
  }
  graphics_context_set_text_color(ctx, selected ? GColorBlack : GColorWhite);
  graphics_draw_text(ctx, text, font,
                     GRect(safe_rect.origin.x, y, safe_rect.size.w, font_height),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void detail_draw(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  detail_draw_border(ctx, bounds);

  int color_count = s_detail_item.line_count > 0 ? s_detail_item.line_count : 1;
  int inset = detail_border_content_inset(bounds, color_count);
  detail_draw_clock(ctx, bounds, color_count);
  detail_draw_color_label(ctx, bounds, color_count);
#if defined(PBL_ROUND)
  int radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2 - inset - 2;
  int center_y = bounds.size.h / 2;
  int top = center_y - radius + 6;
  int bottom = center_y + radius - 20;
#else
  int top = inset + 2;
  int bottom = bounds.size.h - inset - 2;
#endif
  if (s_clock_position == CLOCK_POSITION_TOP) {
    top += detail_clock_reserve(bounds);
  } else {
    bottom -= detail_clock_reserve(bounds);
  }

  char next_text[40];
  int candidate_count = detail_candidate_count();
  if (s_detail_is_station_following &&
      s_detail_station_index >= 0 &&
      s_detail_station_index < s_detail_arrival_count) {
    snprintf(next_text, sizeof(next_text), "%s",
             detail_station_name(
               s_detail_arrivals[s_detail_station_index].station));
  } else if (s_detail_is_following && s_detail_waiting_for_fallback) {
    snprintf(next_text, sizeof(next_text), "FINDING NEXT");
  } else if (s_detail_is_following && s_detail_following_minutes >= 0) {
    snprintf(next_text, sizeof(next_text), "NEXT %dm", s_detail_following_minutes);
  } else if (s_detail_is_following) {
    snprintf(next_text, sizeof(next_text), "NO FOLLOWING");
  } else if (candidate_count == 0) {
    snprintf(next_text, sizeof(next_text), "NO TRAINS");
  } else {
    snprintf(next_text, sizeof(next_text), "TRAIN %d/%d",
             s_detail_highlighted_train + 1, candidate_count);
  }
  int label_max_height = detail_label_font_ceiling();
  GRect next_label_rect = detail_safe_text_rect(bounds, inset, top, label_max_height);
  const char *next_texts[] = {next_text};
  int next_label_height = 14;
  GFont next_label_font = detail_font_for_texts(next_texts, 1, next_label_rect.size.w,
                                                 label_max_height,
                                                 &next_label_height);
  if (next_label_height > bounds.size.h - top) {
    next_label_height = 0;
  }

  char countdown[12];
  bool show_hours = s_detail_is_following && s_detail_next_minutes >= 60;
  if (show_hours) {
    snprintf(countdown, sizeof(countdown), "%d:%02d",
             s_detail_next_minutes / 60, s_detail_next_minutes % 60);
  } else if (s_detail_next_minutes == 0) {
    snprintf(countdown, sizeof(countdown), "NOW");
  } else if (s_detail_next_minutes > 0) {
    snprintf(countdown, sizeof(countdown), "%d", s_detail_next_minutes);
  } else {
    snprintf(countdown, sizeof(countdown), "--");
  }
  bool show_minutes_suffix = s_detail_next_minutes > 0 && !show_hours;
  char secondary_text[32];
  bool has_platform = !s_detail_is_station_following &&
    s_detail_platform[0] != '\0' &&
    (s_detail_is_following || !s_detail_item.arrival[0]);
  bool has_secondary = has_platform;
  if (has_platform) {
    snprintf(secondary_text, sizeof(secondary_text), "PLATFORM %s",
             s_detail_platform);
  }
  int secondary_height = 0;
  GFont secondary_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  if (has_secondary) {
    GRect secondary_space = detail_safe_text_rect(bounds, inset, bounds.size.h / 2,
                                                   label_max_height);
    const char *secondary_texts[] = {secondary_text};
    secondary_font = detail_font_for_texts(secondary_texts, 1,
                                           secondary_space.size.w,
                                           label_max_height,
                                           &secondary_height);
  }
  int secondary_gap = has_secondary ? 3 : 0;
  static const int countdown_heights[] = {32, 48, 63};
  int countdown_font_index = s_countdown_size;
  GFont countdown_font = NULL;
  int countdown_height = 28;
  int minimum_center_height = 28 + secondary_gap + secondary_height;
  int top_info_height = next_label_height;
  int available_for_list = bottom - (top + top_info_height + minimum_center_height);
  if (available_for_list < 18 && next_label_height > 0) {
    top_info_height = 0;
    next_label_height = 0;
    available_for_list = bottom - (top + top_info_height + minimum_center_height);
  }

  int list_start = s_detail_is_station_following
    ? s_station_arrival_scroll_offset
    : s_detail_is_following ? s_arrival_scroll_offset : s_train_scroll_offset;
  int list_total = s_detail_is_station_following
    ? detail_station_arrival_count(s_detail_station_index)
    : s_detail_is_following ? detail_current_arrival_count() : candidate_count;
  if (list_start >= list_total) {
    list_start = 0;
    if (s_detail_is_station_following) s_station_arrival_scroll_offset = 0;
  }
  int rows_to_draw = 0;
  int list_block_height = 0;
  int list_font_height = label_max_height;
  int row_gap = 2;
  if (list_total > 0 && available_for_list > 0) {
    bool fit_all_rows = !s_detail_is_following || s_detail_is_station_following;
    int desired_rows = s_detail_is_station_following
      ? list_total - list_start
      : s_detail_is_following ? list_total : list_total - list_start;
    if (!s_detail_is_following && desired_rows > 3) desired_rows = 3;
    int best_visible = 0;
    int best_height = 0;
    int best_font_height = label_max_height;
    int minimum_font_height = s_detail_is_following &&
      !s_detail_is_station_following ? 18 : 12;
    for (int font_height = label_max_height;
         font_height >= minimum_font_height; font_height -= 2) {
      int used_height = 0;
      int visible = 0;
      int scan_end = s_detail_is_following
        ? list_total : list_start + desired_rows;
      if (scan_end > list_total) scan_end = list_total;
      for (int i = list_start; i < scan_end; i++) {
        int row_height;
        if (s_detail_is_station_following) {
          char station_times[32];
          if (!detail_get_station_train_times(s_detail_station_index, i,
                                              station_times,
                                              sizeof(station_times))) {
            break;
          }
          row_height = font_height + 2;
        } else if (s_detail_is_following) {
          char station[16];
          char next_time[16];
          char following_time[16];
          if (!detail_get_arrival_values(i, station, sizeof(station), next_time,
                                         sizeof(next_time), following_time,
                                         sizeof(following_time))) {
            break;
          }
          row_height = (font_height - 1) * (following_time[0] ? 2 : 1);
        } else {
          row_height = font_height + 2;
        }
        int proposed = used_height + (visible > 0 ? row_gap : 0) + row_height;
        if (proposed > available_for_list) break;
        used_height = proposed;
        visible++;
      }
      if (visible > best_visible) {
        best_visible = visible;
        best_height = used_height;
        best_font_height = font_height;
      }
      if (fit_all_rows ? visible >= desired_rows : visible > 0) {
        rows_to_draw = visible;
        list_block_height = used_height;
        list_font_height = font_height;
        break;
      }
    }
    if (fit_all_rows && rows_to_draw == 0 && best_visible > 0) {
      rows_to_draw = best_visible;
      list_block_height = best_height;
      list_font_height = best_font_height;
    }
  }
  if (s_detail_is_station_following) {
    s_station_arrival_visible_rows = rows_to_draw > 0 ? rows_to_draw : 1;
  } else if (s_detail_is_following) {
    s_arrival_visible_rows = rows_to_draw > 0 ? rows_to_draw : 1;
  } else {
    s_train_visible_rows = rows_to_draw > 0 ? rows_to_draw : 1;
  }
  if (s_detail_is_following && !s_detail_arrivals_loaded &&
      list_block_height == 0 && available_for_list >= 18) {
    list_block_height = 18;
  }
  if (s_detail_is_following && s_detail_arrivals_loaded &&
      list_total == 0 && available_for_list >= 18) {
    list_block_height = 18;
  }

  if (next_label_height > 0) {
    graphics_context_set_text_color(ctx, GColorWhite);
    graphics_draw_text(ctx, next_text, next_label_font,
                       detail_safe_text_rect(bounds, inset, top, next_label_height),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
  int list_top = bottom - list_block_height;
  int center_top = top + top_info_height;
  int center_bottom = list_top;
  int center_height = center_bottom - center_top;
  while (countdown_font_index >= COUNTDOWN_SIZE_SMALL) {
    int candidate_height = countdown_heights[countdown_font_index];
    GFont candidate_font = s_countdown_fonts[countdown_font_index];
    if (candidate_font &&
        center_height >= candidate_height + secondary_gap + secondary_height) {
      countdown_font = candidate_font;
      countdown_height = candidate_height;
      break;
    }
    countdown_font_index--;
  }
  if (!countdown_font) {
    countdown_font = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
    countdown_height = 28;
  }
  int countdown_block_height = countdown_height + secondary_gap + secondary_height;
  int countdown_y = center_top + (center_height - countdown_block_height) / 2;

  graphics_context_set_text_color(ctx, GColorWhite);
  GRect countdown_rect = detail_safe_text_rect(bounds, inset, countdown_y, countdown_height);
  GSize countdown_size = graphics_text_layout_get_content_size(
    countdown, countdown_font, GRect(0, 0, countdown_rect.size.w, countdown_height),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int number_width = countdown_size.w;
  if (number_width > countdown_rect.size.w) number_width = countdown_rect.size.w;
  int suffix_width = show_minutes_suffix ? 16 : 0;
  int combined_width = number_width + (show_minutes_suffix ? suffix_width + 2 : 0);
  int countdown_x = countdown_rect.origin.x + (countdown_rect.size.w - combined_width) / 2;
  graphics_draw_text(ctx, countdown, countdown_font,
                     GRect(countdown_x, countdown_y, number_width, countdown_height),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  if (show_minutes_suffix) {
    graphics_draw_text(ctx, "m", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(countdown_x + number_width + 2,
                             countdown_y + countdown_height - 18,
                             suffix_width, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
  if (has_secondary) {
    graphics_context_set_text_color(ctx, GColorWhite);
    graphics_draw_text(ctx, secondary_text, secondary_font,
                       detail_safe_text_rect(bounds, inset,
                                             countdown_y + countdown_height + secondary_gap,
                                             secondary_height),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  if (list_block_height == 0) return;
  if (s_detail_is_following) {
    if (!s_detail_arrivals_loaded) {
      graphics_context_set_text_color(ctx, GColorWhite);
      graphics_draw_text(ctx, "Loading stops...",
                         fonts_get_system_font(FONT_KEY_GOTHIC_14),
                         detail_safe_text_rect(bounds, inset, list_top, list_block_height),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      return;
    }
    if (rows_to_draw == 0) {
      graphics_context_set_text_color(ctx, GColorWhite);
      graphics_draw_text(ctx, "No stop times",
                         fonts_get_system_font(FONT_KEY_GOTHIC_14),
                         detail_safe_text_rect(bounds, inset, list_top, list_block_height),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      return;
    }
    int y = list_top;
    if (s_detail_is_station_following) {
      for (int i = 0; i < rows_to_draw; i++) {
        int row = list_start + i;
        char station_times[32];
        if (!detail_get_station_train_times(s_detail_station_index, row,
                                            station_times,
                                            sizeof(station_times))) break;
        GRect safe_rect = detail_safe_text_rect(bounds, inset, y,
                                                list_font_height);
        int text_height = 14;
        GFont arrival_font = detail_font_for_texts_at_size(
          (const char *[]){station_times}, 1, safe_rect.size.w,
          list_font_height, s_label_size, &text_height);
        graphics_context_set_text_color(ctx, GColorWhite);
        graphics_draw_text(ctx, station_times, arrival_font,
                           GRect(safe_rect.origin.x, y, safe_rect.size.w,
                                 text_height),
                           GTextOverflowModeTrailingEllipsis,
                           GTextAlignmentCenter, NULL);
        y += list_font_height + 2 + (i < rows_to_draw - 1 ? row_gap : 0);
      }
    } else {
      for (int i = 0; i < rows_to_draw; i++) {
        int row = list_start + i;
        char station[16];
        char next_time[16];
        char following_time[16];
        if (!detail_get_arrival_values(row, station, sizeof(station), next_time,
                                       sizeof(next_time), following_time,
                                       sizeof(following_time))) break;
        int pair_height = 0;
        detail_draw_arrival_pair(ctx, y, station, next_time, following_time,
                                 bounds, inset, list_font_height,
                                 s_detail_selection_visible &&
                                   row == s_arrival_highlighted,
                                 &pair_height);
        y += pair_height + (i < rows_to_draw - 1 ? row_gap : 0);
      }
    }
  } else {
    int y = list_top;
    for (int i = 0; i < rows_to_draw; i++) {
      int row = list_start + i;
      int row_height = 0;
      detail_draw_train_candidate(ctx, row, y, bounds, inset, list_font_height,
                                  s_detail_selection_visible &&
                                    row == s_detail_highlighted_train,
                                  &row_height);
      y += row_height + (i < rows_to_draw - 1 ? row_gap : 0);
    }
  }
}

static void detail_window_load(Window *window) {
  s_countdown_fonts[COUNTDOWN_SIZE_SMALL] = fonts_load_custom_font(
    resource_get_handle(RESOURCE_ID_FONT_VCR_OSD_MONO_32));
  s_countdown_fonts[COUNTDOWN_SIZE_MEDIUM] = fonts_load_custom_font(
    resource_get_handle(RESOURCE_ID_FONT_VCR_OSD_MONO_48));
  s_countdown_fonts[COUNTDOWN_SIZE_LARGE] = fonts_load_custom_font(
    resource_get_handle(RESOURCE_ID_FONT_VCR_OSD_MONO_63));
  for (int i = 0; i < 3; i++) {
    if (!s_countdown_fonts[i]) {
      APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to load countdown font size %d", i);
    }
  }
  window_set_click_config_provider(window, detail_click_config_provider);
  Layer *window_layer = window_get_root_layer(window);
  s_detail_layer = layer_create(layer_get_bounds(window_layer));
  layer_set_update_proc(s_detail_layer, detail_draw);
  layer_add_child(window_layer, s_detail_layer);
  layer_mark_dirty(s_detail_layer);
  time_t now = time(NULL);
  uint32_t delay = (60 - (now % 60)) * 1000;
  s_detail_timer = app_timer_register(delay, detail_update_timer_callback, NULL);
}

static void detail_window_unload(Window *window) {
  detail_hide_selection_bar();
  if (s_detail_timer) {
    app_timer_cancel(s_detail_timer);
    s_detail_timer = NULL;
  }
  layer_destroy(s_detail_layer);
  s_detail_layer = NULL;
  for (int i = 0; i < 3; i++) {
    if (s_countdown_fonts[i]) {
      fonts_unload_custom_font(s_countdown_fonts[i]);
      s_countdown_fonts[i] = NULL;
    }
  }
}

static void init(void) {
  APP_LOG(APP_LOG_LEVEL_INFO, "BARTwatch started");
  load_default_alphabetical_stations();
  if (persist_exists(PERSIST_KEY_CLOCK_POSITION)) {
    int position = persist_read_int(PERSIST_KEY_CLOCK_POSITION);
    if (position == CLOCK_POSITION_TOP || position == CLOCK_POSITION_BOTTOM) {
      s_clock_position = position;
    }
  }
  bool has_legacy_clock_style = persist_exists(PERSIST_KEY_CLOCK_STYLE);
  if (persist_exists(PERSIST_KEY_CLOCK_STYLE)) {
    int style = persist_read_int(PERSIST_KEY_CLOCK_STYLE);
    if (style == CLOCK_STYLE_DIGITAL || style == CLOCK_STYLE_ANALOG) {
      s_clock_style = style;
    }
  }
  if (persist_exists(PERSIST_KEY_CLOCK_DIGITAL)) {
    s_clock_digital_enabled = persist_read_bool(PERSIST_KEY_CLOCK_DIGITAL);
  } else if (has_legacy_clock_style) {
    s_clock_digital_enabled = s_clock_style == CLOCK_STYLE_DIGITAL;
  }
  if (persist_exists(PERSIST_KEY_CLOCK_ANALOG)) {
    s_clock_analog_enabled = persist_read_bool(PERSIST_KEY_CLOCK_ANALOG);
  } else if (has_legacy_clock_style) {
    s_clock_analog_enabled = s_clock_style == CLOCK_STYLE_ANALOG;
  }
  if (persist_exists(PERSIST_KEY_CLOCK_LARGE)) {
    s_clock_large = persist_read_bool(PERSIST_KEY_CLOCK_LARGE);
  }
  if (persist_exists(PERSIST_KEY_COLOR_BLIND)) {
    s_color_blind_mode = persist_read_bool(PERSIST_KEY_COLOR_BLIND);
  }
  if (persist_exists(PERSIST_KEY_DARK_MODE)) {
    s_dark_mode = persist_read_bool(PERSIST_KEY_DARK_MODE);
  }
  if (persist_exists(PERSIST_KEY_LABEL_SIZE)) {
    int size = persist_read_int(PERSIST_KEY_LABEL_SIZE);
    if (size >= LABEL_SIZE_SMALL && size <= LABEL_SIZE_LARGE) s_label_size = size;
  }
  if (persist_exists(PERSIST_KEY_COUNTDOWN_SIZE)) {
    int size = persist_read_int(PERSIST_KEY_COUNTDOWN_SIZE);
    if (size >= COUNTDOWN_SIZE_SMALL && size <= COUNTDOWN_SIZE_LARGE) {
      s_countdown_size = size;
    }
  }
  if (persist_exists(PERSIST_KEY_FOLLOW_VIBRATION)) {
    int interval = persist_read_int(PERSIST_KEY_FOLLOW_VIBRATION);
    if (interval == 1 || interval == 5 || interval == 10 ||
        interval == 15 || interval == 30) {
      s_follow_vibration_interval = interval;
    }
  }
  if (persist_exists(PERSIST_KEY_FOLLOW_ALERT_MINUTES)) {
    int minutes = persist_read_int(PERSIST_KEY_FOLLOW_ALERT_MINUTES);
    if (minutes == 5 || minutes == 10 || minutes == 15 || minutes == 20 ||
        minutes == 30 || minutes == 45 || minutes == 60) {
      s_follow_alert_minutes = minutes;
    }
  }
  if (persist_exists(PERSIST_KEY_FOLLOW_ALERT_VIBRATION)) {
    s_follow_alert_vibration =
      persist_read_bool(PERSIST_KEY_FOLLOW_ALERT_VIBRATION);
  }

  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers){
    .load = main_window_load,
    .unload = main_window_unload,
  });

  s_station_window = window_create();
  window_set_window_handlers(s_station_window, (WindowHandlers){
    .load = station_window_load,
    .unload = station_window_unload,
  });

  s_announcement_window = window_create();
  window_set_window_handlers(s_announcement_window, (WindowHandlers){
    .load = announcement_window_load,
    .unload = announcement_window_unload,
  });

  s_detail_window = window_create();
  window_set_window_handlers(s_detail_window, (WindowHandlers){
    .load = detail_window_load,
    .unload = detail_window_unload,
  });

  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(1024, 128);

  window_stack_push(s_main_window, true);
}

static void deinit(void) {
  window_destroy(s_detail_window);
  window_destroy(s_announcement_window);
  window_destroy(s_station_window);
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}