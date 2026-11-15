// BART on Track
// Dan Tsui (original), port by Buck Bailey and Gemini

#include <pebble.h>

#define MAX_TRAINS 12
#define MAX_STATIONS 64

typedef struct {
  char title[28];
  char subtitle[32];
  char arrival[96];
  GColor color;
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

static char s_current_station_name[40] = "Locating (GPS)...";
static char s_current_station_sub[28] = "Select for Station List";

static TrainItem s_pinned_trains[MAX_TRAINS];
static int s_pinned_count = 0;

static TrainItem s_north_trains[MAX_TRAINS];
static int s_north_count = 0;

static TrainItem s_south_trains[MAX_TRAINS];
static int s_south_count = 0;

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

static int count_arrival_lines(const char *arrival) {
  if (!arrival || arrival[0] == '\0') return 0;
  int lines = 1;
  for (const char *p = arrival; *p; p++) {
    if (*p == '\n') lines++;
  }
  return lines;
}

static uint16_t main_get_num_sections(MenuLayer *menu_layer, void *data) {
  return s_pinned_count > 0 ? 4 : 3;
}

static uint16_t main_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  if (section_index == 0) return 1;
  if (s_pinned_count > 0) {
    if (section_index == 1) return s_pinned_count;
    if (section_index == 2) return s_north_count > 0 ? s_north_count : 1;
    if (section_index == 3) return s_south_count > 0 ? s_south_count : 1;
  } else {
    if (section_index == 1) return s_north_count > 0 ? s_north_count : 1;
    if (section_index == 2) return s_south_count > 0 ? s_south_count : 1;
  }
  return 0;
}

static int16_t main_get_header_height(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static int16_t main_get_cell_height(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (s_pinned_count > 0 && cell_index->section == 1) {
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
  } else if (s_pinned_count > 0) {
    if (section_index == 1) title = "Favorite Routes";
    else if (section_index == 2) title = "Northbound";
    else if (section_index == 3) title = "Southbound";
  } else {
    if (section_index == 1) title = "Northbound";
    else if (section_index == 2) title = "Southbound";
  }
  menu_cell_basic_header_draw(ctx, cell_layer, title);
}

// --- Helper: Draw Left-Bezel Curved Arc on Round Screens (or Bar on Rect) ---
static void draw_line_color_indicator(GContext *ctx, const Layer *cell_layer, GRect bounds, GColor color) {
#if defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, color);
#if defined(PBL_ROUND)
  GRect screen_rect = layer_convert_rect_to_screen(cell_layer, bounds);
  int16_t screen_w = PBL_DISPLAY_WIDTH;
  int16_t screen_h = PBL_DISPLAY_HEIGHT;
  int16_t cx = screen_w / 2;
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
  graphics_fill_rect(ctx, GRect(4, 8, 5, bounds.size.h - 16), 2, GCornersAll);
#endif
#endif
}

static void main_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  GRect bounds = layer_get_bounds(cell_layer);

  if (cell_index->section == 0) {
    menu_cell_basic_draw(ctx, cell_layer, s_current_station_name, s_current_station_sub, NULL);
    return;
  }

  TrainItem *list = NULL;
  int count = 0;

  if (s_pinned_count > 0) {
    if (cell_index->section == 1) { list = s_pinned_trains; count = s_pinned_count; }
    else if (cell_index->section == 2) { list = s_north_trains; count = s_north_count; }
    else if (cell_index->section == 3) { list = s_south_trains; count = s_south_count; }
  } else {
    if (cell_index->section == 1) { list = s_north_trains; count = s_north_count; }
    else if (cell_index->section == 2) { list = s_south_trains; count = s_south_count; }
  }

  if (!list || count == 0) {
    menu_cell_basic_draw(ctx, cell_layer, "Waiting for schedule...", "Or press Select above", NULL);
    return;
  }

  TrainItem *item = &list[cell_index->row];
  bool is_selected = menu_cell_layer_is_highlighted(cell_layer);
  graphics_context_set_text_color(ctx, is_selected ? GColorWhite : GColorBlack);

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

  draw_line_color_indicator(ctx, cell_layer, bounds, item->color);
}

static void main_select_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (cell_index->section == 0) {
    send_cmd(10, NULL);
    window_stack_push(s_station_window, true);
  }
}

static void main_select_long_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  vibes_short_pulse();
  send_cmd(12, NULL);
}

// --- Station Picker Menu Callbacks ---
static int16_t stn_get_header_height(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static void stn_draw_header(GContext *ctx, const Layer *cell_layer, uint16_t section_index, void *data) {
  menu_cell_basic_header_draw(ctx, cell_layer, s_gps_sorted ? "Stations (Nearest)" : "Stations (A-Z)");
}

static uint16_t stn_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return s_station_count;
}

static void stn_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  StationItem *stn = &s_stations[cell_index->row];
  menu_cell_basic_draw(ctx, cell_layer, stn->name, stn->subtitle, NULL);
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
  menu_layer_set_selected_index(s_main_menu, MenuIndex(0, 0), MenuRowAlignCenter, false);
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
    if (name_t) snprintf(s_current_station_name, sizeof(s_current_station_name), "%s", name_t->value->cstring);
    if (abbr_t) snprintf(s_current_station_sub, sizeof(s_current_station_sub), "%s", abbr_t->value->cstring);
    menu_layer_reload_data(s_main_menu);

  } else if (cmd == 2) {
    Tuple *dir_t = dict_find(iter, MESSAGE_KEY_DIR_INDEX);
    Tuple *idx_t = dict_find(iter, MESSAGE_KEY_ITEM_INDEX);
    Tuple *cnt_t = dict_find(iter, MESSAGE_KEY_ITEM_COUNT);
    Tuple *tit_t = dict_find(iter, MESSAGE_KEY_ITEM_TITLE);
    Tuple *sub_t = dict_find(iter, MESSAGE_KEY_ITEM_SUBTITLE);
    Tuple *arr_t = dict_find(iter, MESSAGE_KEY_ITEM_ARRIVAL);
    Tuple *col_t = dict_find(iter, MESSAGE_KEY_LINE_COLOR);

    if (!dir_t || !idx_t || !cnt_t) return;
    int dir = dir_t->value->int32;
    int idx = idx_t->value->int32;
    int cnt = cnt_t->value->int32;

    if (dir == 2 && cnt == 0) {
      s_pinned_count = 0;
      menu_layer_reload_data(s_main_menu);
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
      target = &s_pinned_trains[idx];
    }

    if (!target) return;
    if (tit_t) snprintf(target->title, sizeof(target->title), "%s", tit_t->value->cstring);
    if (sub_t) snprintf(target->subtitle, sizeof(target->subtitle), "%s", sub_t->value->cstring);
    if (arr_t) snprintf(target->arrival, sizeof(target->arrival), "%s", arr_t->value->cstring);
    else target->arrival[0] = '\0';

#if defined(PBL_COLOR)
    target->color = col_t ? GColorFromHEX(col_t->value->int32) : GColorWhite;
#else
    target->color = GColorBlack;
#endif
    menu_layer_reload_data(s_main_menu);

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
      menu_layer_reload_data(s_station_menu);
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
  menu_layer_set_click_config_onto_window(s_main_menu, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_main_menu));
}

static void main_window_unload(Window *window) {
  menu_layer_destroy(s_main_menu);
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
  menu_layer_set_click_config_onto_window(s_station_menu, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_station_menu));
}

static void station_window_unload(Window *window) {
  menu_layer_destroy(s_station_menu);
}

static void init(void) {
  load_default_alphabetical_stations();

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

  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(512, 128);

  window_stack_push(s_main_window, true);
}

static void deinit(void) {
  window_destroy(s_station_window);
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}