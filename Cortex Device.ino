#include <LiquidCrystal.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <string.h>

// LCD pins: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(7, 8, 9, 10, 11, 12);

// Hardware pins
const uint8_t TRIG_PIN = 2;
const uint8_t ECHO_PIN = 3;
const uint8_t BUTTON_PIN = 4;
const uint8_t JOY_X = A0;
const uint8_t JOY_Y = A1;

const char menu_0[] PROGMEM = "Distance";
const char menu_1[] PROGMEM = "Wi-Fi scan";
const char menu_2[] PROGMEM = "Temperature";
const char menu_3[] PROGMEM = "Sounds";
const char menu_4[] PROGMEM = "Light meter";
const char menu_5[] PROGMEM = "Servo";
const char menu_6[] PROGMEM = "Game";

const char* const MENU_ITEMS[] PROGMEM = {
  menu_0, menu_1, menu_2, menu_3, menu_4, menu_5, menu_6
};
const uint8_t MENU_COUNT = 7;

// Persistent UI/input state (always needed)
uint8_t selected = 0;
bool inMenu = true;
bool lastRawButton = HIGH;
bool buttonState = HIGH;
unsigned long rawChangedAt = 0;
unsigned long buttonDownAt = 0;

const unsigned long BUTTON_HOLD_TO_EXIT = 1000;

// -------------------- Dynamic App States --------------------

struct MenuState {
  bool nameVisible = true;
  int8_t heldDirection = 0;
  unsigned long nextMoveAt = 0;
  unsigned long lastBlink = 0;
};

struct DistanceState {
  uint16_t readings[5];
  uint8_t sampleCount = 0;
  unsigned long lastSample = 0;
};

// Game map can grow to 19 by 13.
// Keeping the maximum product below 256 lets the pathfinding queue store each map cell in one byte.
const int MAX_MAP_W = 19;
const int MAX_MAP_H = 13;
const int GAME_COLS = 12;
const float FOV = 60.0;
const float VIEW_DISTANCE = 8.0;
const int MAX_ENEMIES = 8;

const unsigned long FIRST_SPAWN_DELAY = 5000;
const unsigned long ENEMY_UPDATE_DELAY = 250;
const unsigned long DAMAGE_DELAY = 800;
const unsigned long FIRE_DELAY = 200;
const unsigned long FRAME_INTERVAL = 75;

struct Enemy {
  float x;
  float y;
  int8_t health;
  bool active;
};

struct GameState {
  // One bit per map cell instead of one byte + NUL terminator; saves 229 bytes of SRAM.
  uint8_t gameMap[(MAX_MAP_W * MAX_MAP_H + 7) / 8];
  uint8_t mapW = 11;
  uint8_t mapH = 9;

  uint8_t navigation[MAX_MAP_H][MAX_MAP_W];

  float playerX = 1.5;
  float playerY = 1.5;
  float playerDirection = 0.0;

  Enemy enemies[MAX_ENEMIES];

  uint8_t currentRound = 1;
  uint8_t enemyCount = 0;
  uint8_t killsThisRound = 0;
  int8_t gameHealth = 100;

  bool enemiesSpawned = false;
  bool roundWon = false;
  bool gameFinished = false;
  bool playerDead = false;
  bool endScreenVisible = false;
  uint8_t lastWeaponState = 255;

  unsigned long roundStartAt = 0;
  unsigned long lastEnemyUpdate = 0;
  unsigned long lastDamageAt = 0;
  unsigned long lastFireAt = 0;
  unsigned long weaponRaisedUntil = 0;
  unsigned long winMessageAt = 0;
  unsigned long lastFrameAt = 0;
};

MenuState* menu = nullptr;
DistanceState* dist = nullptr;
GameState* game = nullptr;

void unloadAllApps() {
  if (menu) { delete menu; menu = nullptr; }
  if (dist) { delete dist; dist = nullptr; }
  if (game) { delete game; game = nullptr; }
}

// -------------------- General helpers --------------------

float degreesToRadians(float degrees) {
  return degrees * PI / 180.0;
}

void printLine(int row, const char* text) {
  lcd.setCursor(0, row);
  int length = lcd.print(text);
  while (length++ < 16) lcd.print(' ');
}

void printLine_P(int row, const char* progmemStr) {
  char buf[17];
  strncpy_P(buf, progmemStr, 16);
  buf[16] = '\0';
  printLine(row, buf);
}

void drawMenuName() {
  lcd.setCursor(2, 0);
  int length = 0;
  if (menu && menu->nameVisible) {
    char buf[15];
    const char* ptr = (const char*)pgm_read_ptr(&MENU_ITEMS[selected]);
    strncpy_P(buf, ptr, 14);
    buf[14] = '\0';
    length = lcd.print(buf);
  }
  while (length++ < 14) lcd.print(' ');
}

void showMenu() {
  if (!menu) {
    unloadAllApps();
    menu = new MenuState();
    if (!menu) return;
  }
  inMenu = true;
  menu->nameVisible = true;
  menu->lastBlink = millis();
  buttonDownAt = 0;

  printLine_P(0, PSTR(">"));
  drawMenuName();

  if (selected == 0 || selected == 6) {
    printLine_P(1, PSTR("Push to open"));
  } else {
    printLine_P(1, PSTR("Coming soon"));
  }
}

bool buttonPressed() {
  bool raw = digitalRead(BUTTON_PIN);

  if (raw != lastRawButton) {
    lastRawButton = raw;
    rawChangedAt = millis();
  }

  if (millis() - rawChangedAt > 25 && raw != buttonState) {
    buttonState = raw;
    return buttonState == LOW;
  }

  return false;
}

// -------------------- Menu controls --------------------

int menuJoystickStep() {
  if (!menu) return 0;
  unsigned long now = millis();
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);
  int8_t direction = 0;

  if (y < 250 || x > 750) direction = 1;
  else if (y > 750 || x < 250) direction = -1;

  if (direction == 0) {
    menu->heldDirection = 0;
  } else if (direction != menu->heldDirection) {
    menu->heldDirection = direction;
    menu->nextMoveAt = now + 400;
    return direction;
  } else if ((long)(now - menu->nextMoveAt) >= 0) {
    menu->nextMoveAt = now + 250;
    return direction;
  }

  return 0;
}

void updateMenu() {
  if (!menu) return;
  int next = (int)selected + menuJoystickStep();

  if (next >= 0 && next < MENU_COUNT && next != selected) {
    selected = (uint8_t)next;
    showMenu();
  }

  if (millis() - menu->lastBlink >= 500) {
    menu->lastBlink = millis();
    menu->nameVisible = !menu->nameVisible;
    drawMenuName();
  }
}

// -------------------- Distance sensor --------------------

void updateDistance() {
  if (!dist) return;
  if (millis() - dist->lastSample < 200) return;
  dist->lastSample = millis();

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  uint16_t value = (uint16_t)pulseIn(ECHO_PIN, HIGH, 30000);

  uint8_t i = dist->sampleCount;
  while (i > 0 && dist->readings[i - 1] > value) {
    dist->readings[i] = dist->readings[i - 1];
    i--;
  }
  dist->readings[i] = value;
  dist->sampleCount++;

  if (dist->sampleCount >= 5) {
    char text[17];

    if (dist->readings[2] == 0) {
      printLine_P(1, PSTR("No echo"));
    } else {
      snprintf_P(text, sizeof(text), PSTR("%u cm"), dist->readings[2] / 58);
      printLine(1, text);
    }

    dist->sampleCount = 0;
  }
}

// -------------------- Map and rounds --------------------

bool isWall(int x, int y) {
  if (!game) return true;
  int index = y * game->mapW + x;
  return (game->gameMap[index >> 3] & (1 << (index & 7))) != 0;
}

void setWall(int x, int y, bool wall) {
  if (!game) return;
  int index = y * game->mapW + x;
  uint8_t mask = (uint8_t)(1 << (index & 7));
  if (wall) game->gameMap[index >> 3] |= mask;
  else game->gameMap[index >> 3] &= (uint8_t)~mask;
}

void buildMap(int roundNumber) {
  // Map grows from 10x9 to 19x13 across the ten rounds.
  game->mapW = 9 + roundNumber;
  game->mapH = 8 + (roundNumber + 1) / 2;

  if (game->mapW > MAX_MAP_W) game->mapW = MAX_MAP_W;
  if (game->mapH > MAX_MAP_H) game->mapH = MAX_MAP_H;

  for (int y = 0; y < game->mapH; y++) {
    for (int x = 0; x < game->mapW; x++) {
      if (x == 0 || y == 0 || x == game->mapW - 1 || y == game->mapH - 1) {
        setWall(x, y, true);
      } else {
        setWall(x, y, false);
      }
    }
  }

  // Fixed, round-dependent obstacles. They do not change during a round.
  for (int x = 4; x < game->mapW - 2; x += 3) {
    for (int y = 2; y < game->mapH - 1; y++) {
      if ((x + y + roundNumber) % 4 != 0) {
        setWall(x, y, true);
      }
    }
  }

  // Keep the player's starting area open.
  for (int y = 1; y <= 2 && y < game->mapH - 1; y++) {
    for (int x = 1; x <= 3 && x < game->mapW - 1; x++) {
      setWall(x, y, false);
    }
  }
}

void spawnEnemies() {
  // These positions are across the map, away from the player's starting view.
  const int candidateX[MAX_ENEMIES] = {
    game->mapW - 2, game->mapW - 2, game->mapW - 4, game->mapW / 2,
    game->mapW / 2 + 2, game->mapW - 2, game->mapW / 2, game->mapW - 4
  };

  const int candidateY[MAX_ENEMIES] = {
    game->mapH - 2, game->mapH - 3, game->mapH - 2, game->mapH - 2,
    game->mapH - 3, game->mapH / 2 + 1, game->mapH / 2 + 1, game->mapH / 2 + 1
  };

  game->enemyCount = 2 + game->currentRound / 2;
  if (game->enemyCount > MAX_ENEMIES) game->enemyCount = MAX_ENEMIES;

  // Later-round game->enemies need more hits.
  int enemyHealth = 1 + (game->currentRound - 1) / 3;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    game->enemies[i].active = false;
    game->enemies[i].health = enemyHealth;
  }

  for (int i = 0; i < game->enemyCount; i++) {
    int x = candidateX[i];
    int y = candidateY[i];

    if (x < 2) x = 2;
    if (x >= game->mapW - 1) x = game->mapW - 2;
    if (y < 2) y = 2;
    if (y >= game->mapH - 1) y = game->mapH - 2;

    // Ensure the spawn cell is open.
    setWall(x, y, false);

    game->enemies[i].x = x + 0.5;
    game->enemies[i].y = y + 0.5;
    game->enemies[i].health = enemyHealth;
    game->enemies[i].active = true;
  }

  game->enemiesSpawned = true;
}

void beginRound(int roundNumber, bool delayFirstSpawn) {
  game->currentRound = roundNumber;
  game->killsThisRound = 0;
  game->roundWon = false;
  game->gameFinished = false;
  game->playerDead = false;
  game->endScreenVisible = false;

  buildMap(game->currentRound);

  game->playerX = 1.5;
  game->playerY = 1.5;
  game->playerDirection = 0.0;

  game->roundStartAt = millis();
  game->lastEnemyUpdate = millis();
  game->lastDamageAt = millis();
  game->lastFireAt = 0;
  game->weaponRaisedUntil = 0;
  game->lastFrameAt = 0;
  game->lastWeaponState = 255;
  buttonDownAt = 0;

  if (delayFirstSpawn) {
    game->enemiesSpawned = false;
    for (int i = 0; i < MAX_ENEMIES; i++) {
      game->enemies[i].active = false;
    }
  } else {
    spawnEnemies();
  }
}

void startGame() {
  game->gameHealth = 100;
  beginRound(1, true);
}

// -------------------- Player and enemy movement --------------------

float castRay(float angle) {
  float rayX = game->playerX;
  float rayY = game->playerY;
  float rayDX = cos(angle);
  float rayDY = sin(angle);

  for (float distance = 0; distance < VIEW_DISTANCE; distance += 0.1) {
    rayX += rayDX * 0.1;
    rayY += rayDY * 0.1;

    if (rayX < 0 || rayX >= game->mapW || rayY < 0 || rayY >= game->mapH) {
      return VIEW_DISTANCE;
    }

    if (isWall((int)rayX, (int)rayY)) {
      return distance;
    }
  }

  return VIEW_DISTANCE;
}

bool canStandAt(float x, float y) {
  const float pad = 0.2;
  if (x - pad < 0 || x + pad >= game->mapW ||
      y - pad < 0 || y + pad >= game->mapH) {
    return false;
  }
  return !isWall((int)(x - pad), (int)(y - pad)) &&
         !isWall((int)(x + pad), (int)(y - pad)) &&
         !isWall((int)(x - pad), (int)(y + pad)) &&
         !isWall((int)(x + pad), (int)(y + pad));
}

void movePlayer() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);

  // Joystick Y turns.
  if (y < 350) game->playerDirection += 2.5;
  if (y > 650) game->playerDirection -= 2.5;

  if (game->playerDirection >= 360) game->playerDirection -= 360;
  if (game->playerDirection < 0) game->playerDirection += 360;

  // Joystick X walks forward and backward.
  float amount = 0;
  if (x < 350) amount = 0.10;
  if (x > 650) amount = -0.10;

  if (amount != 0) {
    float rad = degreesToRadians(game->playerDirection);
    float nextX = game->playerX + amount * cos(rad);
    float nextY = game->playerY + amount * sin(rad);

    // Check X and Y separately so the player slides smoothly along walls.
    if (canStandAt(nextX, game->playerY)) {
      game->playerX = nextX;
    }
    if (canStandAt(game->playerX, nextY)) {
      game->playerY = nextY;
    }
  }
}

// Build a distance field from the player's tile.
// Every open tile learns its shortest route to the player.
void buildNavigationMap() {
  int head = 0;
  int tail = 0;

  for (int y = 0; y < game->mapH; y++) {
    for (int x = 0; x < game->mapW; x++) {
      game->navigation[y][x] = 255;
    }
  }

  int playerTileX = (int)game->playerX;
  int playerTileY = (int)game->playerY;

  if (playerTileX < 1 || playerTileX >= game->mapW - 1 ||
      playerTileY < 1 || playerTileY >= game->mapH - 1) {
    return;
  }

  // Allocate the BFS queue only for the duration of pathfinding.
  uint8_t* navigationQueue = (uint8_t*)malloc((size_t)game->mapW * (size_t)game->mapH);
  if (!navigationQueue) return;

  game->navigation[playerTileY][playerTileX] = 0;
  navigationQueue[tail] = (uint8_t)(playerTileY * game->mapW + playerTileX);
  tail++;

  const int8_t stepX[4] = {1, -1, 0, 0};
  const int8_t stepY[4] = {0, 0, 1, -1};

  while (head < tail) {
    uint8_t cell = navigationQueue[head];
    head++;
    int x = cell % game->mapW;
    int y = cell / game->mapW;

    for (int direction = 0; direction < 4; direction++) {
      int nx = x + stepX[direction];
      int ny = y + stepY[direction];

      if (nx < 1 || nx >= game->mapW - 1 ||
          ny < 1 || ny >= game->mapH - 1) {
        continue;
      }

      if (isWall(nx, ny) || game->navigation[ny][nx] != 255) {
        continue;
      }

      game->navigation[ny][nx] = game->navigation[y][x] + 1;
      navigationQueue[tail] = (uint8_t)(ny * game->mapW + nx);
      tail++;
    }
  }

  free(navigationQueue);
}

bool hitsOtherEnemy(int enemyIndex, float x, float y, float minSep) {
  float minSepSq = minSep * minSep;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (i == enemyIndex || !game->enemies[i].active) continue;
    float dx = x - game->enemies[i].x;
    float dy = y - game->enemies[i].y;
    if (dx * dx + dy * dy < minSepSq) {
      return true;
    }
  }
  return false;
}

void moveEnemyTowardPlayer(Enemy& enemy, int enemyIndex) {
  int tileX = (int)enemy.x;
  int tileY = (int)enemy.y;

  if (tileX < 1 || tileX >= game->mapW - 1 ||
      tileY < 1 || tileY >= game->mapH - 1) {
    return;
  }

  int bestX = tileX;
  int bestY = tileY;
  int bestDistance = game->navigation[tileY][tileX];

  const int8_t stepX[4] = {1, -1, 0, 0};
  const int8_t stepY[4] = {0, 0, 1, -1};

  // Pick the neighboring open tile with the shortest route to the player.
  for (int direction = 0; direction < 4; direction++) {
    int nx = tileX + stepX[direction];
    int ny = tileY + stepY[direction];

    if (nx < 1 || nx >= game->mapW - 1 ||
        ny < 1 || ny >= game->mapH - 1) {
      continue;
    }

    if (isWall(nx, ny) || game->navigation[ny][nx] == 255) {
      continue;
    }

    if (bestDistance == 255 || game->navigation[ny][nx] < bestDistance) {
      bestDistance = game->navigation[ny][nx];
      bestX = nx;
      bestY = ny;
    }
  }

  if (bestX == tileX && bestY == tileY) return;

  float targetX = bestX + 0.5;
  float targetY = bestY + 0.5;
  float dx = targetX - enemy.x;
  float dy = targetY - enemy.y;
  float distance = sqrt(dx * dx + dy * dy);

  if (distance < 0.01) return;

  float speed = 0.025 + game->currentRound * 0.002;
  if (speed > 0.045) speed = 0.045;

  float moveX = (dx / distance) * speed;
  float moveY = (dy / distance) * speed;

  const float MIN_ENEMY_SEP = 0.65;

  float nextX = enemy.x + moveX;
  if (nextX > 0 && nextX < game->mapW &&
      !isWall((int)nextX, (int)enemy.y) &&
      !hitsOtherEnemy(enemyIndex, nextX, enemy.y, MIN_ENEMY_SEP)) {
    enemy.x = nextX;
  }

  float nextY = enemy.y + moveY;
  if (nextY > 0 && nextY < game->mapH &&
      !isWall((int)enemy.x, (int)nextY) &&
      !hitsOtherEnemy(enemyIndex, enemy.x, nextY, MIN_ENEMY_SEP)) {
    enemy.y = nextY;
  }
}

bool enemyCanReachPlayer(float enemyAngle, float enemyDistance) {
  float wallDistance = castRay(degreesToRadians(enemyAngle));
  return enemyDistance < wallDistance + 0.25;
}

void updateEnemies() {
  if (!game->enemiesSpawned) {
    if (millis() - game->roundStartAt >= FIRST_SPAWN_DELAY) {
      spawnEnemies();
    } else {
      return;
    }
  }

  if (millis() - game->lastEnemyUpdate < ENEMY_UPDATE_DELAY) return;
  game->lastEnemyUpdate = millis();

  buildNavigationMap();

  bool enemyCloseEnoughToAttack = false;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;

    float dx = game->playerX - game->enemies[i].x;
    float dy = game->playerY - game->enemies[i].y;
    float distance = sqrt(dx * dx + dy * dy);
    float angle = atan2(dy, dx) * 180.0 / PI;

    // Enemies attack only when close and not separated by a wall.
    if (distance < 0.8 && enemyCanReachPlayer(angle, distance)) {
      enemyCloseEnoughToAttack = true;
    } else {
      moveEnemyTowardPlayer(game->enemies[i], i);
    }
  }

  // Gently push apart any enemies that overlap (e.g. if squeezed in a corridor).
  const float MIN_ENEMY_SEP = 0.65;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;
    for (int j = i + 1; j < MAX_ENEMIES; j++) {
      if (!game->enemies[j].active) continue;
      float dx = game->enemies[j].x - game->enemies[i].x;
      float dy = game->enemies[j].y - game->enemies[i].y;
      float d = sqrt(dx * dx + dy * dy);
      if (d < MIN_ENEMY_SEP) {
        float push = (MIN_ENEMY_SEP - d) * 0.5;
        float nx = (d > 0.001) ? (dx / d) : 1.0;
        float ny = (d > 0.001) ? (dy / d) : 0.0;

        float ax = game->enemies[i].x - nx * push;
        float ay = game->enemies[i].y - ny * push;
        if (ax > 0 && ax < game->mapW && !isWall((int)ax, (int)game->enemies[i].y)) {
          game->enemies[i].x = ax;
        }
        if (ay > 0 && ay < game->mapH && !isWall((int)game->enemies[i].x, (int)ay)) {
          game->enemies[i].y = ay;
        }

        float bx = game->enemies[j].x + nx * push;
        float by = game->enemies[j].y + ny * push;
        if (bx > 0 && bx < game->mapW && !isWall((int)bx, (int)game->enemies[j].y)) {
          game->enemies[j].x = bx;
        }
        if (by > 0 && by < game->mapH && !isWall((int)game->enemies[j].x, (int)by)) {
          game->enemies[j].y = by;
        }
      }
    }
  }

  // No attack animation: contact simply lowers health on a timer.
  if (enemyCloseEnoughToAttack &&
      millis() - game->lastDamageAt >= DAMAGE_DELAY) {
    game->lastDamageAt = millis();

    int damage = 1 + game->currentRound / 4;
    game->gameHealth -= damage;

    if (game->gameHealth <= 0) {
      game->gameHealth = 0;
      game->playerDead = true;
    }
  }
}

void fireWeapon() {
  if (game->roundWon || game->playerDead || game->gameFinished) return;
  if (millis() - game->lastFireAt < FIRE_DELAY) return;

  game->lastFireAt = millis();
  game->weaponRaisedUntil = millis() + 180;

  const float AIM_TOLERANCE = 12.0;
  int target = -1;
  float nearestDistance = VIEW_DISTANCE;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;

    float dx = game->enemies[i].x - game->playerX;
    float dy = game->enemies[i].y - game->playerY;
    float distance = sqrt(dx * dx + dy * dy);
    float enemyAngle = atan2(dy, dx) * 180.0 / PI;
    float difference = enemyAngle - game->playerDirection;

    while (difference > 180) difference -= 360;
    while (difference < -180) difference += 360;

    if (fabs(difference) > AIM_TOLERANCE) continue;
    if (distance >= nearestDistance) continue;
    if (!enemyCanReachPlayer(enemyAngle, distance)) continue;

    target = i;
    nearestDistance = distance;
  }

  if (target >= 0) {
    game->enemies[target].health--;

    if (game->enemies[target].health <= 0) {
      game->enemies[target].active = false;
      game->killsThisRound++;

      if (game->killsThisRound >= game->enemyCount) {
        game->roundWon = true;
        game->winMessageAt = millis();
        if (game->currentRound >= 10) {
          game->gameFinished = true;
        }
      }
    }
  }

  // Add sound-device code here later if you want a firing sound.
}

// -------------------- Game graphics --------------------

// HD44780 LCD supports exactly 8 custom characters (slots 0..7):
//   0..2 = top-row partial wall heights (2, 4, 6 rows growing up from bottom)
//   3..5 = bottom-row partial wall heights (2, 4, 6 rows growing down from top)
//   6    = enemy silhouette
//   7    = weapon sprite (updated only when lowered/raised/flash changes)
// Built-in ' ' (0x20) = empty, 0xFF = full solid wall.
// Bold full-width 5x8 enemy sprite shared between slot 6 and weapon composite.
static const uint8_t ENEMY_CHAR[8] PROGMEM = {
  0x1B, 0x1F, 0x15, 0x1F, 0x1F, 0x0E, 0x1B, 0x11
};

void loadGameChars() {
  static const uint8_t CHARS[6][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F }, // 0: top wall 2
    { 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F, 0x1F, 0x1F }, // 1: top wall 4
    { 0x00, 0x00, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F }, // 2: top wall 6
    { 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 3: bottom wall 2
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00 }, // 4: bottom wall 4
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x00, 0x00 }  // 5: bottom wall 6
  };

  uint8_t buf[8];
  for (uint8_t slot = 0; slot < 6; slot++) {
    for (uint8_t r = 0; r < 8; r++) {
      buf[r] = pgm_read_byte(&CHARS[slot][r]);
    }
    lcd.createChar(slot, buf);
  }
  for (uint8_t r = 0; r < 8; r++) {
    buf[r] = pgm_read_byte(&ENEMY_CHAR[r]);
  }
  lcd.createChar(6, buf);
  game->lastWeaponState = 255;
}

void updateWeaponChar(int wallH, bool enemyBehind) {
  unsigned long now = millis();
  bool raised = now < game->weaponRaisedUntil;
  uint8_t state = 0; // lowered
  if (raised) {
    state = ((game->weaponRaisedUntil - now) > 110) ? 2 : 1; // flash or raised
  }

  // Pack animation state + enemyBehind flag + wall height into one byte.
  if (wallH < 0) wallH = 0;
  if (wallH > 8) wallH = 8;
  uint8_t key = (uint8_t)((state << 5) | (enemyBehind ? 0x10 : 0) | wallH);
  if (key == game->lastWeaponState) return;
  game->lastWeaponState = key;

  // Centered triangle weapon.
  static const uint8_t WEAPON_FRAMES[3][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F }, // 0: lowered
    { 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 }, // 1: raised
    { 0x00, 0x04, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 }  // 2: raised + flash
  };

  uint8_t buf[8];
  for (uint8_t r = 0; r < 8; r++) {
    uint8_t bg = enemyBehind ? pgm_read_byte(&ENEMY_CHAR[r]) : ((r < wallH) ? 0x1F : 0x00);
    uint8_t w = pgm_read_byte(&WEAPON_FRAMES[state][r]);
    uint8_t halo = w | (w << 1) | (w >> 1);
    buf[r] = (uint8_t)(((bg & ~halo) | w) & 0x1F);
  }
  lcd.createChar(7, buf);
}

uint8_t wallChar(int h, bool isTopRow) {
  if (h <= 0) return ' ';
  if (h >= 7) return 0xFF;
  if (h <= 2) return isTopRow ? 0 : 3;
  if (h <= 4) return isTopRow ? 1 : 4;
  return isTopRow ? 2 : 5;
}

void renderHud() {
  char buf[5];

  // Top-right 4 chars (cols 12..15): Health
  snprintf_P(buf, sizeof(buf), PSTR("H%3d"), (int)game->gameHealth);
  lcd.setCursor(12, 0);
  lcd.print(buf);

  // Bottom-right 4 chars (cols 12..15): Spawn countdown or Kills
  if (!game->enemiesSpawned) {
    int secondsLeft = 5 - (int)((millis() - game->roundStartAt) / 1000);
    if (secondsLeft < 0) secondsLeft = 0;
    snprintf_P(buf, sizeof(buf), PSTR(" %ds "), secondsLeft);
  } else {
    snprintf_P(buf, sizeof(buf), PSTR("K%3d"), (int)game->killsThisRound);
  }
  lcd.setCursor(12, 1);
  lcd.print(buf);
}

void renderGame() {
  if (game->roundWon || game->playerDead || game->gameFinished) {
    if (!game->endScreenVisible) {
      lcd.clear();
      if (game->playerDead) {
        printLine_P(0, PSTR("YOU LOSE!"));
        printLine_P(1, PSTR("Click=again"));
      } else if (game->gameFinished) {
        printLine_P(0, PSTR("GAME COMPLETE"));
        printLine_P(1, PSTR("Click=again"));
      } else {
        char line[17];
        snprintf_P(line, sizeof(line), PSTR("ROUND %u WIN!"), (unsigned)game->currentRound);
        printLine(0, line);
        printLine_P(1, PSTR("Click=next"));
      }
      game->endScreenVisible = true;
    }
    return;
  }

  if (game->lastWeaponState == 255) {
    loadGameChars();
  }

  const int WEAPON_COL = GAME_COLS / 2;
  uint8_t topRow[GAME_COLS];
  uint8_t botRow[GAME_COLS];
  float wallDist[GAME_COLS];
  int weaponWallH = 0;

  for (int col = 0; col < GAME_COLS; col++) {
    float angleOffset = (col - (GAME_COLS - 1) * 0.5) * (FOV / GAME_COLS);
    float rawDistance = castRay(degreesToRadians(game->playerDirection + angleOffset));
    wallDist[col] = rawDistance;

    int h = 0;
    if (rawDistance < VIEW_DISTANCE) {
      float distance = rawDistance * cos(degreesToRadians(angleOffset));
      if (distance < 0.05) distance = 0.05;
      h = (int)(6.0 / (distance + 0.15));
      if (h > 8) h = 8;
    }

    if (col == WEAPON_COL) {
      weaponWallH = h;
    }

    topRow[col] = wallChar(h, true);
    botRow[col] = wallChar(h, false);
  }

  bool enemyAtWeapon = false;

  if (game->enemiesSpawned) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
      if (!game->enemies[i].active) continue;

      float dx = game->enemies[i].x - game->playerX;
      float dy = game->enemies[i].y - game->playerY;
      float distance = sqrt(dx * dx + dy * dy);
      float enemyAngle = atan2(dy, dx) * 180.0 / PI;
      float relative = enemyAngle - game->playerDirection;

      while (relative > 180) relative -= 360;
      while (relative < -180) relative += 360;

      if (fabs(relative) >= FOV / 2 || distance >= VIEW_DISTANCE) {
        continue;
      }

      int col = (int)((relative + FOV / 2) * GAME_COLS / FOV);
      if (col < 0 || col >= GAME_COLS) continue;

      // Draw ONE grounded enemy sprite per column (clipped by closer walls).
      if (distance < wallDist[col] + 0.25) {
        botRow[col] = 6;
        if (col == WEAPON_COL) {
          enemyAtWeapon = true;
        }
      }
    }
  }

  updateWeaponChar(weaponWallH, enemyAtWeapon);

  // Draw centered triangle weapon (with enemy composited behind it if present).
  botRow[WEAPON_COL] = 7;

  lcd.setCursor(0, 0);
  for (int col = 0; col < GAME_COLS; col++) {
    lcd.write(topRow[col]);
  }
  lcd.setCursor(0, 1);
  for (int col = 0; col < GAME_COLS; col++) {
    lcd.write(botRow[col]);
  }

  renderHud();
}

// -------------------- Game input and flow --------------------

void updateGame(bool pressed) {
  if (!game) return;
  if (pressed) {
    if (game->gameFinished || game->playerDead) {
      startGame();
    } else if (game->roundWon) {
      if (game->currentRound < 10) {
        beginRound(game->currentRound + 1, false);
      } else {
        startGame();
      }
    } else {
      fireWeapon();
    }
  }

  unsigned long now = millis();
  if (game->lastFrameAt != 0 && now - game->lastFrameAt < FRAME_INTERVAL) {
    return;
  }
  game->lastFrameAt = now;

  if (!game->roundWon && !game->playerDead && !game->gameFinished) {
    movePlayer();
    updateEnemies();
  }

  renderGame();
}

// -------------------- Main sketch --------------------

void openItem() {
  inMenu = false;
  unloadAllApps();

  if (selected == 0) {
    dist = new DistanceState();
    if (!dist) {
      showMenu();
      return;
    }
    printLine_P(0, PSTR("Distance:"));
    printLine_P(1, PSTR("Measuring..."));
  } else if (selected == 6) {
    game = new GameState();
    if (!game) {
      showMenu();
      return;
    }
    startGame();
    printLine_P(0, PSTR("Game loading"));
    printLine_P(1, PSTR("Enemies in 5s"));
  } else {
    char buf[17];
    const char* ptr = (const char*)pgm_read_ptr(&MENU_ITEMS[selected]);
    strncpy_P(buf, ptr, 16);
    buf[16] = '\0';
    printLine(0, buf);
    printLine_P(1, PSTR("Coming soon"));
  }
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  lcd.begin(16, 2);
  showMenu();
}

void loop() {
  bool pressed = buttonPressed();

  // A short click is an app action. Holding the button leaves any app.
  if (pressed) {
    buttonDownAt = millis();
  }
  if (buttonState == HIGH) {
    buttonDownAt = 0;
  }

  if (inMenu) {
    if (pressed) {
      openItem();
    } else {
      updateMenu();
    }
    return;
  }

  if (buttonState == LOW && buttonDownAt != 0 &&
      millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
    showMenu();
    return;
  }

  if (selected == 0) {
    updateDistance();
  } else if (selected == 6) {
    updateGame(pressed);
  }
}
