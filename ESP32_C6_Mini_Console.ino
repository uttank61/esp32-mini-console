
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <time.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// =====================================================
// ESP32-C6 MINI CONSOLE
// Single-file Arduino project
// =====================================================

// ---------- WIFI SETTINGS ----------
const char* WIFI_SSID = "enter ur ssid";
const char* WIFI_PASSWORD = "enter ur ssid";

// India time zone
const char* TZ_INFO = "IST-5:30";

// ---------- OLED PINS ----------
#define OLED_SCLK  0
#define OLED_MOSI  1
#define OLED_RESET 2
#define OLED_DC    3
#define OLED_CS    4

// ---------- BUTTONS ----------
#define BTN_LEFT   15
#define BTN_OK     22
#define BTN_RIGHT  19

// ---------- HALL SENSOR ----------
#define HALL_PIN   20

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &SPI,
  OLED_DC,
  OLED_RESET,
  OLED_CS
);

// ---------- APPLICATION STATES ----------
enum AppState {
  MENU,
  PONG,
  TETRIS,
  SNAKE,
  SHOOTER,
  ROCKET,
  CLOCK_APP,
  POMODORO,
  STOPWATCH,
  ALARM_APP,
  SETTINGS
};

AppState app = MENU;

// ---------- BUTTON HANDLING ----------
bool leftPressed = false;
bool rightPressed = false;
bool okPressed = false;

bool oldLeft = false;
bool oldRight = false;
bool oldOK = false;

unsigned long lastInput = 0;

void readButtons() {
  bool l = digitalRead(BTN_LEFT) == LOW;
  bool r = digitalRead(BTN_RIGHT) == LOW;
  bool o = digitalRead(BTN_OK) == LOW;

  leftPressed = l && !oldLeft;
  rightPressed = r && !oldRight;
  okPressed = o && !oldOK;

  oldLeft = l;
  oldRight = r;
  oldOK = o;
}

// ---------- MENU ----------
const char* menuItems[] = {
  "Pong",
  "Tetris",
  "Snake",
  "Space Shooter",
  "Rocket Battle",
  "Clock",
  "Pomodoro",
  "Stopwatch",
  "Alarms",
  "Settings"
};

const int MENU_COUNT = 10;
int menuIndex = 0;

// ---------- GAME TIMING ----------
unsigned long lastGameUpdate = 0;
unsigned long gameDelay = 120;

// =====================================================
// ESP-NOW MULTIPLAYER
// =====================================================

#define PACKET_HELLO 1
#define PACKET_ACK   2
#define PACKET_GAME  3

struct NetworkPacket {
  uint8_t type;
  uint8_t playerX;
  uint8_t health;
  uint8_t fireSequence;
  uint8_t gameStarted;
};

uint8_t broadcastAddress[] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

uint8_t peerAddress[6] = {0};

volatile bool packetReceived = false;
NetworkPacket incomingPacket;
uint8_t incomingMAC[6];

bool paired = false;
bool pairingRequested = false;
bool networkReady = false;

uint8_t myX = 60;
uint8_t enemyX = 60;

uint8_t myHealth = 5;
uint8_t enemyHealth = 5;

uint8_t myFireSequence = 0;
uint8_t enemyFireSequence = 0;

int incomingBulletX = -1;
int incomingBulletY = -1;

unsigned long lastNetworkSend = 0;
unsigned long lastPairAttempt = 0;

portMUX_TYPE networkMux = portMUX_INITIALIZER_UNLOCKED;

bool sameMAC(const uint8_t* a, const uint8_t* b) {
  for (int i = 0; i < 6; i++) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

void receiveCallback(
  const esp_now_recv_info_t* info,
  const uint8_t* data,
  int length
) {
  if (length != sizeof(NetworkPacket)) return;

  portENTER_CRITICAL(&networkMux);

  memcpy(&incomingPacket, data, sizeof(NetworkPacket));
  memcpy(incomingMAC, info->src_addr, 6);
  packetReceived = true;

  portEXIT_CRITICAL(&networkMux);
}

bool addPeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return true;

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0;
  peer.encrypt = false;
  peer.ifidx = WIFI_IF_STA;

  return esp_now_add_peer(&peer) == ESP_OK;
}

void sendPacket(const void* p, const uint8_t* mac) {
  if (!networkReady) return;

  esp_now_send(
    mac,
    (const uint8_t*)p,
    sizeof(NetworkPacket)
  );
}

void sendHello() {
  NetworkPacket p = {};
  p.type = PACKET_HELLO;

  sendPacket(&p, broadcastAddress);
}

void processNetwork() {
  if (!packetReceived) return;

  NetworkPacket p;
  uint8_t mac[6];

  portENTER_CRITICAL(&networkMux);
  p = incomingPacket;
  memcpy(mac, incomingMAC, 6);
  packetReceived = false;
  portEXIT_CRITICAL(&networkMux);

  if (p.type == PACKET_HELLO) {
    if (!paired) {
      memcpy(peerAddress, mac, 6);
      addPeer(mac);
      paired = true;

      NetworkPacket ack = {};
      ack.type = PACKET_ACK;
      sendPacket(&ack, peerAddress);
    }
  }

  else if (p.type == PACKET_ACK) {
    if (!paired) {
      memcpy(peerAddress, mac, 6);
      addPeer(mac);
      paired = true;
    }
  }

  else if (p.type == PACKET_GAME && paired) {
    if (!sameMAC(mac, peerAddress)) return;

    enemyX = p.playerX;
    enemyHealth = p.health;

    if (p.fireSequence != enemyFireSequence) {
      enemyFireSequence = p.fireSequence;

      incomingBulletX = enemyX;
      incomingBulletY = 10;
    }
  }
}

void sendGameState() {
  if (!paired) return;

  NetworkPacket p = {};
  p.type = PACKET_GAME;
  p.playerX = myX;
  p.health = myHealth;
  p.fireSequence = myFireSequence;
  p.gameStarted = 1;

  sendPacket(&p, peerAddress);
}

void startNetworking() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  // Connect both consoles to the same Wi-Fi AP.
  // ESP-NOW uses the AP's channel.
  if (strlen(WIFI_SSID) > 0 &&
      strcmp(WIFI_SSID, "YOUR_WIFI_NAME") != 0) {

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long start = millis();

    while (WiFi.status() != WL_CONNECTED &&
           millis() - start < 12000) {
      delay(100);
    }
  }

  if (esp_now_init() != ESP_OK) {
    networkReady = false;
    return;
  }

  esp_now_register_recv_cb(receiveCallback);
  addPeer(broadcastAddress);

  networkReady = true;
}

// =====================================================
// PONG
// =====================================================

int pongBallX = 64;
int pongBallY = 32;
int pongVX = 2;
int pongVY = 1;

int pongPlayerY = 25;
int pongEnemyY = 25;

int pongScore = 0;

void resetPong() {
  pongBallX = 64;
  pongBallY = 32;
  pongVX = random(0, 2) ? 2 : -2;
  pongVY = random(0, 2) ? 1 : -1;
}

void updatePong() {
  if (leftPressed) pongPlayerY -= 5;
  if (rightPressed) pongPlayerY += 5;

  pongPlayerY = constrain(pongPlayerY, 0, 44);

  pongEnemyY += (pongBallY > pongEnemyY + 10) ? 2 : -2;
  pongEnemyY = constrain(pongEnemyY, 0, 44);

  pongBallX += pongVX;
  pongBallY += pongVY;

  if (pongBallY <= 1 || pongBallY >= 62) pongVY *= -1;

  if (pongBallX <= 9 &&
      pongBallY >= pongPlayerY &&
      pongBallY <= pongPlayerY + 20) {
    pongVX = abs(pongVX);
    pongScore++;
  }

  if (pongBallX >= 119 &&
      pongBallY >= pongEnemyY &&
      pongBallY <= pongEnemyY + 20) {
    pongVX = -abs(pongVX);
  }

  if (pongBallX < 0 || pongBallX > 127) resetPong();
}

void drawPong() {
  display.clearDisplay();

  display.drawRect(2, pongPlayerY, 4, 20, SSD1306_WHITE);
  display.drawRect(122, pongEnemyY, 4, 20, SSD1306_WHITE);

  display.fillCircle(pongBallX, pongBallY, 2, SSD1306_WHITE);

  display.setCursor(48, 0);
  display.print("PONG ");
  display.print(pongScore);

  display.display();
}

// =====================================================
// SNAKE
// =====================================================

#define SNAKE_MAX 100

int snakeX[SNAKE_MAX];
int snakeY[SNAKE_MAX];

int snakeLength = 4;
int snakeDX = 4;
int snakeDY = 0;

int foodX = 60;
int foodY = 32;

bool snakeDead = false;

void resetSnake() {
  snakeLength = 4;
  snakeDX = 4;
  snakeDY = 0;
  snakeDead = false;

  for (int i = 0; i < snakeLength; i++) {
    snakeX[i] = 40 - i * 4;
    snakeY[i] = 32;
  }

  foodX = random(3, 30) * 4;
  foodY = random(3, 14) * 4;
}

void updateSnake() {
  if (snakeDead) {
    if (okPressed) {
      resetSnake();
    }
    return;
  }

  if (leftPressed) {
    if (snakeDY == 0) {
      snakeDX = 0;
      snakeDY = -4;
    } else {
      snakeDX = -4;
      snakeDY = 0;
    }
  }

  if (rightPressed) {
    if (snakeDY == 0) {
      snakeDX = 0;
      snakeDY = 4;
    } else {
      snakeDX = 4;
      snakeDY = 0;
    }
  }

  int nx = snakeX[0] + snakeDX;
  int ny = snakeY[0] + snakeDY;

  if (nx < 0 || nx >= 128 || ny < 0 || ny >= 64) {
    snakeDead = true;
    return;
  }

  for (int i = 0; i < snakeLength; i++) {
    if (nx == snakeX[i] && ny == snakeY[i]) {
      snakeDead = true;
      return;
    }
  }

  for (int i = snakeLength - 1; i > 0; i--) {
    snakeX[i] = snakeX[i - 1];
    snakeY[i] = snakeY[i - 1];
  }

  snakeX[0] = nx;
  snakeY[0] = ny;

  if (nx == foodX && ny == foodY) {
    if (snakeLength < SNAKE_MAX) snakeLength++;

    foodX = random(0, 32) * 4;
    foodY = random(0, 16) * 4;
  }
}

void drawSnake() {
  display.clearDisplay();

  display.fillRect(foodX, foodY, 4, 4, SSD1306_WHITE);

  for (int i = 0; i < snakeLength; i++) {
    display.fillRect(
      snakeX[i],
      snakeY[i],
      4,
      4,
      SSD1306_WHITE
    );
  }

  if (snakeDead) {
    display.setCursor(30, 25);
    display.print("GAME OVER");
    display.setCursor(20, 40);
    display.print("OK to restart");
  }

  display.display();
}

// =====================================================
// TETRIS
// =====================================================

#define TETRIS_W 10
#define TETRIS_H 16

uint8_t tetrisBoard[TETRIS_H][TETRIS_W];

const uint16_t shapes[7][4] = {
  {0x0F00, 0x4444, 0x0F00, 0x4444},
  {0x0660, 0x0660, 0x0660, 0x0660},
  {0x0E40, 0x4C40, 0x4E00, 0x4640},
  {0x0E80, 0x6440, 0x2E00, 0x4460},
  {0x06C0, 0x8C40, 0x06C0, 0x8C40},
  {0x0C60, 0x4C80, 0x0C60, 0x4C80},
  {0x0E20, 0x44C0, 0x8E00, 0xC440}
};

int tetX = 3;
int tetY = 0;
int tetType = 0;
int tetRotation = 0;
bool tetGameOver = false;
int tetScore = 0;

bool tetrisCell(int type, int rot, int x, int y) {
  uint16_t bits = shapes[type][rot];

  int bit = 15 - (y * 4 + x);

  return (bits >> bit) & 1;
}

bool canPlace(int px, int py, int rot) {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (!tetrisCell(tetType, rot, x, y)) continue;

      int bx = px + x;
      int by = py + y;

      if (bx < 0 || bx >= TETRIS_W || by >= TETRIS_H)
        return false;

      if (by >= 0 && tetrisBoard[by][bx])
        return false;
    }
  }

  return true;
}

void newTetPiece() {
  tetType = random(0, 7);
  tetRotation = 0;
  tetX = 3;
  tetY = 0;

  if (!canPlace(tetX, tetY, tetRotation)) {
    tetGameOver = true;
  }
}

void clearTetLines() {
  for (int y = TETRIS_H - 1; y >= 0; y--) {
    bool full = true;

    for (int x = 0; x < TETRIS_W; x++) {
      if (!tetrisBoard[y][x]) full = false;
    }

    if (full) {
      tetScore++;

      for (int yy = y; yy > 0; yy--) {
        for (int x = 0; x < TETRIS_W; x++) {
          tetrisBoard[yy][x] = tetrisBoard[yy - 1][x];
        }
      }

      for (int x = 0; x < TETRIS_W; x++)
        tetrisBoard[0][x] = 0;

      y++;
    }
  }
}

void lockTetPiece() {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (tetrisCell(tetType, tetRotation, x, y)) {
        int bx = tetX + x;
        int by = tetY + y;

        if (bx >= 0 && bx < TETRIS_W &&
            by >= 0 && by < TETRIS_H) {
          tetrisBoard[by][bx] = 1;
        }
      }
    }
  }

  clearTetLines();
  newTetPiece();
}

void resetTetris() {
  memset(tetrisBoard, 0, sizeof(tetrisBoard));
  tetScore = 0;
  tetGameOver = false;
  newTetPiece();
}

void updateTetris() {
  if (tetGameOver) {
    if (okPressed) resetTetris();
    return;
  }

  if (leftPressed && canPlace(tetX - 1, tetY, tetRotation))
    tetX--;

  if (rightPressed && canPlace(tetX + 1, tetY, tetRotation))
    tetX++;

  if (okPressed) {
    int nextRot = (tetRotation + 1) % 4;

    if (canPlace(tetX, tetY, nextRot))
      tetRotation = nextRot;
  }

  if (canPlace(tetX, tetY + 1, tetRotation)) {
    tetY++;
  } else {
    lockTetPiece();
  }
}

void drawTetris() {
  display.clearDisplay();

  for (int y = 0; y < TETRIS_H; y++) {
    for (int x = 0; x < TETRIS_W; x++) {
      if (tetrisBoard[y][x]) {
        display.fillRect(x * 6, y * 4, 5, 3, SSD1306_WHITE);
      }
    }
  }

  if (!tetGameOver) {
    for (int y = 0; y < 4; y++) {
      for (int x = 0; x < 4; x++) {
        if (tetrisCell(tetType, tetRotation, x, y)) {
          display.fillRect(
            (tetX + x) * 6,
            (tetY + y) * 4,
            5,
            3,
            SSD1306_WHITE
          );
        }
      }
    }
  }

  display.setCursor(70, 5);
  display.print("LINES");
  display.setCursor(75, 18);
  display.print(tetScore);

  if (tetGameOver) {
    display.setCursor(65, 40);
    display.print("GAME");
    display.setCursor(65, 50);
    display.print("OVER");
  }

  display.display();
}

// =====================================================
// SPACE SHOOTER
// =====================================================

int shipX = 60;
int bulletX = -1;
int bulletY = -1;

int enemyShipX = 30;
int enemyShipY = 5;

int shooterScore = 0;

void resetShooter() {
  shipX = 60;
  bulletX = -1;
  bulletY = -1;
  enemyShipX = random(10, 110);
  enemyShipY = 5;
  shooterScore = 0;
}

void updateShooter() {
  if (leftPressed) shipX -= 5;
  if (rightPressed) shipX += 5;

  shipX = constrain(shipX, 4, 124);

  if (okPressed && bulletY < 0) {
    bulletX = shipX;
    bulletY = 50;
  }

  if (bulletY >= 0) {
    bulletY -= 5;

    if (bulletY < enemyShipY + 8 &&
        abs(bulletX - enemyShipX) < 8) {
      shooterScore++;
      bulletY = -1;
      enemyShipX = random(10, 110);
      enemyShipY = 5;
    }

    if (bulletY < 0) bulletY = -1;
  }

  enemyShipY++;

  if (enemyShipY > 64) {
    enemyShipY = 5;
    enemyShipX = random(10, 110);
  }
}

void drawShooter() {
  display.clearDisplay();

  display.fillTriangle(
    shipX, 48,
    shipX - 6, 60,
    shipX + 6, 60,
    SSD1306_WHITE
  );

  display.fillRect(enemyShipX - 5, enemyShipY, 10, 7, SSD1306_WHITE);

  if (bulletY >= 0)
    display.drawFastVLine(bulletX, bulletY, 5, SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print("SCORE ");
  display.print(shooterScore);

  display.display();
}

// =====================================================
// ROCKET BATTLE
// =====================================================

bool rocketGameOver = false;
bool rocketWon = false;

void resetRocket() {
  myHealth = 5;
  enemyHealth = 5;

  myX = 60;
  enemyX = 60;

  myFireSequence = 0;
  enemyFireSequence = 0;

  incomingBulletX = -1;
  incomingBulletY = -1;

  rocketGameOver = false;
}

void updateRocket() {
  processNetwork();

  if (!paired) {
    if (digitalRead(HALL_PIN) == LOW) {
      pairingRequested = true;
    }

    if (pairingRequested &&
        millis() - lastPairAttempt > 700) {
      sendHello();
      lastPairAttempt = millis();
    }

    return;
  }

  if (rocketGameOver) {
    if (okPressed) resetRocket();
    return;
  }

  if (leftPressed) myX -= 5;
  if (rightPressed) myX += 5;

  myX = constrain(myX, 8, 120);

  if (okPressed) {
    myFireSequence++;
  }

  if (incomingBulletY >= 0) {
    incomingBulletY += 3;

    if (incomingBulletY >= 48) {
      if (abs(incomingBulletX - myX) < 10) {
        myHealth--;
      }

      incomingBulletY = -1;
    }
  }

  if (myHealth <= 0) {
    myHealth = 0;
    rocketGameOver = true;
    rocketWon = false;
  }

  if (enemyHealth <= 0) {
    rocketGameOver = true;
    rocketWon = true;
  }

  if (millis() - lastNetworkSend > 80) {
    sendGameState();
    lastNetworkSend = millis();
  }
}

void drawRocket() {
  display.clearDisplay();

  if (!paired) {
    display.setCursor(5, 5);
    display.print("ROCKET BATTLE");

    display.setCursor(5, 25);
    display.print("Touch consoles");

    display.setCursor(5, 38);
    display.print("with magnets");

    display.setCursor(5, 52);
    display.print("Searching...");

    display.display();
    return;
  }

  display.setCursor(0, 0);
  display.print("YOU:");
  display.print(myHealth);

  display.setCursor(75, 0);
  display.print("ENEMY:");
  display.print(enemyHealth);

  // Enemy rocket
  display.fillTriangle(
    enemyX, 13,
    enemyX - 6, 23,
    enemyX + 6, 23,
    SSD1306_WHITE
  );

  // Player rocket
  display.fillTriangle(
    myX, 48,
    myX - 7, 60,
    myX + 7, 60,
    SSD1306_WHITE
  );

  // Incoming laser
  if (incomingBulletY >= 0) {
    display.drawFastVLine(
      incomingBulletX,
      incomingBulletY,
      6,
      SSD1306_WHITE
    );
  }

  if (rocketGameOver) {
    display.fillRect(15, 25, 98, 20, SSD1306_BLACK);
    display.drawRect(15, 25, 98, 20, SSD1306_WHITE);

    display.setCursor(24, 32);
    display.print(rocketWon ? "YOU WIN!" : "YOU LOSE");

    display.setCursor(18, 52);
    display.print("OK to restart");
  }

  display.display();
}

// =====================================================
// CLOCK
// =====================================================

bool clockAvailable = false;

void setupClock() {
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");

    struct tm timeInfo;

    if (getLocalTime(&timeInfo, 5000)) {
      clockAvailable = true;
    }
  }
}

void drawClock() {
  display.clearDisplay();

  struct tm timeInfo;

  if (getLocalTime(&timeInfo, 100)) {
    display.setTextSize(2);
    display.setCursor(10, 15);

    display.printf(
      "%02d:%02d:%02d",
      timeInfo.tm_hour,
      timeInfo.tm_min,
      timeInfo.tm_sec
    );

    display.setTextSize(1);
    display.setCursor(20, 45);

    display.printf(
      "%02d/%02d/%04d",
      timeInfo.tm_mday,
      timeInfo.tm_mon + 1,
      timeInfo.tm_year + 1900
    );
  } else {
    display.setCursor(10, 25);
    display.print("No internet time");
  }

  display.display();
}

// =====================================================
// POMODORO
// =====================================================

int pomodoroMinutes = 25;
unsigned long pomoStart = 0;
unsigned long pomoDuration = 25UL * 60UL * 1000UL;

bool pomoRunning = false;
bool pomoFinished = false;

void startPomodoro() {
  pomoStart = millis();
  pomoDuration = (unsigned long)pomodoroMinutes * 60000UL;
  pomoRunning = true;
  pomoFinished = false;
}

void updatePomodoro() {
  if (leftPressed && !pomoRunning) {
    pomodoroMinutes = max(1, pomodoroMinutes - 1);
  }

  if (rightPressed && !pomoRunning) {
    pomodoroMinutes = min(120, pomodoroMinutes + 1);
  }

  if (okPressed) {
    if (!pomoRunning) {
      startPomodoro();
    } else {
      pomoRunning = false;
    }
  }

  if (pomoRunning && millis() - pomoStart >= pomoDuration) {
    pomoRunning = false;
    pomoFinished = true;
  }
}

void drawPomodoro() {
  display.clearDisplay();

  display.setCursor(15, 5);
  display.print("POMODORO");

  unsigned long remaining = pomoDuration;

  if (pomoRunning) {
    unsigned long elapsed = millis() - pomoStart;
    remaining = elapsed >= pomoDuration ? 0 : pomoDuration - elapsed;
  } else if (!pomoFinished) {
    remaining = (unsigned long)pomodoroMinutes * 60000UL;
  } else {
    remaining = 0;
  }

  int mins = remaining / 60000UL;
  int secs = (remaining / 1000UL) % 60;

  display.setTextSize(2);
  display.setCursor(25, 23);
  display.printf("%02d:%02d", mins, secs);

  display.setTextSize(1);
  display.setCursor(20, 52);

  if (pomoFinished) display.print("TIME COMPLETE");
  else if (pomoRunning) display.print("Running - OK pause");
  else display.print("L/R set minutes OK start");

  display.display();
}

// =====================================================
// STOPWATCH
// =====================================================

unsigned long stopwatchStart = 0;
unsigned long stopwatchElapsed = 0;
bool stopwatchRunning = false;

void updateStopwatch() {
  if (okPressed) {
    if (!stopwatchRunning) {
      stopwatchStart = millis();
      stopwatchRunning = true;
    } else {
      stopwatchElapsed += millis() - stopwatchStart;
      stopwatchRunning = false;
    }
  }

  if (leftPressed) {
    stopwatchElapsed = 0;
    stopwatchRunning = false;
  }
}

void drawStopwatch() {
  unsigned long elapsed = stopwatchElapsed;

  if (stopwatchRunning)
    elapsed += millis() - stopwatchStart;

  unsigned long seconds = elapsed / 1000;
  unsigned long minutes = seconds / 60;

  display.clearDisplay();

  display.setCursor(20, 5);
  display.print("STOPWATCH");

  display.setTextSize(2);
  display.setCursor(15, 25);

  display.printf(
    "%02lu:%02lu",
    minutes,
    seconds % 60
  );

  display.setTextSize(1);
  display.setCursor(10, 53);
  display.print("OK start/stop L reset");

  display.display();
}

// =====================================================
// ALARM
// =====================================================

int alarmHour = 7;
int alarmMinute = 0;

bool alarmEnabled = false;
bool alarmRinging = false;

int lastAlarmDay = -1;

void checkAlarm() {
  if (!alarmEnabled) return;

  struct tm timeInfo;

  if (!getLocalTime(&timeInfo, 10)) return;

  if (timeInfo.tm_hour == alarmHour &&
      timeInfo.tm_min == alarmMinute &&
      timeInfo.tm_sec == 0 &&
      lastAlarmDay != timeInfo.tm_yday) {

    alarmRinging = true;
    lastAlarmDay = timeInfo.tm_yday;
  }
}

void updateAlarm() {
  if (alarmRinging) {
    if (okPressed) alarmRinging = false;
    return;
  }

  if (leftPressed) alarmHour = (alarmHour + 23) % 24;

  if (rightPressed) alarmMinute = (alarmMinute + 1) % 60;

  if (okPressed) alarmEnabled = !alarmEnabled;
}

void drawAlarm() {
  display.clearDisplay();

  display.setCursor(25, 5);
  display.print("ALARM SETUP");

  display.setTextSize(2);
  display.setCursor(25, 24);

  display.printf("%02d:%02d", alarmHour, alarmMinute);

  display.setTextSize(1);
  display.setCursor(15, 52);

  display.print(alarmEnabled ? "ALARM ON" : "ALARM OFF");

  display.display();
}

// =====================================================
// SETTINGS
// =====================================================

int screenBrightness = 255;

void updateSettings() {
  if (leftPressed) screenBrightness = max(10, screenBrightness - 25);
  if (rightPressed) screenBrightness = min(255, screenBrightness + 25);

  display.ssd1306_command(SSD1306_SETCONTRAST);
  display.ssd1306_command(screenBrightness);
}

void drawSettings() {
  display.clearDisplay();

  display.setCursor(25, 5);
  display.print("SETTINGS");

  display.setCursor(15, 25);
  display.print("Brightness:");

  display.setCursor(90, 25);
  display.print(screenBrightness);

  display.setCursor(5, 52);
  display.print("L/R adjust OK back");

  display.display();
}

// =====================================================
// MENU DISPLAY
// =====================================================

void drawMenu() {
  display.clearDisplay();

  display.setTextSize(1);

  display.setCursor(25, 0);
  display.print("MINI CONSOLE");

  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  int start = menuIndex - 2;

  if (start < 0) start = 0;
  if (start > MENU_COUNT - 5) start = MENU_COUNT - 5;

  for (int i = 0; i < 5; i++) {
    int index = start + i;

    display.setCursor(8, 15 + i * 10);

    if (index == menuIndex) {
      display.print("> ");
    } else {
      display.print("  ");
    }

    display.print(menuItems[index]);
  }

  display.display();
}

// =====================================================
// APP CONTROL
// =====================================================

void enterApp(int index) {
  switch (index) {
    case 0:
      resetPong();
      app = PONG;
      break;

    case 1:
      resetTetris();
      app = TETRIS;
      break;

    case 2:
      resetSnake();
      app = SNAKE;
      break;

    case 3:
      resetShooter();
      app = SHOOTER;
      break;

    case 4:
      resetRocket();
      pairingRequested = false;
      app = ROCKET;
      break;

    case 5:
      app = CLOCK_APP;
      break;

    case 6:
      pomoRunning = false;
      pomoFinished = false;
      app = POMODORO;
      break;

    case 7:
      app = STOPWATCH;
      break;

    case 8:
      app = ALARM_APP;
      break;

    case 9:
      app = SETTINGS;
      break;
  }
}

void returnToMenu() {
  app = MENU;
}

void drawBackHint() {
  display.setCursor(0, 56);
  display.print("Hold OK to menu");
}

void handleBackButton() {
  static unsigned long okHeldSince = 0;

  if (digitalRead(BTN_OK) == LOW) {
    if (okHeldSince == 0) okHeldSince = millis();

    if (millis() - okHeldSince > 900) {
      returnToMenu();
      okHeldSince = 0;
    }
  } else {
    okHeldSince = 0;
  }
}

// =====================================================
// SETUP
// =====================================================

void setup() {
  Serial.begin(115200);

  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);

  pinMode(HALL_PIN, INPUT_PULLUP);

  SPI.begin(
    OLED_SCLK,
    -1,
    OLED_MOSI,
    OLED_CS
  );

  if (!display.begin(SSD1306_SWITCHCAPVCC)) {
    while (true) delay(100);
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(10, 20);
  display.print("MINI CONSOLE");
  display.setCursor(10, 35);
  display.print("Starting...");
  display.display();

  randomSeed(esp_random());

  startNetworking();
  setupClock();

  delay(1000);
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {
  readButtons();

  processNetwork();
  checkAlarm();

  // Alarm notification takes priority over normal display.
  if (alarmRinging) {
    display.clearDisplay();

    display.setTextSize(2);
    display.setCursor(15, 15);
    display.print("ALARM!");

    display.setTextSize(1);
    display.setCursor(15, 45);
    display.print("Press OK to stop");

    display.display();

    if (okPressed) alarmRinging = false;

    delay(40);
    return;
  }

  if (app == MENU) {
    if (leftPressed) {
      menuIndex--;
      if (menuIndex < 0) menuIndex = MENU_COUNT - 1;
    }

    if (rightPressed) {
      menuIndex++;
      if (menuIndex >= MENU_COUNT) menuIndex = 0;
    }

    if (okPressed) {
      enterApp(menuIndex);
    }

    drawMenu();
    delay(40);
    return;
  }

  handleBackButton();

  if (app == MENU) return;

  if (millis() - lastGameUpdate < gameDelay) {
    delay(5);
    return;
  }

  lastGameUpdate = millis();

  switch (app) {

    case PONG:
      updatePong();
      drawPong();
      break;

    case TETRIS:
      updateTetris();
      drawTetris();
      break;

    case SNAKE:
      updateSnake();
      drawSnake();
      break;

    case SHOOTER:
      updateShooter();
      drawShooter();
      break;

    case ROCKET:
      updateRocket();
      drawRocket();
      break;

    case CLOCK_APP:
      drawClock();
      break;

    case POMODORO:
      updatePomodoro();
      drawPomodoro();
      break;

    case STOPWATCH:
      updateStopwatch();
      drawStopwatch();
      break;

    case ALARM_APP:
      updateAlarm();
      drawAlarm();
      break;

    case SETTINGS:
      updateSettings();
      drawSettings();
      break;

    default:
      app = MENU;
      break;
  }

  delay(5);
}
