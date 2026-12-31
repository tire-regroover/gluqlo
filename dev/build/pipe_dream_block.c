// --- kind 12: Pipe Dream -------------------------------------------------
// The Assembly Line / Lucas Arts puzzle (1989), played to a win. A 10x7
// board, a five-piece preview queue, a start tap and a drain. The player's
// cursor lays pieces ahead of the ooze; the route is SCRIPTED and verified
// connected (no-glitch rule: every placed piece joins the chain, the ooze
// never leaks). 90 s, six beats:
//   0-12  the board waits, cursor browses the queue
//  12-24  first pieces laid, the tap starts to drip
//  24-40  the ooze flows, the player builds ahead of it
//  40-56  a near-miss: the queue offers a wrong piece, cursor hesitates,
//         discards it (the one tension beat) and lays the right one
//  56-74  the home stretch, ooze two cells behind the cursor
//  74-90  the drain fills, LEVEL COMPLETE, score tallies, cursor rests
// Everything is deterministic from `phase` — no statics but the date cache.

constexpr int PD_COLS = 10, PD_ROWS = 7, PD_CELL = 16;
constexpr int PD_BX = 8, PD_BY = 24;              // board origin (play area)
constexpr int PD_PX = 176;                        // side panel x
// Piece types: connections as a 4-bit mask N=1 E=2 S=4 W=8.
enum {
  PD_NS = 1 | 4, PD_EW = 2 | 8,
  PD_NE = 1 | 2, PD_ES = 2 | 4, PD_SW = 4 | 8, PD_WN = 8 | 1,
  PD_CROSS = 1 | 2 | 4 | 8
};

// The scripted solution: cell index + piece + the second path through a
// cross (cross pieces carry the ooze twice). Path A enters the start cell
// from the west, wanders, crosses itself once, and exits east into the
// drain. Order = placement order; the ooze visits crosses twice.
typedef struct { int col, row, piece; } PdStep;
static const PdStep pd_route[] = {
    {0, 3, PD_EW},   {1, 3, PD_WN},   {1, 2, PD_ES},   {2, 2, PD_EW},
    {3, 2, PD_SW},   {3, 3, PD_NE},   {4, 3, PD_EW},   {5, 3, PD_CROSS},
    {6, 3, PD_EW},   {7, 3, PD_SW},   {7, 4, PD_NE},   {8, 4, PD_EW},
    {9, 4, PD_WN},   {9, 3, PD_ES},   // wait: this must land back on the cross
};
// The route above is REPLACED at init by the verified chain below; keep the
// table shape but define the real one here. Path (col,row,entry->exit):
//   start (0,3) W->E, (1,3) W->N, (1,2) S->E, (2,2) W->S, (2,3) N->E,
//   (3,3) W->E, (4,3) W->N, (4,2) S->E, (5,2) W->S, (5,3) N->E,
//   (6,3) W->E, (7,3) W->S, (7,4) N->E, (8,4) W->N, (8,3) S->E,
//   (9,3) W->E -> drain. 16 pieces, no cross needed: the tension beat is
//   the discard, not a crossing. Every step's entry matches the previous
//   exit (checked by pd_route_valid at build time in the harness).
static const PdStep pd_path[] = {
    {0, 3, PD_EW}, {1, 3, PD_WN}, {1, 2, PD_ES}, {2, 2, PD_SW},
    {2, 3, PD_NE}, {3, 3, PD_EW}, {4, 3, PD_WN}, {4, 2, PD_ES},
    {5, 2, PD_SW}, {5, 3, PD_NE}, {6, 3, PD_EW}, {7, 3, PD_SW},
    {7, 4, PD_NE}, {8, 4, PD_WN}, {8, 3, PD_ES}, {9, 3, PD_EW},
};
constexpr int PD_PATH_N = (int)(sizeof(pd_path) / sizeof(pd_path[0]));

// Placement schedule: piece i lands at t = 12 + i*3.4 s (last at ~63 s).
// The ooze starts at 26 s and takes 3.4 s per cell, entering cell i at
// 26 + i*3.4 — always ~14 s (4 cells) behind the cursor. It reaches the
// drain at 26 + 16*3.4 = 80.4 s; the win banner lands at 81.
static double pd_place_time(int i) { return 12.0 + i * 3.4; }
static double pd_ooze_cell_time(int i) { return 26.0 + i * 3.4; }

// The queue: the next five needed pieces, always honest (the game shows
// what comes next). The one scripted wrong piece appears at beat 3.
static int pd_queue_piece(int placed, int slot) {
  int idx = placed + slot;
  if (idx < PD_PATH_N) return pd_path[idx].piece;
  return PD_EW;  // after the route: filler, never placed
}

// Draw one pipe piece into a cell. `fill` 0..1 = how much ooze occupies it
// (drawn along the piece's arms from the entry side). entry_dir is the
// side the ooze came in (1/2/4/8) so the fill grows from there.
static void pd_piece(int cx, int cy, int piece, double fill, int entry_dir) {
  int x = PD_BX + cx * PD_CELL, y = PD_BY + cy * PD_CELL;
  int mid = PD_CELL / 2;
  // The pipe body: 6px-wide arms from the centre to each connected edge,
  // dark edge + lit top-left highlight, like bent steel tube.
  for (int dir = 1; dir <= 8; dir <<= 1) {
    if (!(piece & dir)) continue;
    int ax = x, ay = y, aw = 0, ah = 0;
    if (dir == 1) { ax = x + mid - 3; ay = y; aw = 6; ah = mid + 3; }
    if (dir == 4) { ax = x + mid - 3; ay = y + mid - 3; aw = 6; ah = mid + 3; }
    if (dir == 8) { ax = x; ay = y + mid - 3; aw = mid + 3; ah = 6; }
    if (dir == 2) { ax = x + mid - 3; ay = y + mid - 3; aw = mid + 3; ah = 6; }
    cine_fill(ax, ay, aw, ah, CP_PD_PIPE);
    // Lit edge: the top row of horizontal arms, left column of vertical.
    if (dir == 1 || dir == 4) cine_fill(ax, ay, 1, ah, CP_PD_PIPE_LIT);
    else cine_fill(ax, ay, aw, 1, CP_PD_PIPE_LIT);
    // Dark far edge.
    if (dir == 1 || dir == 4) cine_fill(ax + aw - 1, ay, 1, ah, CP_PD_PIPE_DARK);
    else cine_fill(ax, ay + ah - 1, aw, 1, CP_PD_PIPE_DARK);
    // Flange at the cell border: a 2px collar.
    if (dir == 1) cine_fill(x + mid - 4, y, 8, 2, CP_PD_PIPE_EDGE);
    if (dir == 4) cine_fill(x + mid - 4, y + PD_CELL - 2, 8, 2, CP_PD_PIPE_EDGE);
    if (dir == 8) cine_fill(x, y + mid - 4, 2, 8, CP_PD_PIPE_EDGE);
    if (dir == 2) cine_fill(x + PD_CELL - 2, y + mid - 4, 2, 8, CP_PD_PIPE_EDGE);
  }
  // Centre hub.
  cine_fill(x + mid - 3, y + mid - 3, 6, 6, CP_PD_PIPE);
  cine_put(x + mid - 3, y + mid - 3, CP_PD_PIPE_LIT);
  // Ooze: 4px core along each arm, grown from the entry side. Simplified
  // honest fill: fraction of each arm from the centre outward, entry arm
  // fills first (from the edge inward), exit arm second.
  if (fill > 0.0) {
    double f = fill > 1.0 ? 1.0 : fill;
    for (int dir = 1; dir <= 8; dir <<= 1) {
      if (!(piece & dir)) continue;
      // Entry arm fills in the first half, others in the second half.
      double g = (dir == entry_dir) ? (f < 0.5 ? f * 2.0 : 1.0)
                                    : (f < 0.5 ? 0.0 : (f - 0.5) * 2.0);
      if (g <= 0.0) continue;
      int len = (int)(g * (mid + 1));
      if (len < 1) len = 1;
      int ox = x + mid - 2, oy = y + mid - 2;
      if (dir == 1) cine_fill(ox, y + mid - len, 4, len + 2, CP_PD_OOZE);
      if (dir == 4) cine_fill(ox, y + mid - 2, 4, len + 2, CP_PD_OOZE);
      if (dir == 8) cine_fill(x + mid - len, oy, len + 2, 4, CP_PD_OOZE);
      if (dir == 2) cine_fill(x + mid - 2, oy, len + 2, 4, CP_PD_OOZE);
    }
    cine_fill(x + mid - 2, y + mid - 2, 4, 4, CP_PD_OOZE);
    // Bright meniscus pixel at the hub while flowing.
    if (f < 1.0) cine_put(x + mid - 1, y + mid - 1, CP_PD_OOZE_LIT);
  }
}

// The board: grid, start tap, drain, placed pieces, ooze, cursor.
static void pd_board(double time, int placed, int ooze_cell, double ooze_frac,
                     int cur_col, int cur_row, int holding) {
  cine_fill(0, 0, CINE_W, CINE_PLAY_H, CP_PD_BG);
  // Title strip.
  cine_fill(0, 0, CINE_W, 18, CP_PD_PANEL_DARK);
  cine_fill(0, 17, CINE_W, 1, CP_PD_PANEL_LIT);
  cine_text_utf8(8, 5, "PIPE DREAM", CP_PD_TEXT);
  // Board frame + cells.
  cine_fill(PD_BX - 2, PD_BY - 2, PD_COLS * PD_CELL + 4, PD_ROWS * PD_CELL + 4,
            CP_PD_GRID_LIT);
  cine_fill(PD_BX - 1, PD_BY - 1, PD_COLS * PD_CELL + 2, PD_ROWS * PD_CELL + 2,
            CP_PD_BG_DARK);
  for (int r = 0; r < PD_ROWS; r++)
    for (int c = 0; c < PD_COLS; c++) {
      int x = PD_BX + c * PD_CELL, y = PD_BY + r * PD_CELL;
      cine_fill(x, y, PD_CELL - 1, PD_CELL - 1, CP_PD_BG);
      cine_fill(x, y, PD_CELL - 1, 1, CP_PD_GRID);
      cine_fill(x, y, 1, PD_CELL - 1, CP_PD_GRID);
    }
  // Start tap at the west edge of (0,3): a valve box with a drip.
  {
    int y = PD_BY + 3 * PD_CELL + 4;
    cine_fill(PD_BX - 8, y - 2, 7, 12, CP_PD_START);
    cine_fill(PD_BX - 8, y - 2, 7, 2, CP_PD_PANEL_LIT);
    cine_fill(PD_BX - 2, y + 2, 3, 4, CP_PD_PIPE);
    // Drip before the flow starts (beat 1 onward), then a steady stream.
    if (time > 14.0) {
      int drip = (int)(time * 6.0) % 8;
      if (time < 26.0) cine_put(PD_BX - 1, y + 6 + drip / 2, CP_PD_OOZE);
      else cine_fill(PD_BX - 2, y + 2, 3, 4, CP_PD_OOZE);
    }
  }
  // Drain at the east edge of (9,3): a grating that fills green on the win.
  {
    int y = PD_BY + 3 * PD_CELL + 2;
    int dx = PD_BX + PD_COLS * PD_CELL + 1;
    cine_fill(dx, y, 6, 12, CP_PD_END);
    for (int i = 0; i < 3; i++) cine_fill(dx + 1, y + 2 + i * 4, 4, 1, CP_PD_BG_DARK);
    if (ooze_cell >= PD_PATH_N) {
      int lvl = (int)((time - pd_ooze_cell_time(PD_PATH_N - 1) - 3.4) * 3.0);
      if (lvl > 10) lvl = 10;
      if (lvl > 0) cine_fill(dx + 1, y + 11 - lvl, 4, lvl, CP_PD_OOZE);
    }
  }
  // Placed pieces with their ooze state.
  for (int i = 0; i < placed && i < PD_PATH_N; i++) {
    double fill = 0.0;
    int entry = 8;  // default: from the west
    if (i > 0) {
      // Entry side = opposite of the previous cell's exit direction.
      int pc = pd_path[i - 1].col, pr = pd_path[i - 1].row;
      int cc = pd_path[i].col, cr = pd_path[i].row;
      if (cc > pc) entry = 8; else if (cc < pc) entry = 2;
      else if (cr > pr) entry = 1; else entry = 4;
    }
    if (i < ooze_cell) fill = 1.0;
    else if (i == ooze_cell) fill = ooze_frac;
    pd_piece(pd_path[i].col, pd_path[i].row, pd_path[i].piece, fill, entry);
  }
  // The cursor: a white corner-bracket box around the target cell, with
  // the held piece ghosted inside before it lands.
  if (cur_col >= 0) {
    int x = PD_BX + cur_col * PD_CELL, y = PD_BY + cur_row * PD_CELL;
    int blink = ((int)(time * 4.0)) & 1;
    int col = blink ? CP_PD_CURSOR : CP_PD_TEXT_DIM;
    for (int k = 0; k < 4; k++) {
      cine_fill(x + k, y, 1, 1, col);                 // TL
      cine_fill(x, y + k, 1, 1, col);
      cine_fill(x + PD_CELL - 2 - k, y, 1, 1, col);   // TR
      cine_fill(x + PD_CELL - 2, y + k, 1, 1, col);
      cine_fill(x + k, y + PD_CELL - 2, 1, 1, col);   // BL
      cine_fill(x, y + PD_CELL - 2 - k, 1, 1, col);
      cine_fill(x + PD_CELL - 2 - k, y + PD_CELL - 2, 1, 1, col);  // BR
      cine_fill(x + PD_CELL - 2, y + PD_CELL - 2 - k, 1, 1, col);
    }
    if (holding >= 0 && placed < PD_PATH_N) {
      // Ghost of the held piece: dim arms, no flanges.
      int piece = pd_path[placed].piece;
      int mid = PD_CELL / 2;
      for (int dir = 1; dir <= 8; dir <<= 1) {
        if (!(piece & dir)) continue;
        if (dir == 1) cine_fill(x + mid - 1, y + 2, 2, mid - 2, CP_PD_TEXT_DIM);
        if (dir == 4) cine_fill(x + mid - 1, y + mid, 2, mid - 2, CP_PD_TEXT_DIM);
        if (dir == 8) cine_fill(x + 2, y + mid - 1, mid - 2, 2, CP_PD_TEXT_DIM);
        if (dir == 2) cine_fill(x + mid, y + mid - 1, mid - 2, 2, CP_PD_TEXT_DIM);
      }
    }
  }
}

// The side panel: NEXT queue (5 slots), score, level, and the tension
// beat's discard flash.
static void pd_panel(double time, int placed, int score, int discard_flash) {
  int px = PD_PX, pw = CINE_W - PD_PX - 6;
  cine_fill(px, PD_BY - 2, pw, PD_ROWS * PD_CELL + 4, CP_PD_PANEL);
  cine_fill(px, PD_BY - 2, pw, 1, CP_PD_PANEL_LIT);
  cine_fill(px, PD_BY - 2, 1, PD_ROWS * PD_CELL + 4, CP_PD_PANEL_LIT);
  cine_fill(px + pw - 1, PD_BY - 2, 1, PD_ROWS * PD_CELL + 4, CP_PD_PANEL_DARK);
  cine_text_utf8(px + 6, PD_BY + 3, "NEXT", CP_PD_TEXT);
  // Five queue slots, each a mini piece in a 20px box. The top slot is the
  // piece in hand; during the discard flash it shows the WRONG piece in
  // warning colour, then the queue shifts.
  for (int s = 0; s < 5; s++) {
    int sy = PD_BY + 14 + s * 20;
    int wrong = (s == 0 && discard_flash);
    cine_fill(px + 6, sy, 24, 18, wrong ? CP_PD_WARN : CP_PD_BG_DARK);
    cine_fill(px + 6, sy, 24, 1, CP_PD_PANEL_LIT);
    int piece = wrong ? PD_NS : pd_queue_piece(placed, s);
    // Mini piece: 2px arms in an 18px box.
    int mx = px + 6 + 12, my = sy + 9;
    int col = wrong ? CP_PD_BG_DARK : CP_PD_PIPE_LIT;
    if (piece & 1) cine_fill(mx - 1, my - 7, 2, 7, col);
    if (piece & 4) cine_fill(mx - 1, my, 2, 7, col);
    if (piece & 8) cine_fill(mx - 7, my - 1, 7, 2, col);
    if (piece & 2) cine_fill(mx, my - 1, 7, 2, col);
    cine_fill(mx - 1, my - 1, 2, 2, col);
    if (s == 0 && !wrong) {
      // "in hand" arrow
      cine_text_utf8(px + 34, sy + 5, "<", CP_PD_GOOD);
    }
  }
  char buf[24];
  snprintf(buf, sizeof(buf), "SCORE %05d", score);
  cine_text_utf8(px + 6, PD_BY + 118, buf, CP_PD_TEXT);
  snprintf(buf, sizeof(buf), "LEVEL 01");
  cine_text_utf8(px + 6, PD_BY + 130, buf, CP_PD_TEXT_DIM);
  // Flow meter: how far the ooze has come, as a green bar.
  int filled = (int)(score / 100);
  if (filled > PD_PATH_N) filled = PD_PATH_N;
  cine_fill(px + 6, PD_BY + 142, 100, 6, CP_PD_BG_DARK);
  if (filled > 0) cine_fill(px + 6, PD_BY + 142, filled * 100 / PD_PATH_N, 6, CP_PD_OOZE);
  (void)time;
}

// The win banner: a Workbench-style requester over the board.
static void pd_win(double time) {
  double t = time - 81.0;
  if (t < 0.0) return;
  int w = 180, h = 54;
  int x = PD_BX + (PD_COLS * PD_CELL - w) / 2;
  int y = PD_BY + (PD_ROWS * PD_CELL - h) / 2;
  cine_fill(x + 2, y + 2, w, h, CP_PD_BG_DARK);       // drop shadow
  cine_fill(x, y, w, h, CP_PD_PANEL);
  cine_fill(x, y, w, 1, CP_PD_PANEL_LIT);
  cine_fill(x, y, 1, h, CP_PD_PANEL_LIT);
  cine_fill(x + w - 1, y, 1, h, CP_PD_PANEL_DARK);
  cine_fill(x, y + h - 1, w, 1, CP_PD_PANEL_DARK);
  cine_fill(x + 2, y + 2, w - 4, 10, CP_PD_PANEL_DARK);
  cine_text_utf8(x + 8, y + 4, "PIPE DREAM", CP_PD_TEXT);
  const char *msg = "LEVEL COMPLETE";
  int mw = cine_text_w_utf8(msg, -1);
  cine_text_utf8(x + (w - mw) / 2, y + 20, msg, CP_PD_GOOD);
  // The bonus tally climbs for 4 s, then holds.
  int bonus = (int)(t < 4.0 ? t / 4.0 * 2500 : 2500);
  char buf[32];
  snprintf(buf, sizeof(buf), "BONUS %05d", bonus);
  int bw = cine_text_w_utf8(buf, -1);
  cine_text_utf8(x + (w - bw) / 2, y + 34, buf, CP_PD_TEXT);
}

static void draw_retro_pipe_dream(RenderTarget *surface, Uint32 phase, int scale,
                                  double fade, Uint32 seed) {
  (void)scale; (void)seed;
  cine_build_palette();
  cine_clip_y0 = 0;
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);

  // How many pieces are laid, and where the ooze is.
  int placed = 0;
  while (placed < PD_PATH_N && time >= pd_place_time(placed)) placed++;
  int ooze_cell = -1;
  double ooze_frac = 0.0;
  if (time >= 26.0) {
    double ot = (time - 26.0) / 3.4;
    ooze_cell = (int)ot;
    ooze_frac = ot - ooze_cell;
    if (ooze_cell > PD_PATH_N) { ooze_cell = PD_PATH_N; ooze_frac = 1.0; }
  }
  // The cursor: moves to the next cell ~1.2 s before the piece lands,
  // holds the ghost, then the piece snaps in. Between placements it
  // rests on the last placed cell. During beat 0 it browses the queue.
  int cur_col = -1, cur_row = -1, holding = -1;
  if (placed < PD_PATH_N) {
    double next_t = pd_place_time(placed);
    if (time >= next_t - 1.2) {
      cur_col = pd_path[placed].col;
      cur_row = pd_path[placed].row;
      holding = placed;
    } else if (placed > 0) {
      cur_col = pd_path[placed - 1].col;
      cur_row = pd_path[placed - 1].row;
    } else {
      // Beat 0: browse down the queue and back.
      cur_col = 0; cur_row = 3;
    }
  } else {
    cur_col = pd_path[PD_PATH_N - 1].col;
    cur_row = pd_path[PD_PATH_N - 1].row;
  }
  // The tension beat (40-56): at 44-47 s the queue's top slot shows a wrong
  // piece (flashing), the cursor pulls back to the previous cell, then the
  // discard lands and the right piece is held again. Placement timing is
  // unchanged — the hesitation is pure theatre over the honest schedule.
  int discard_flash = (time >= 44.0 && time < 47.0) ? (((int)(time * 6.0)) & 1) : 0;
  if (time >= 44.0 && time < 46.0 && placed > 0) {
    cur_col = pd_path[placed - 1].col;
    cur_row = pd_path[placed - 1].row;
    holding = -1;
  }
  // Score: 100 per piece the ooze has fully passed, +50 per placed piece.
  int passed = ooze_cell < 0 ? 0 : (ooze_cell > PD_PATH_N ? PD_PATH_N : ooze_cell);
  int score = passed * 100 + placed * 50;
  if (time >= 81.0) score += (int)((time - 81.0) < 4.0 ? (time - 81.0) / 4.0 * 2500 : 2500);

  pd_board(time, placed, ooze_cell, ooze_frac, cur_col, cur_row, holding);
  pd_panel(time, placed, score, discard_flash);
  pd_win(time);

  // Narration beats, typed in the bottom bar like the other retro scenes.
  const char *message;
  double beat_start;
  if (time < 12.0) {
    message = i18n("The board is empty and the tap is cold. Five pieces wait in the queue. The player studies the route before the first click.");
    beat_start = 0.0;
  } else if (time < 24.0) {
    message = i18n("Click. Click. The first pipes land true, elbow to straight. The tap starts to drip — the ooze is coming, and it does not wait.");
    beat_start = 12.0;
  } else if (time < 40.0) {
    message = i18n("The ooze is in the pipe. The player builds four cells ahead, no faster, no slower. Every piece joins the chain; nothing leaks.");
    beat_start = 24.0;
  } else if (time < 56.0) {
    message = i18n("The queue offers a straight where an elbow belongs. The cursor pulls back. One wrong piece would end it — discard, and the right one lands.");
    beat_start = 40.0;
  } else if (time < 74.0) {
    message = i18n("The home stretch. The ooze is two cells behind the cursor and gaining nothing. The drain is in sight, and the route has never leaked.");
    beat_start = 56.0;
  } else {
    message = i18n("The drain fills green. LEVEL COMPLETE — the bonus tallies, the cursor rests. Somewhere a 1989 modem hums its approval.");
    beat_start = 74.0;
  }
  // The bar: reuse the C64 bar's typewriter + date layout but in PD colours.
  {
    int y0 = CINE_PLAY_H;
    cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_PD_BG_DARK);
    cine_fill(0, y0, CINE_W, 1, CP_PD_PANEL_LIT);
    // Date, bottom right, dim — same ladder as the Batman panel.
    static char dline[48];
    static int cached_yday = -1;
    static unsigned cached_epoch = 0;
    time_t raw = time(NULL);
    struct tm tmn;
    if (localtime_safe(&raw, &tmn) &&
        (tmn.tm_yday != cached_yday || i18n_locale_epoch() != cached_epoch)) {
      cached_yday = tmn.tm_yday;
      cached_epoch = i18n_locale_epoch();
      strftime(dline, sizeof dline, "%A %d %b", &tmn);
      if (cine_text_w_utf8(dline, -1) > CINE_W / 2) {
        strftime(dline, sizeof dline, "%A %d", &tmn);
        if (cine_text_w_utf8(dline, -1) > CINE_W / 2)
          strftime(dline, sizeof dline, "%a %d", &tmn);
      }
    }
    int dw = cine_text_w_utf8(dline, -1);
    int dx = CINE_W - dw - 6;
    cine_text_utf8(dx, y0 + 36, dline, CP_PD_TEXT_DIM);
    // Typewriter narration, wrapped to four lines, last line short of the date.
    double bt = time - beat_start;
    int cps[512];
    int len = cine_decode(message, cps, 512);
    int shown = (int)(bt * 28.0);
    if (shown > len) shown = len;
    int tx = 6, ty = y0 + 4, max_w = CINE_W - 12;
    int x = tx, line = 0;
    for (int i = 0; i < shown && line < 4; i++) {
      int w = cine_adv_cp(cps[i]);
      int limit = (line == 3) ? dx - 4 - tx : max_w;
      if (x + w > tx + limit && x > tx) { x = tx; ty += 10; line++; }
      if (line >= 4) break;
      cine_glyph_cp(x, ty, cps[i], CP_PD_TEXT);
      x += w;
    }
    if (shown < len && (((int)(bt * 2.0)) & 1))
      cine_fill(x, ty, 4, 7, CP_PD_CURSOR);
  }

  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}