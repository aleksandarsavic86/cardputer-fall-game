// FALL - a classic falling-ball game for the M5Stack Cardputer ADV
// made by Maecenium
//
// Hold the Cardputer at 90 degrees (portrait).
//   w   = move ball left
//   alt = move ball right
// Platforms rise from below. Drop through the gaps and
// don't get squished against the spikes at the top!

#include <Arduino.h>
#include <M5Cardputer.h>
#include <Preferences.h>

// ---------- Display / layout ----------
// If the screen is upside down for how you hold it, change 0 to 2.
#define PORTRAIT_ROTATION 0

static const int SCR_W  = 135;
static const int SCR_H  = 240;
static const int HUD_H  = 24;             // two text rows + separator
static const int PLAY_H = SCR_H - HUD_H;  // playfield height

// ---------- Game tuning ----------
static const int   FRAME_MS   = 33;       // ~30 fps
static const int   N_PLAT     = 6;
static const int   SPACING    = 52;       // vertical distance between platforms
static const int   PLAT_H     = 6;
static const int   GAP_W      = 30;
static const int   BALL_R     = 5;
static const int   SPIKE_H    = 7;
static const float MOVE_SPEED = 2.6f;
static const float GRAVITY    = 0.35f;
static const float MAX_FALL   = 4.0f;

// ---------- Colors (autumn palette) ----------
static uint16_t C_BG, C_PLAT, C_PLAT_HI, C_BALL, C_BALL_HI, C_SPIKE, C_TEXT, C_DIM;

// ---------- State ----------
enum State { TITLE, PLAYING, GAME_OVER };
State state = TITLE;

struct Plat {
  float y;
  int   gx;
  bool  scored;
};
Plat plats[N_PLAT];

float bx, by, vy;
int   score = 0;
int   highScore = 0;
bool  hudDirty = true;
uint32_t lastFrame = 0;
uint32_t stateSince = 0;

M5Canvas canvas(&M5Cardputer.Display);
Preferences prefs;

// ---------- Helpers ----------
float scrollSpeed() {
  float s = 0.8f + score * 0.04f;
  return s > 2.6f ? 2.6f : s;
}

int randomGap() {
  return random(4, SCR_W - GAP_W - 4);
}

void resetGame() {
  score = 0;
  vy = 0;
  for (int i = 0; i < N_PLAT; i++) {
    plats[i].y = 80 + i * SPACING;
    plats[i].gx = randomGap();
    plats[i].scored = false;
  }
  plats[0].gx = 5;  // keep the gap away from the starting ball
  bx = SCR_W / 2;
  by = plats[0].y - BALL_R;
  hudDirty = true;
}

void drawHud() {
  auto &d = M5Cardputer.Display;
  d.fillRect(0, 0, SCR_W, HUD_H, TFT_BLACK);
  d.setTextSize(1);
  d.setTextColor(C_TEXT, TFT_BLACK);

  // Row 1: credits
  d.setTextDatum(top_center);
  d.drawString("made by Maecenium", SCR_W / 2, 2);

  // Row 2: score, highscore, controls
  char buf[24];
  snprintf(buf, sizeof(buf), "S%d H%d", min(score, 999), min(highScore, 999));
  d.setTextDatum(top_left);
  d.drawString(buf, 2, 13);
  d.setTextColor(C_DIM, TFT_BLACK);
  d.setTextDatum(top_right);
  d.drawString("w(L) alt(R)", SCR_W - 2, 13);

  d.drawFastHLine(0, HUD_H - 1, SCR_W, C_PLAT);
  hudDirty = false;
}

void drawWorld() {
  canvas.fillSprite(C_BG);

  // Platforms
  for (int i = 0; i < N_PLAT; i++) {
    int y = (int)plats[i].y;
    int gx = plats[i].gx;
    int rx = gx + GAP_W;
    canvas.fillRect(0, y, gx, PLAT_H, C_PLAT);
    canvas.fillRect(rx, y, SCR_W - rx, PLAT_H, C_PLAT);
    canvas.drawFastHLine(0, y, gx, C_PLAT_HI);
    canvas.drawFastHLine(rx, y, SCR_W - rx, C_PLAT_HI);
  }

  // Ceiling spikes
  for (int x = 0; x < SCR_W; x += 9) {
    canvas.fillTriangle(x, 0, x + 9, 0, x + 4, SPIKE_H, C_SPIKE);
  }

  // Ball
  canvas.fillCircle((int)bx, (int)by, BALL_R, C_BALL);
  canvas.fillCircle((int)bx - 2, (int)by - 2, 1, C_BALL_HI);
}

void overlayText(const char *l1, const char *l2, const char *l3) {
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(C_TEXT);
  canvas.setTextSize(2);
  canvas.drawString(l1, SCR_W / 2, PLAY_H / 2 - 22);
  canvas.setTextSize(1);
  canvas.drawString(l2, SCR_W / 2, PLAY_H / 2 + 2);
  canvas.setTextColor(C_DIM);
  canvas.drawString(l3, SCR_W / 2, PLAY_H / 2 + 18);
}

void pushCanvas() {
  canvas.pushSprite(0, HUD_H);
}

void gameOver() {
  state = GAME_OVER;
  stateSince = millis();
  if (score > highScore) {
    highScore = score;
    prefs.putUInt("hi", highScore);
  }
  hudDirty = true;
}

// ---------- Game step ----------
void updateGame(bool left, bool right) {
  float s = scrollSpeed();

  // Platforms rise
  for (int i = 0; i < N_PLAT; i++) plats[i].y -= s;

  // Recycle platforms that left the top
  for (int i = 0; i < N_PLAT; i++) {
    if (plats[i].y + PLAT_H < 0) {
      float maxY = 0;
      for (int j = 0; j < N_PLAT; j++) if (plats[j].y > maxY) maxY = plats[j].y;
      plats[i].y = maxY + SPACING;
      plats[i].gx = randomGap();
      plats[i].scored = false;
    }
  }

  // Horizontal movement
  if (left)  bx -= MOVE_SPEED;
  if (right) bx += MOVE_SPEED;
  if (bx < BALL_R) bx = BALL_R;
  if (bx > SCR_W - BALL_R) bx = SCR_W - BALL_R;

  // Vertical movement + platform landing
  vy += GRAVITY;
  if (vy > MAX_FALL) vy = MAX_FALL;
  float prevBottom = by + BALL_R;
  by += vy;
  float bottom = by + BALL_R;

  bool landed = false;
  for (int i = 0; i < N_PLAT && !landed; i++) {
    bool inGap = (bx - BALL_R >= plats[i].gx) && (bx + BALL_R <= plats[i].gx + GAP_W);
    if (inGap) continue;
    if (prevBottom <= plats[i].y + s + 1.0f && bottom >= plats[i].y) {
      by = plats[i].y - BALL_R;
      vy = 0;
      landed = true;
    }
  }

  // While passing through a gap, keep the ball inside its walls
  if (!landed) {
    for (int i = 0; i < N_PLAT; i++) {
      if (by + BALL_R > plats[i].y && by - BALL_R < plats[i].y + PLAT_H) {
        float lo = plats[i].gx + BALL_R;
        float hi = plats[i].gx + GAP_W - BALL_R;
        if (bx < lo) bx = lo;
        if (bx > hi) bx = hi;
      }
    }
  }

  // Score: ball fully below a platform
  for (int i = 0; i < N_PLAT; i++) {
    if (!plats[i].scored && by - BALL_R > plats[i].y + PLAT_H) {
      plats[i].scored = true;
      score++;
      hudDirty = true;
    }
  }

  // Squished against the spikes?
  if (by - BALL_R <= SPIKE_H) gameOver();
}

// ---------- Arduino ----------
void setup() {
  Serial.begin(115200);
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  Serial.printf("FALL boot, reset reason %d, free heap %u\n", (int)esp_reset_reason(), ESP.getFreeHeap());
  M5Cardputer.Display.setRotation(PORTRAIT_ROTATION);
  M5Cardputer.Display.fillScreen(TFT_BLACK);

  C_BG       = M5Cardputer.Display.color565(28, 16, 12);
  C_PLAT     = M5Cardputer.Display.color565(200, 100, 30);
  C_PLAT_HI  = M5Cardputer.Display.color565(240, 160, 60);
  C_BALL     = M5Cardputer.Display.color565(255, 215, 60);
  C_BALL_HI  = M5Cardputer.Display.color565(255, 255, 220);
  C_SPIKE    = M5Cardputer.Display.color565(200, 40, 40);
  C_TEXT     = M5Cardputer.Display.color565(250, 235, 210);
  C_DIM      = M5Cardputer.Display.color565(170, 140, 110);

  canvas.setColorDepth(16);
  if (!canvas.createSprite(SCR_W, PLAY_H)) {
    M5Cardputer.Display.setTextColor(TFT_RED);
    M5Cardputer.Display.drawString("SPRITE FAIL", 4, 100);
    Serial.println("createSprite failed");
    while (true) delay(1000);
  }

  prefs.begin("fallgame", false);
  highScore = prefs.getUInt("hi", 0);

  randomSeed(esp_random());
  resetGame();
  stateSince = millis();
}

void loop() {
  M5Cardputer.update();

  uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  lastFrame = now;

  bool left  = M5Cardputer.Keyboard.isKeyPressed('w') || M5Cardputer.Keyboard.isKeyPressed('W');
  bool right = M5Cardputer.Keyboard.keysState().alt;

  switch (state) {
    case TITLE:
      drawWorld();
      overlayText("FALL", "Don't get squished!", "press w or alt");
      pushCanvas();
      if (hudDirty) drawHud();
      if ((left || right) && now - stateSince > 300) {
        resetGame();
        state = PLAYING;
      }
      break;

    case PLAYING:
      updateGame(left, right);
      if (state == PLAYING) {
        drawWorld();
        pushCanvas();
      }
      if (hudDirty) drawHud();
      break;

    case GAME_OVER:
      drawWorld();
      {
        char buf[24];
        snprintf(buf, sizeof(buf), "Score %d", score);
        overlayText("SQUISHED!", buf, "press w or alt");
      }
      pushCanvas();
      if (hudDirty) drawHud();
      if ((left || right) && now - stateSince > 800) {
        resetGame();
        state = PLAYING;
      }
      break;
  }
}
