#include <M5Cardputer.h>
#include <Preferences.h>

M5Canvas canvas(&M5Cardputer.Display);
Preferences prefs;

// Portrait dimensions (135 wide x 240 tall)
const int SCREEN_W = 135;
const int SCREEN_H = 240;
const int HUD_H = 24;

// Player ball
float ballX = SCREEN_W / 2.0f;
float ballY = 60.0f;
float ballVY = 0.0f;
const int BALL_R = 6;
const float MOVE_SPEED = 3.2f;
const float GRAVITY = 0.35f;

// Platforms
struct Platform {
    float y;
    int gapX;
    int gapW;
    bool scored;
};

const int NUM_PLATFORMS = 5;
Platform platforms[NUM_PLATFORMS];
const int PLAT_H = 7;
const int PLAT_SPACING = 46;
float scrollSpeed = 1.1f;

// Game state
int score = 0;
int highScore = 0;
bool gameOver = false;

void resetGame() {
    score = 0;
    scrollSpeed = 1.1f;
    ballX = SCREEN_W / 2.0f;
    ballY = HUD_H + 30;
    ballVY = 0.0f;
    gameOver = false;

    for (int i = 0; i < NUM_PLATFORMS; i++) {
        platforms[i].y = HUD_H + 80 + i * PLAT_SPACING;
        platforms[i].gapW = 34;
        platforms[i].gapX = random(8, SCREEN_W - platforms[i].gapW - 8);
        platforms[i].scored = false;
    }
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);

    // Rotation 0 = 135x240 Portrait (90 degrees from standard landscape)
    M5Cardputer.Display.setRotation(0);
    M5Cardputer.Display.setBrightness(180);

    canvas.createSprite(SCREEN_W, SCREEN_H);

    prefs.begin("fallgame", false);
    highScore = prefs.getInt("hi", 0);

    randomSeed(esp_random());
    resetGame();
}

void updateGame() {
    M5Cardputer.update();
    auto state = M5Cardputer.Keyboard.keysState();

    // Controls: 'w' = Left, 'alt' = Right
    bool moveLeft = M5Cardputer.Keyboard.isKeyPressed('w') || M5Cardputer.Keyboard.isKeyPressed('W');
    bool moveRight = state.alt;

    if (gameOver) {
        if (moveLeft || moveRight || state.enter || state.space) {
            delay(200);
            resetGame();
        }
        return;
    }

    if (moveLeft) ballX -= MOVE_SPEED;
    if (moveRight) ballX += MOVE_SPEED;

    // Keep ball inside horizontal walls
    if (ballX < BALL_R) ballX = BALL_R;
    if (ballX > SCREEN_W - BALL_R) ballX = SCREEN_W - BALL_R;

    // Apply gravity
    ballVY += GRAVITY;
    if (ballVY > 5.0f) ballVY = 5.0f;
    ballY += ballVY;

    // Scroll platforms upward and check collisions
    for (int i = 0; i < NUM_PLATFORMS; i++) {
        platforms[i].y -= scrollSpeed;

        // Recycle platform when it passes top HUD
        if (platforms[i].y < HUD_H - PLAT_H) {
            float maxY = 0;
            for (int j = 0; j < NUM_PLATFORMS; j++) {
                if (platforms[j].y > maxY) maxY = platforms[j].y;
            }
            platforms[i].y = maxY + PLAT_SPACING;
            platforms[i].gapW = max(24, 36 - (score / 10));
            platforms[i].gapX = random(6, SCREEN_W - platforms[i].gapW - 6);
            platforms[i].scored = false;
        }

        // Score point when passing a platform
        if (!platforms[i].scored && platforms[i].y < ballY) {
            platforms[i].scored = true;
            score++;
            scrollSpeed = min(2.8f, 1.1f + (score * 0.025f));
            if (score > highScore) {
                highScore = score;
                prefs.putInt("hi", highScore);
            }
        }

        // Land on solid part of platform
        bool inGap = (ballX - BALL_R + 2 >= platforms[i].gapX) &&
                     (ballX + BALL_R - 2 <= platforms[i].gapX + platforms[i].gapW);

        if (!inGap && ballVY >= 0) {
            float ballBottom = ballY + BALL_R;
            if (ballBottom >= platforms[i].y && ballBottom <= platforms[i].y + PLAT_H + 5) {
                ballY = platforms[i].y - BALL_R;
                ballVY = 0;
            }
        }
    }

    // Bottom floor catch (so you only lose by getting squished at the top)
    if (ballY > SCREEN_H - BALL_R) {
        ballY = SCREEN_H - BALL_R;
        ballVY = 0;
    }

    // Squished against the top HUD ceiling = Game Over
    if (ballY - BALL_R <= HUD_H) {
        gameOver = true;
    }
}

void drawGame() {
    canvas.fillScreen(BLACK);

    // Draw platforms
    for (int i = 0; i < NUM_PLATFORMS; i++) {
        int py = (int)platforms[i].y;
        if (py + PLAT_H > HUD_H) {
            // Left segment
            if (platforms[i].gapX > 0) {
                canvas.fillRect(0, py, platforms[i].gapX, PLAT_H, TFT_CYAN);
            }
            // Right segment
            int rightX = platforms[i].gapX + platforms[i].gapW;
            if (rightX < SCREEN_W) {
                canvas.fillRect(rightX, py, SCREEN_W - rightX, PLAT_H, TFT_CYAN);
            }
        }
    }

    // Draw spiky ceiling line under HUD
    for (int x = 0; x < SCREEN_W; x += 6) {
        canvas.fillTriangle(x, HUD_H, x + 6, HUD_H, x + 3, HUD_H + 4, TFT_RED);
    }

    // Draw player ball
    canvas.fillCircle((int)ballX, (int)ballY, BALL_R, TFT_YELLOW);

    // Top HUD Background
    canvas.fillRect(0, 0, SCREEN_W, HUD_H, TFT_NAVY);
    canvas.setTextSize(1);

    // Row 1: made by Maecenium
    canvas.setTextColor(TFT_WHITE, TFT_NAVY);
    canvas.setCursor(4, 3);
    canvas.print("made by Maecenium");

    // Row 2: score, highscore and text w (L), alt (R)
    canvas.setTextColor(TFT_GREEN, TFT_NAVY);
    canvas.setCursor(4, 14);
    canvas.printf("S:%d HI:%d w(L) alt(R)", score, highScore);

    // Game Over overlay
    if (gameOver) {
        canvas.fillRect(12, 95, SCREEN_W - 24, 52, TFT_MAROON);
        canvas.drawRect(12, 95, SCREEN_W - 24, 52, TFT_WHITE);
        canvas.setTextColor(TFT_WHITE, TFT_MAROON);
        canvas.setCursor(36, 104);
        canvas.print("SQUISHED!");
        canvas.setCursor(22, 120);
        canvas.print("w or alt: Retry");
    }

    canvas.pushSprite(0, 0);
}

void loop() {
    updateGame();
    drawGame();
    delay(16); // ~60 FPS
}
