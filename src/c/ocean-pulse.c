#include <pebble.h>

// ── Colour palette ──────────────────────────────────────────────────────────
#define COL_SKY_TOP     GColorFromRGB(100, 180, 230)   // light blue sky
#define COL_SKY_BOT     GColorFromRGB( 60, 140, 200)   // deeper blue near horizon
#define COL_WATER_LIGHT GColorFromRGB( 60, 160, 220)   // wave crest
#define COL_WATER_MID   GColorFromRGB( 30, 110, 180)   // wave body
#define COL_WATER_DARK  GColorFromRGB( 10,  70, 140)   // wave trough
#define COL_SAND_LIGHT  GColorFromRGB(240, 210, 140)   // dry sand highlights
#define COL_SAND_MID    GColorFromRGB(210, 175, 105)   // main sand
#define COL_SAND_DARK   GColorFromRGB(175, 138,  75)   // wet/shaded sand
#define COL_GROOVE      GColorFromRGB(120,  90,  40)   // carved letter groove
#define COL_GROOVE_SHAD GColorFromRGB( 80,  55,  20)   // groove shadow
#define COL_FOAM        GColorFromRGB(220, 240, 255)   // wave foam/white

// ── Night-mode palette ───────────────────────────────────────────────────────
#define COL_NSKY_TOP    GColorFromRGB(  0,   0,  85)   // night sky (flat)
#define COL_NWATER_LIGHT GColorFromRGB(12,  55, 100)   // moonlit wave crest
#define COL_NWATER_MID  GColorFromRGB(  8,  35,  70)   // night wave body
#define COL_NWATER_DARK GColorFromRGB(  4,  18,  45)   // night wave trough
#define COL_NSAND_LIGHT GColorFromRGB(115, 105,  85)   // moonlit sand
#define COL_NSAND_MID   GColorFromRGB( 85,  78,  62)   // night sand
#define COL_NSAND_DARK  GColorFromRGB( 60,  55,  42)   // night wet sand
#define COL_NGROOVE     GColorFromRGB( 38,  30,  20)   // night groove
#define COL_NGROOVE_SHAD GColorFromRGB(22,  17,  10)   // night groove shadow
#define COL_MOON        GColorFromRGB(228, 232, 238)   // moon disc

#define COL_SUN         GColorFromRGB(255, 220,  40)   // sun disc
#define COL_SUN_GLOW    GColorFromRGB(255, 180,  20)   // sun outer ring
#define COL_SUN_RAY     GColorFromRGB(255, 200,  60)   // sun rays
#define SUN_X           108  // sun centre x
#define SUN_Y           18   // sun centre y
#define SUN_R           10   // sun disc radius
#define SUN_RAY_LEN     5    // ray length beyond disc

// ── Layout constants ─────────────────────────────────────────────────────────
#define HORIZON_Y       80   // horizon lower = bigger sky
#define SAND_TOP        (HORIZON_Y + 6)
#define WAVE_SPEED_MS   20   // ~50fps timer
#define WAVE_FRAMES     20   // frames per wave phase → 400ms per phase
#define APPEAR_FRAMES   10   // frames for new-time appear → 200ms
#define CRAB_SPEED_MS   70   // crab animation tick rate
#define CRAB_SIZE       12   // crab sprite width/height footprint
#define CRAB_OFFSCREEN  14   // spawn/despawn margin outside screen
#define GULL_SPEED_MS   90   // seagull animation tick rate
#define GULL_WING       7    // seagull wing span per side
#define GULL_OFFSCREEN  16   // spawn/despawn margin outside screen
#define DIGIT_SCALE     4    // glyph scale: 5*4=20px wide, 7*4=28px tall
#define TIME_Y          120  // top of time digits on sand
#define WAVE_MAX_Y      (TIME_Y + 7 * DIGIT_SCALE + 14)  // wave stops here (~14px below digits)

// ── Sine lookup table (replaces sinf — avoids software-float stack depth) ────
// 32 entries covering 0..360°, values are sin()*64 as int8_t (-64..64)
static const int8_t SIN64[32] = {
   0,  13,  25,  37,  45,  50,  57,  60,
  64,  60,  57,  50,  45,  37,  25,  13,
   0, -13, -25, -37, -45, -50, -57, -60,
 -64, -60, -57, -50, -45, -37, -25, -13
};
// Returns approx sin(x * 2π/period) * amplitude using the table
static int isin(int x, int period, int amplitude) {
  int idx = ((x * 32) / period) & 31;
  return (SIN64[idx] * amplitude) / 64;
}

// ── State ────────────────────────────────────────────────────────────────────
static Window    *s_window;
static Layer     *s_canvas_layer;
static AppTimer  *s_wave_timer;
static AppTimer  *s_crab_timer;
static AppTimer  *s_gull_timer;
static int        s_wave_frame   = -1;   // -1 = idle, 0..WAVE_FRAMES-1 = animating
static bool       s_wave_reveal  = false; // false=wash, true=recede
static bool       s_wave_appear  = false; // true=appear (grow-in) phase
static bool       s_is_night    = true; // true between 20:00 and 05:59
static bool       s_crab_active = false;
static bool       s_crab_spawn_ltr = true; // toggle starting direction each trigger
static bool       s_crab_pending = false;  // run crab after the current wave completes
static bool       s_crab_use_long_gap = false; // alternates 5 then 10 minute gaps
static int8_t     s_crab_dir = 1;      // +1 left→right, -1 right→left
static int16_t    s_crab_x = -CRAB_OFFSCREEN;
static int16_t    s_crab_base_y = TIME_Y + 34;
static int16_t    s_crab_y = TIME_Y + 34;
static uint16_t   s_crab_frame = 0;
static uint8_t    s_crab_pause_ticks = 0;
static uint8_t    s_crab_countdown = 5;
static bool       s_gull_active = false;
static bool       s_gull_spawn_ltr = false;
static bool       s_gull_pending = false;
static bool       s_gull_use_long_gap = false; // alternates 6 then 9 minute gaps
static int8_t     s_gull_dir = -1;
static int16_t    s_gull_x = -GULL_OFFSCREEN;
static int16_t    s_gull_base_y = 32;
static int16_t    s_gull_y = 32;
static uint16_t   s_gull_frame = 0;
static uint8_t    s_gull_countdown = 3;
static char       s_time_buf[6]  = "00:00";
static char       s_new_time[6]  = "00:00";
// Pseudo-random sand noise table (static to save stack)
static uint8_t    s_noise[144];

static void crab_timer_callback(void *context);
static void start_crab_run(void);
static void gull_timer_callback(void *context);
static void start_gull_fly(void);

static void set_next_crab_gap(void) {
  s_crab_use_long_gap = !s_crab_use_long_gap;
  s_crab_countdown = s_crab_use_long_gap ? 10 : 5;
}

static void set_next_gull_gap(void) {
  s_gull_use_long_gap = !s_gull_use_long_gap;
  s_gull_countdown = s_gull_use_long_gap ? 9 : 6;
}

// ── 5×7 pixel font for digits 0-9 and colon ─────────────────────────────────
// Each digit is 5 columns × 7 rows, packed as 7 bytes (one per row, 5 LSBs used)
static const uint8_t FONT_5x7[11][7] = {
  // 0
  { 0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110 },
  // 1
  { 0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110 },
  // 2
  { 0b01110, 0b10001, 0b00001, 0b00110, 0b01000, 0b10000, 0b11111 },
  // 3
  { 0b11111, 0b00010, 0b00100, 0b00110, 0b00001, 0b10001, 0b01110 },
  // 4
  { 0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010 },
  // 5
  { 0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110 },
  // 6
  { 0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110 },
  // 7
  { 0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000 },
  // 8
  { 0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110 },
  // 9
  { 0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100 },
  // colon (index 10)
  { 0b00000, 0b00100, 0b00100, 0b00000, 0b00100, 0b00100, 0b00000 },
};

// ── Helpers ───────────────────────────────────────────────────────────────────

// Simple LCG noise (deterministic, not crypto)
static uint8_t lcg_rand(uint8_t seed) {
  return (uint8_t)(seed * 109 + 37);
}

static void build_noise_table(void) {
  uint8_t v = 42;
  for (int i = 0; i < 144; i++) {
    v = lcg_rand(v);
    s_noise[i] = v;
  }
}

// Draw the sky with a 3-band gradient + sun (day) or stars + crescent moon (night)
static void draw_sky(GContext *ctx, GRect bounds) {
  if (s_is_night) {
    // Flat dark sky
    graphics_context_set_fill_color(ctx, COL_NSKY_TOP);
    graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, HORIZON_Y), 0, GCornerNone);

    // Stars — generated procedurally so they fill any display width/shape
    for (int gy = 0; gy < HORIZON_Y - 6; gy += 9) {
      for (int gx = 0; gx < bounds.size.w; gx += 13) {
        uint8_t n = s_noise[(gx / 13 + gy / 9 * 17) % 144];
        if (n > 205) {  // ~20% chance
          // Jitter position within the cell using noise
          int jx = gx + (int)(s_noise[(gx + gy * 3) % 144] % 10) - 1;
          int jy = gy + (int)(s_noise[(gx * 2 + gy) % 144] % 7) - 1;
          if (jx >= 0 && jx < bounds.size.w && jy >= 0 && jy < HORIZON_Y) {
            GColor sc = (n > 235)
                        ? GColorFromRGB(255, 255, 255)
                        : GColorFromRGB(160, 185, 210);
            graphics_context_set_stroke_color(ctx, sc);
            graphics_draw_pixel(ctx, GPoint(jx, jy));
          }
        }
      }
    }

    // Crescent moon: full disc then overdraw offset circle with sky colour
    graphics_context_set_fill_color(ctx, COL_MOON);
    graphics_fill_circle(ctx, GPoint(SUN_X, SUN_Y), SUN_R);
    graphics_context_set_fill_color(ctx, COL_NSKY_TOP);
    graphics_fill_circle(ctx, GPoint(SUN_X + 5, SUN_Y - 2), SUN_R - 1);

  } else {
    // Day: 3-band blue gradient
    int third = HORIZON_Y / 3;
    for (int y = 0; y < HORIZON_Y; y++) {
      GColor c = (y < third)      ? COL_SKY_TOP :
                 (y < third * 2) ? GColorFromRGB(80, 160, 215) : COL_SKY_BOT;
      graphics_context_set_stroke_color(ctx, c);
      graphics_draw_line(ctx, GPoint(0, y), GPoint(bounds.size.w - 1, y));
    }

    // Sun rays (8 directions)
    static const int ray_dirs[8][2] = {
      {0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}
    };
    graphics_context_set_stroke_color(ctx, COL_SUN_RAY);
    for (int d = 0; d < 8; d++) {
      int dx = ray_dirs[d][0];
      int dy = ray_dirs[d][1];
      int gap = 2;
      for (int i = 0; i <= SUN_RAY_LEN; i++) {
        int px = SUN_X + dx * (SUN_R + gap + i);
        int py = SUN_Y + dy * (SUN_R + gap + i);
        if (px >= 0 && px < bounds.size.w && py >= 0 && py < HORIZON_Y) {
          graphics_draw_pixel(ctx, GPoint(px, py));
        }
      }
    }

    // Sun disc
    graphics_context_set_fill_color(ctx, COL_SUN_GLOW);
    graphics_fill_circle(ctx, GPoint(SUN_X, SUN_Y), SUN_R + 1);
    graphics_context_set_fill_color(ctx, COL_SUN);
    graphics_fill_circle(ctx, GPoint(SUN_X, SUN_Y), SUN_R);
  }
}

static void draw_seagull(GContext *ctx, GRect bounds) {
  if (!s_gull_active) return;
  if (s_gull_x < -GULL_OFFSCREEN || s_gull_x > bounds.size.w + GULL_OFFSCREEN) return;

  int x = s_gull_x;
  int y = s_gull_y;
  int flap = isin((int)s_gull_frame * 2, 20, 2);
  int wing_tip_y = y - 1 - flap;
  int wing_span = GULL_WING;
  GColor c = s_is_night ? GColorFromRGB(188, 196, 206) : GColorFromRGB(248, 252, 255);

  graphics_context_set_stroke_color(ctx, c);
  graphics_draw_line(ctx, GPoint(x - wing_span, wing_tip_y), GPoint(x, y));
  graphics_draw_line(ctx, GPoint(x, y), GPoint(x + wing_span, wing_tip_y));
  graphics_draw_pixel(ctx, GPoint(x, y + 1));
}

// Draw the sandy beach from start_y to bottom with full per-pixel noise texture.
// Pass SAND_TOP normally; during animation pass the wave front to skip covered rows.
static void draw_sand(GContext *ctx, GRect bounds, int start_y) {
  for (int y = start_y; y < bounds.size.h; y++) {
    int depth = y - SAND_TOP;
    for (int x = 0; x < bounds.size.w; x++) {
      GColor c;
      if (depth < 6) {
        c = s_is_night ? COL_NSAND_DARK : COL_SAND_DARK;
      } else {
        uint8_t n = s_noise[(x + y * 7) % 144] & 0x1F;
        if (s_is_night) {
          c = (n < 8) ? COL_NSAND_DARK : (n < 22) ? COL_NSAND_MID : COL_NSAND_LIGHT;
        } else {
          c = (n < 8) ? COL_SAND_DARK  : (n < 22) ? COL_SAND_MID  : COL_SAND_LIGHT;
        }
      }
      graphics_context_set_stroke_color(ctx, c);
      graphics_draw_pixel(ctx, GPoint(x, y));
    }
  }
}

// Draw a thin horizon water band
static void draw_horizon_water(GContext *ctx, GRect bounds) {
  int max_depth = SAND_TOP - HORIZON_Y;
  for (int x = 0; x < bounds.size.w; x++) {
    // A two-frequency ripple keeps the distant shoreline organic but subtle.
    int crest_y = HORIZON_Y + isin(x, 72, 2) + isin(x + 11, 28, 1);
    if (crest_y < HORIZON_Y - 2) crest_y = HORIZON_Y - 2;
    if (crest_y > HORIZON_Y + 2) crest_y = HORIZON_Y + 2;

    for (int y = crest_y; y < SAND_TOP; y++) {
      int depth = y - crest_y;
      GColor c;
      if (s_is_night) {
        c = (depth == 0) ? COL_NWATER_LIGHT :
            (depth < max_depth - 2) ? COL_NWATER_MID : COL_NWATER_DARK;
      } else {
        c = (depth == 0) ? COL_WATER_LIGHT :
            (depth < max_depth - 2) ? COL_WATER_MID : COL_WATER_DARK;
      }
      graphics_context_set_stroke_color(ctx, c);
      graphics_draw_pixel(ctx, GPoint(x, y));
    }
  }
}

// ── Digit rendering ───────────────────────────────────────────────────────────
// Draw a single digit/colon carved into the sand at pixel position (ox, oy).
// scale=1 → 5×7; scale=2 → 10×14; scale=3 → 15×21 etc.
// clip_y: skip rows whose top pixel y >= clip_y (used for appear animation)
static void draw_glyph(GContext *ctx, int glyph_idx, int ox, int oy, int scale, int clip_y) {
  const uint8_t *rows = FONT_5x7[glyph_idx];
  for (int row = 0; row < 7; row++) {
    int py = oy + row * scale;
    if (py >= clip_y) continue;
    for (int col = 0; col < 5; col++) {
      bool filled = (rows[row] >> (4 - col)) & 1;
      if (filled) {
        // Inner groove (darkest)
        graphics_context_set_fill_color(ctx, s_is_night ? COL_NGROOVE_SHAD : COL_GROOVE_SHAD);
        graphics_fill_rect(ctx,
          GRect(ox + col * scale + 1, py + 1, scale - 1, scale - 1),
          0, GCornerNone);
        // Groove highlight edge (lighter groove colour gives depth illusion)
        graphics_context_set_fill_color(ctx, s_is_night ? COL_NGROOVE : COL_GROOVE);
        graphics_fill_rect(ctx,
          GRect(ox + col * scale, py, scale - 1, scale - 1),
          0, GCornerNone);
      }
    }
  }
}

// Total pixel width of "HH:MM" at given scale
static int time_string_width(int scale) {
  return 4 * (5 * scale + 2) + (3 * scale + 2); // 4 digits + colon
}

// Draw time string centred horizontally on the sand.
// clip_y: only draw glyph pixel rows where row_top_y < clip_y (INT32_MAX = draw all).
static void draw_time_string(GContext *ctx, const char *time_str, int scale, GRect bounds, int clip_y) {
  int total_w = time_string_width(scale);
  int x = (bounds.size.w - total_w) / 2;
  int y = TIME_Y;
  int digit_step = 5 * scale + 2;
  int colon_step = 3 * scale + 2;

  for (int i = 0; time_str[i] != '\0'; i++) {
    char ch = time_str[i];
    int glyph_idx;
    if (ch >= '0' && ch <= '9') {
      glyph_idx = ch - '0';
    } else if (ch == ':') {
      glyph_idx = 10;
    } else {
      x += digit_step;
      continue;
    }
    draw_glyph(ctx, glyph_idx, x, y, scale, clip_y);
    if (ch == ':') {
      x += colon_step;
    } else {
      x += digit_step;
    }
  }
}

// ── Wave animation ────────────────────────────────────────────────────────────
static int wave_front_y(int frame) {
  int wave_travel = WAVE_MAX_Y - SAND_TOP;
  int y = SAND_TOP + (frame * (wave_travel + 20)) / (WAVE_FRAMES - 1) - 10;
  return (y > WAVE_MAX_Y) ? WAVE_MAX_Y : (y < SAND_TOP ? SAND_TOP : y);
}

// Per-column wave crest profile for a more organic rolling shoreline.
static int wave_surface_y(int base_y, int x, int frame) {
  int roll = isin(x + frame * 3, 44, 3);
  int chop = isin(x * 2 + frame * 5, 26, 1);
  int y = base_y + roll + chop;
  if (y < SAND_TOP) y = SAND_TOP;
  if (y > WAVE_MAX_Y) y = WAVE_MAX_Y;
  return y;
}

// Wave sweeps top→down from the horizon toward the viewer.
// frame 0: front just above SAND_TOP; frame WAVE_FRAMES-1: front past bottom.
static void draw_wave_frame(GContext *ctx, int frame, GRect bounds) {
  int W = bounds.size.w;
  int H = bounds.size.h;
  int wave_y = wave_front_y(frame);

  // Fill water up to a rolling crest per column, then draw foam/shadow details.
  for (int x = 0; x < W; x++) {
    int crest_y = wave_surface_y(wave_y, x, frame);

    for (int y = SAND_TOP; y < crest_y; y++) {
      int depth = y - SAND_TOP;
      int to_crest = crest_y - y;
      GColor wc;
      if (s_is_night) {
        wc = (to_crest <= 2) ? COL_NWATER_LIGHT
                             : ((depth < 16) ? COL_NWATER_MID : COL_NWATER_DARK);
      } else {
        wc = (to_crest <= 2) ? COL_WATER_LIGHT
                             : ((depth < 16) ? COL_WATER_MID : COL_WATER_DARK);
      }
      graphics_context_set_stroke_color(ctx, wc);
      graphics_draw_pixel(ctx, GPoint(x, y));
    }

    if (crest_y >= SAND_TOP && crest_y <= WAVE_MAX_Y) {
      graphics_context_set_stroke_color(ctx, COL_FOAM);
      graphics_draw_pixel(ctx, GPoint(x, crest_y));

      if (crest_y + 1 < H) {
        graphics_context_set_stroke_color(ctx, s_is_night ? COL_NWATER_LIGHT : COL_WATER_LIGHT);
        graphics_draw_pixel(ctx, GPoint(x, crest_y + 1));
      }

      if (crest_y + 2 < H && ((x + frame) % 4 == 0)) {
        graphics_context_set_stroke_color(ctx, s_is_night ? COL_NWATER_MID : COL_WATER_MID);
        graphics_draw_pixel(ctx, GPoint(x, crest_y + 2));
      }
    }
  }
}

// Draw a tiny animated crab sprite that runs across the beach.
static void draw_crab(GContext *ctx, GRect bounds) {
  if (!s_crab_active) return;

  if (s_crab_x < -CRAB_SIZE || s_crab_x > bounds.size.w + CRAB_SIZE) return;

  int x = s_crab_x;
  int y = s_crab_y;
  bool step = ((s_crab_frame >> 1) & 1) != 0;

  GColor shell = s_is_night ? GColorFromRGB(128, 78, 54) : GColorFromRGB(220, 88, 56);
  GColor shell_dark = s_is_night ? GColorFromRGB(88, 51, 34) : GColorFromRGB(160, 58, 34);
  GColor eye = s_is_night ? GColorFromRGB(210, 210, 220) : GColorWhite;

  // Legs
  graphics_context_set_stroke_color(ctx, shell_dark);
  for (int i = 0; i < 3; i++) {
    int leg_y = y - 1 + i * 2;
    int k = step ? ((i & 1) ? 1 : -1) : ((i & 1) ? -1 : 1);
    graphics_draw_line(ctx, GPoint(x - 2, leg_y), GPoint(x - 6, leg_y + k));
    graphics_draw_line(ctx, GPoint(x + 2, leg_y), GPoint(x + 6, leg_y - k));
  }

  // Claws (lead with movement direction)
  int fx = x + s_crab_dir * 5;
  graphics_draw_line(ctx, GPoint(fx, y - 1), GPoint(fx + s_crab_dir * 3, y - 4));
  graphics_draw_line(ctx, GPoint(fx, y + 1), GPoint(fx + s_crab_dir * 3, y + 4));

  // Body
  graphics_context_set_fill_color(ctx, shell_dark);
  graphics_fill_circle(ctx, GPoint(x, y + 1), 4);
  graphics_context_set_fill_color(ctx, shell);
  graphics_fill_rect(ctx, GRect(x - 4, y - 2, 9, 5), 2, GCornersAll);

  // Eyes
  graphics_context_set_stroke_color(ctx, eye);
  graphics_draw_pixel(ctx, GPoint(x - 1, y - 3));
  graphics_draw_pixel(ctx, GPoint(x + 1, y - 3));
}

// ── Canvas draw callback ──────────────────────────────────────────────────────
static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  draw_sky(ctx, bounds);
  draw_seagull(ctx, bounds);
  draw_horizon_water(ctx, bounds);

  if (s_wave_frame < 0) {
    // ── Idle: full sand + current time ──
    draw_sand(ctx, bounds, SAND_TOP);
    draw_time_string(ctx, s_time_buf, DIGIT_SCALE, bounds, bounds.size.h);

  } else if (s_wave_appear) {
    // ── Phase 3: wave gone, new time grows in row by row ──
    draw_sand(ctx, bounds, SAND_TOP);
    int digit_h = 7 * DIGIT_SCALE;
    int clip_y = TIME_Y + (s_wave_frame * (digit_h + 4)) / APPEAR_FRAMES;
    draw_time_string(ctx, s_time_buf, DIGIT_SCALE, bounds, clip_y);

  } else if (!s_wave_reveal) {
    // ── Phase 1: wave sweeps down — only draw sand below the wave front ──
    int wy = wave_front_y(s_wave_frame);
    int sand_start = wy - 4;
    if (sand_start < SAND_TOP) sand_start = SAND_TOP;
    draw_sand(ctx, bounds, sand_start);
    draw_time_string(ctx, s_time_buf, DIGIT_SCALE, bounds, bounds.size.h);
    draw_wave_frame(ctx, s_wave_frame, bounds);

  } else {
    // ── Phase 2: wave recedes — only draw sand below the receding front ──
    int recede_frame = WAVE_FRAMES - 1 - s_wave_frame;
    int wy = wave_front_y(recede_frame);
    int sand_start = wy - 4;
    if (sand_start < SAND_TOP) sand_start = SAND_TOP;
    draw_sand(ctx, bounds, sand_start);
    draw_wave_frame(ctx, recede_frame, bounds);
  }

  draw_crab(ctx, bounds);
}

// ── Timer callback (animation tick) ──────────────────────────────────────────
static void wave_timer_callback(void *context) {
  s_wave_frame++;

  int max_frames = s_wave_appear ? APPEAR_FRAMES : WAVE_FRAMES;
  if (s_wave_frame >= max_frames) {
    if (!s_wave_reveal && !s_wave_appear) {
      // Phase 1 done → recede; commit new time so sand under receding wave is correct
      s_wave_reveal = true;
      s_wave_frame = 0;
      strncpy(s_time_buf, s_new_time, sizeof(s_time_buf));
    } else if (s_wave_reveal && !s_wave_appear) {
      // Phase 2 done → appear
      s_wave_reveal = false;
      s_wave_appear = true;
      s_wave_frame = 0;
    } else {
      // Phase 3 done → idle
      s_wave_frame = -1;
      s_wave_appear = false;
      s_wave_timer = NULL;
      if (s_crab_pending) {
        s_crab_pending = false;
        start_crab_run();
      }
      layer_mark_dirty(s_canvas_layer);
      return;
    }
  }

  layer_mark_dirty(s_canvas_layer);
  s_wave_timer = app_timer_register(WAVE_SPEED_MS, wave_timer_callback, NULL);
}

static void crab_timer_callback(void *context) {
  if (!s_crab_active) {
    s_crab_timer = NULL;
    return;
  }

  GRect bounds = layer_get_bounds(s_canvas_layer);
  s_crab_frame++;
  int step = 2;

  // Short pauses and bursts make the scuttle feel less robotic.
  if (s_crab_pause_ticks > 0) {
    s_crab_pause_ticks--;
    step = 0;
  } else {
    if ((s_crab_frame % 23) == 0) {
      s_crab_pause_ticks = 2;
      step = 0;
    } else {
      if ((s_crab_frame % 6) == 0) step += 1;
      if ((s_crab_frame % 17) == 0) step += 1;
      if ((s_crab_frame % 37) == 0) step += 2;
    }
  }

  s_crab_x += s_crab_dir * step;

  int lane_min = SAND_TOP + 8;
  int lane_max = bounds.size.h - 10;
  if ((s_crab_frame % 8) == 0) {
    int drift = (int)(s_noise[(s_crab_frame + (uint16_t)(s_crab_x & 0x7F)) % 144] % 3) - 1;
    s_crab_base_y += drift;
    if (s_crab_base_y < lane_min) s_crab_base_y = lane_min;
    if (s_crab_base_y > lane_max) s_crab_base_y = lane_max;
  }

  int sway = isin((int)s_crab_frame * 3 + (s_crab_dir > 0 ? 0 : 13), 52, 2);
  s_crab_y = s_crab_base_y + sway;
  if (s_crab_y < lane_min) s_crab_y = lane_min;
  if (s_crab_y > lane_max) s_crab_y = lane_max;

  bool off_right = s_crab_dir > 0 && s_crab_x > bounds.size.w + CRAB_OFFSCREEN;
  bool off_left = s_crab_dir < 0 && s_crab_x < -CRAB_OFFSCREEN;
  if (off_right || off_left) {
    s_crab_active = false;
    s_crab_timer = NULL;
    layer_mark_dirty(s_canvas_layer);
    return;
  }

  layer_mark_dirty(s_canvas_layer);
  s_crab_timer = app_timer_register(CRAB_SPEED_MS, crab_timer_callback, NULL);
}

static void gull_timer_callback(void *context) {
  if (!s_gull_active) {
    s_gull_timer = NULL;
    return;
  }

  GRect bounds = layer_get_bounds(s_canvas_layer);
  s_gull_frame++;

  int step = 2;
  if ((s_gull_frame % 7) == 0) step += 1;
  s_gull_x += s_gull_dir * step;

  int sky_min = 14;
  int sky_max = HORIZON_Y - 14;
  int drift = isin((int)s_gull_frame * 3 + (s_gull_dir > 0 ? 7 : 19), 58, 4);
  s_gull_y = s_gull_base_y + drift;
  if (s_gull_y < sky_min) s_gull_y = sky_min;
  if (s_gull_y > sky_max) s_gull_y = sky_max;

  bool off_right = s_gull_dir > 0 && s_gull_x > bounds.size.w + GULL_OFFSCREEN;
  bool off_left = s_gull_dir < 0 && s_gull_x < -GULL_OFFSCREEN;
  if (off_right || off_left) {
    s_gull_active = false;
    s_gull_timer = NULL;
    if (s_gull_pending) {
      s_gull_pending = false;
      start_gull_fly();
      return;
    }
    layer_mark_dirty(s_canvas_layer);
    return;
  }

  layer_mark_dirty(s_canvas_layer);
  s_gull_timer = app_timer_register(GULL_SPEED_MS, gull_timer_callback, NULL);
}

static void start_crab_run(void) {
  if (!s_canvas_layer) return;

  if (s_crab_timer) {
    app_timer_cancel(s_crab_timer);
    s_crab_timer = NULL;
  }

  GRect bounds = layer_get_bounds(s_canvas_layer);
  s_crab_frame = 0;
  s_crab_active = true;

  s_crab_dir = s_crab_spawn_ltr ? 1 : -1;
  s_crab_spawn_ltr = !s_crab_spawn_ltr;

  s_crab_x = (s_crab_dir > 0) ? -CRAB_OFFSCREEN : bounds.size.w + CRAB_OFFSCREEN;

  int crab_lane = TIME_Y + 34;
  int max_lane = bounds.size.h - 10;
  if (crab_lane > max_lane) crab_lane = max_lane;
  if (crab_lane < SAND_TOP + 8) crab_lane = SAND_TOP + 8;
  s_crab_base_y = crab_lane;
  s_crab_y = crab_lane;
  s_crab_pause_ticks = 0;

  layer_mark_dirty(s_canvas_layer);
  s_crab_timer = app_timer_register(CRAB_SPEED_MS, crab_timer_callback, NULL);
}

static void start_gull_fly(void) {
  if (!s_canvas_layer) return;

  if (s_gull_timer) {
    app_timer_cancel(s_gull_timer);
    s_gull_timer = NULL;
  }

  GRect bounds = layer_get_bounds(s_canvas_layer);
  s_gull_frame = 0;
  s_gull_active = true;

  s_gull_dir = s_gull_spawn_ltr ? 1 : -1;
  s_gull_spawn_ltr = !s_gull_spawn_ltr;

  s_gull_x = (s_gull_dir > 0) ? -GULL_OFFSCREEN : bounds.size.w + GULL_OFFSCREEN;

  int sky_min = 14;
  int sky_max = HORIZON_Y - 14;
  if (sky_max < sky_min) sky_max = sky_min;
  int range = sky_max - sky_min + 1;
  int lane = sky_min + (s_noise[(s_gull_frame + (uint16_t)bounds.size.w) % 144] % range);
  s_gull_base_y = lane;
  s_gull_y = lane;

  layer_mark_dirty(s_canvas_layer);
  s_gull_timer = app_timer_register(GULL_SPEED_MS, gull_timer_callback, NULL);
}

// ── Time tick handler ─────────────────────────────────────────────────────────
static void update_night_mode(int hour) {
  s_is_night = (hour >= 20 || hour < 6);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_night_mode(tick_time->tm_hour);
  clock_copy_time_string(s_new_time, sizeof(s_new_time));

  // Skip animation if the displayed time hasn't changed
  if (strncmp(s_time_buf, s_new_time, sizeof(s_time_buf)) == 0) return;

  // Cancel any running animation and restart
  if (s_wave_timer) {
    app_timer_cancel(s_wave_timer);
    s_wave_timer = NULL;
  }
  s_wave_frame = 0;
  s_wave_reveal = false;
  s_wave_appear = false;

  if (s_crab_countdown > 0) {
    s_crab_countdown--;
  }
  if (s_crab_countdown == 0) {
    s_crab_pending = true;
    set_next_crab_gap();
  }

  if (s_gull_countdown > 0) {
    s_gull_countdown--;
  }
  if (s_gull_countdown == 0) {
    if (s_gull_active) {
      s_gull_pending = true;
    } else {
      start_gull_fly();
    }
    set_next_gull_gap();
  }

  s_wave_timer = app_timer_register(WAVE_SPEED_MS, wave_timer_callback, NULL);
}

// ── Window lifecycle ──────────────────────────────────────────────────────────
static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(window_layer, s_canvas_layer);

  // Initialise time display with current time
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  update_night_mode(t->tm_hour);
  strftime(s_time_buf, sizeof(s_time_buf), clock_is_24h_style() ? "%H:%M" : "%I:%M", t);
}

static void prv_window_unload(Window *window) {
  if (s_wave_timer) {
    app_timer_cancel(s_wave_timer);
    s_wave_timer = NULL;
  }
  if (s_crab_timer) {
    app_timer_cancel(s_crab_timer);
    s_crab_timer = NULL;
  }
  if (s_gull_timer) {
    app_timer_cancel(s_gull_timer);
    s_gull_timer = NULL;
  }
  layer_destroy(s_canvas_layer);
}

static void prv_init(void) {
  build_noise_table();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);

  const bool animated = true;
  window_stack_push(s_window, animated);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
