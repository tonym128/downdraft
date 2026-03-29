#include <Arduboy2.h>
#include <ArduboyTones.h>
#include <EEPROM.h>
#include "image.h"

Arduboy2 arduboy;
ArduboyTones sound(arduboy.audio.enabled);

// ==========================================
// GLOBAL VARIABLES & STRUCTS
// ==========================================

enum GameState { STATE_MENU, STATE_GAME, STATE_SCORES, STATE_SETTINGS, STATE_HELP, STATE_GAMEOVER, STATE_VICTORY, STATE_INTRO, STATE_LANDING };
GameState gameState = STATE_MENU;

int8_t menuSelection = 0;     
int8_t settingsSelection = 0; 
int8_t helpPage = 0; 
uint8_t gameOverTimer = 0;
uint8_t victoryTimer = 0;
uint8_t introTimer = 0;
uint8_t landingTimer = 0;
bool musicOn = true;
bool soundOn = true;
bool showResetMessage = false;

#define NUM_SCORES 5
uint16_t highScores[NUM_SCORES]; 
#define EEPROM_START EEPROM_STORAGE_SPACE_START 
#define EEPROM_MUSIC (EEPROM_START + 10) 
#define EEPROM_SOUND (EEPROM_START + 11) 

uint16_t currentScore = 0;
float levelProgress = 0;
uint8_t currentPhase = 1;
float scrollSpeed = 0.5;

// --- AUDIO & MUSIC VARIABLES ---
uint8_t musicIndex = 0;
// 16-step "Fluffy" patterns (Notes in Hz)
const uint16_t menuNotes[] = { 131, 196, 165, 196, 131, 196, 175, 196, 147, 220, 196, 220, 147, 220, 131, 165 }; // C3, G3, E3...
const uint16_t stage1Notes[] = { 392, 330, 262, 330, 392, 330, 262, 392, 440, 349, 294, 349, 440, 349, 392, 494 }; 
const uint16_t stage2Notes[] = { 523, 392, 330, 392, 523, 392, 330, 523, 587, 440, 349, 440, 587, 440, 494, 392 }; 
const uint16_t stage3Notes[] = { 659, 523, 392, 523, 659, 523, 392, 659, 698, 587, 440, 587, 698, 587, 784, 659 }; 

// --- VISUAL EFFECTS ---
int8_t screenShake = 0;
int8_t jumpTimer = 0;
float jumpX = 0;
float jumpY = 0;

// --- PLAYER ---
struct Player {
  float x, y;
  float previousY;
  float yVelocity;
  bool isPlummeting;
  float energy;
  int maxEnergy;
  int lives;
  bool hasSlowdown;
  bool hasBarrier;
  int respawnTimer;
  bool isGrounded;
  uint8_t currentFrame;
};
Player player;

// --- PLATFORMS & ENTITIES ---
#define NUM_PLATFORMS 7
#define TYPE_SOFT 0
#define TYPE_HARD 1
#define TYPE_SMOG 2
struct Platform { float x, y; uint8_t width, type; bool active; };
Platform platforms[NUM_PLATFORMS];

#define NUM_HAZARDS 3
#define TYPE_BIRD 0
#define TYPE_PLANE 1
struct Hazard { float x, y, speed; uint8_t type; bool active; };
Hazard hazards[NUM_HAZARDS];

struct PowerUp { float x, y; uint8_t type; bool active; };
PowerUp powerUp;

#define NUM_BG_CLOUDS 6
struct BgCloud { float x, y, speed; uint8_t width; };
BgCloud bgClouds[NUM_BG_CLOUDS];

// ==========================================
// SETUP & FORWARD DECLARATIONS
// ==========================================
void loadData(); void saveScore(uint16_t newScore); void resetData();

void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  arduboy.initRandomSeed();
  arduboy.audio.begin(); // Initialize audio hardware

  for (int i = 0; i < NUM_BG_CLOUDS; i++) {
    bgClouds[i].x = random(40, 110); bgClouds[i].y = random(0, 64);
    bgClouds[i].speed = random(1, 5) / 10.0; bgClouds[i].width = random(12, 28);
  }
  loadData();
}

// ==========================================
// AUDIO SYSTEM
// ==========================================
void playSound(int effectId) {
  if (!soundOn) return;
  // 1=Jump, 2=Smash, 3=Powerup, 4=Die, 5=Bounce
  if (effectId == 1) sound.tone(800, 50); 
  else if (effectId == 2) sound.tone(150, 100); 
  else if (effectId == 3) sound.tone(1200, 150); 
  else if (effectId == 4) sound.tone(100, 500); 
  else if (effectId == 5) sound.tone(300, 150); 
}

void updateMusic() {
  if (!musicOn) return;
  
  bool isMenu = (gameState == STATE_MENU || gameState == STATE_SETTINGS || gameState == STATE_HELP || gameState == STATE_SCORES || gameState == STATE_INTRO);
  int tempo = isMenu ? 30 : 15;
  int duration = isMenu ? 200 : 100;

  // Play at tempo (30 frames for menu, 15 for game)
  if (arduboy.everyXFrames(tempo)) {
    if (!sound.playing()) {
      uint16_t freq = 0;
      if (isMenu) freq = menuNotes[musicIndex];
      else if (currentPhase == 1) freq = stage1Notes[musicIndex];
      else if (currentPhase == 2) freq = stage2Notes[musicIndex];
      else freq = stage3Notes[musicIndex];
      
      if (freq > 0) sound.tone(freq, duration);
    }
    musicIndex++;
    if (musicIndex >= 16) musicIndex = 0;
  }
}

// ==========================================
// GAMEPLAY LOGIC
// ==========================================
void initGame() {
  player.x = 60; player.y = -20; player.yVelocity = 0; player.isPlummeting = false; 
  player.energy = 2.0; player.maxEnergy = 2; player.lives = 0; player.hasSlowdown = false; player.hasBarrier = false; player.respawnTimer = 0;
  player.isGrounded = false; player.currentFrame = 6; // Falling frame
  powerUp.active = false; currentScore = 0; levelProgress = 0; currentPhase = 1; scrollSpeed = 0.5;
  musicIndex = 0; // Reset music track
  introTimer = 90; // 1.5 second intro

  for (int i = 0; i < NUM_PLATFORMS; i++) {
    if (i == 0) { platforms[i].x = 50; platforms[i].y = 80; platforms[i].width = 28; } 
    else { platforms[i].x = random(10, 100); platforms[i].y = 80 + (i * 12); platforms[i].width = random(20, 36); }
    platforms[i].type = TYPE_SOFT; platforms[i].active = true;
  }
  for (int i = 0; i < NUM_HAZARDS; i++) hazards[i].active = false;
  gameState = STATE_INTRO;      
}

void updateIntro() {
  player.previousY = player.y;
  
  // Move player down to y=40 (below halfway)
  if (!player.isGrounded) {
    if (player.y < 40) player.y += 0.8; 
  }

  // Move ALL platforms up
  for (int i = 0; i < NUM_PLATFORMS; i++) {
    // Space them out starting from the bottom
    float targetY = 40 + (i * 12);
    if (platforms[i].y > targetY) platforms[i].y -= 1.2;
    else platforms[i].y = targetY;
  }
  
  // Collision check for intro
  if (!player.isGrounded) {
    if (player.x + 6 > platforms[0].x && player.x + 2 < platforms[0].x + platforms[0].width) {
      if (player.previousY + 8 <= platforms[0].y + 2 && player.y + 8 >= platforms[0].y) {
        player.y = platforms[0].y - 8;
        player.isGrounded = true;
      }
    }
  } else {
    player.y = platforms[0].y - 8;
  }
  
  if (player.isGrounded) player.currentFrame = 3; // Squashed
  else player.currentFrame = 6; // Falling

  if (introTimer > 0) introTimer--;
  else gameState = STATE_GAME;
}

void drawIntro() {
  drawGame(); // Draw the background/world
  
  // introTimer goes from 90 down to 0.
  // We want to scroll from 0 to -60 as it goes from 90 down to 30.
  int menuOffset = 0;
  if (introTimer > 30) {
    // 90 -> 0, 30 -> -60
    menuOffset = (introTimer - 90); 
  } else {
    menuOffset = -60;
  }

  arduboy.fillRect(menuOffset, 0, 40, 64, BLACK); 
  arduboy.setCursor(menuOffset + 12, 8);  arduboy.print(F("Start")); 
  arduboy.setCursor(menuOffset + 12, 22); arduboy.print(F("Score")); 
  arduboy.setCursor(menuOffset + 12, 36); arduboy.print(F("Sett"));
  arduboy.setCursor(menuOffset + 12, 50); arduboy.print(F("Help"));
  arduboy.setCursor(menuOffset + 2, 8 + (menuSelection * 14)); arduboy.print(F(">"));

  arduboy.setCursor(45, 10); arduboy.print(F("READY?"));
}

void gameOver() { saveScore(currentScore); gameState = STATE_GAMEOVER; gameOverTimer = 60; }

void playerDie() {
  playSound(4); // Hurt/Die sound
  if (player.lives > 0) {
    player.lives--; player.respawnTimer = 90; player.y = 32; player.yVelocity = 0; player.isPlummeting = false; player.energy = player.maxEnergy; 
    for(int i=0; i<NUM_HAZARDS; i++) hazards[i].active = false;
    platforms[0].active = true; platforms[0].type = TYPE_SOFT; platforms[0].x = player.x - 10; platforms[0].y = player.y + 16; platforms[0].width = 28;
    screenShake = 15;
  } else gameOver();
}

void spawnPlatform(int index) {
  platforms[index].y = 64 + random(0, 10); platforms[index].x = random(6, 96); platforms[index].width = random(16, 32); platforms[index].active = true;
  int randVal = random(0, 100);
  if (currentPhase == 1) platforms[index].type = (randVal < 80) ? TYPE_SOFT : TYPE_HARD;
  else if (currentPhase == 2) platforms[index].type = (randVal < 40) ? TYPE_SOFT : TYPE_HARD;
  else platforms[index].type = (randVal < 15) ? TYPE_SOFT : (randVal < 30) ? TYPE_HARD : TYPE_SMOG;
}

void spawnHazard(int index) {
  hazards[index].y = 64 + random(0, 30); hazards[index].active = true;
  if (currentPhase == 3 && random(0, 100) > 60) { hazards[index].type = TYPE_PLANE; hazards[index].speed = 1.5; } 
  else { hazards[index].type = TYPE_BIRD; hazards[index].speed = 1.0; }
  if (random(0, 2) == 0) hazards[index].x = 0; else { hazards[index].x = 128; hazards[index].speed = -hazards[index].speed; }
}

void updateLevel() {
  if (player.respawnTimer > 0) return; 
  float currentScrollSpeed = scrollSpeed;
  if (player.hasSlowdown && player.y < 21) currentScrollSpeed *= 0.25; 
  levelProgress += currentScrollSpeed;
  if (arduboy.everyXFrames(10)) currentScore++;
  if (levelProgress > 1000 && currentPhase == 1) { currentPhase = 2; scrollSpeed = 0.8; musicIndex = 0; } 
  else if (levelProgress > 2000 && currentPhase == 2) { currentPhase = 3; scrollSpeed = 1.2; musicIndex = 0; }
  
  if (levelProgress >= 4000) {
    gameState = STATE_LANDING;
    landingTimer = 0;
    player.yVelocity = 0;
    player.isPlummeting = false;
    for (int i=0; i<NUM_HAZARDS; i++) hazards[i].active = false;
  }
}

void updateLanding() {
  landingTimer++;
  
  // 1. Clear hazards and powerups
  for (int i=0; i<NUM_HAZARDS; i++) hazards[i].active = false;
  powerUp.active = false;
  
  // 2. Slow down player and scroll speed
  if (landingTimer < 60) {
    player.y += (32 - player.y) * 0.05; // Center player slowly
    for (int i=0; i<NUM_PLATFORMS; i++) platforms[i].y -= 0.5;
  } 
  else if (landingTimer < 150) {
    // Bring up the ground
    // We want the flower at y=48 (bottom is 64)
  }

  // Final transition to victory screen after some time
  if (landingTimer > 250) {
    saveScore(currentScore);
    gameState = STATE_VICTORY;
    victoryTimer = 60;
  }
}

void drawLanding() {
  // Clear sky
  arduboy.clear();
  
  // Draw Grass and Flower
  int groundY = 160 - landingTimer; // Ground rises up
  if (groundY < 56) groundY = 56;
  
  for (int i=0; i<128; i+=16) Sprites::drawOverwrite(i, groundY, grassTile, 0);
  
  if (landingTimer > 100) {
    if (landingTimer < 180) {
      // Draw Stalk
      arduboy.drawLine(64, groundY - 6, 64, groundY, WHITE);
      Sprites::drawSelfMasked(60, groundY - 14, flowerBud, 0);
      
      // Guide player to the bud (aim slightly higher to land on top)
      player.x += (60 - player.x) * 0.1;
      player.y += (groundY - 18 - player.y) * 0.1;
    } else {
      // Draw Stalk
      arduboy.drawLine(64, groundY - 8, 64, groundY, WHITE);
      Sprites::drawSelfMasked(56, groundY - 24, flowerBloom, 0);
      // Drop has soaked in - don't draw it
    }
  }

  if (landingTimer < 180) {
    Sprites::drawSelfMasked((int)player.x, (int)player.y, playerSprite, player.currentFrame);
  }
  
  if (landingTimer == 180) playSound(3); // Victory sound
}

void updateEntities() {
  if (screenShake > 0) screenShake--;
  if (jumpTimer > 0) jumpTimer--;
  if (player.respawnTimer > 0) { player.respawnTimer--; return; } 

  float currentScrollSpeed = scrollSpeed;
  if (player.hasSlowdown && player.y < 21) currentScrollSpeed *= 0.25;
  player.previousY = player.y; 
  
  for (int i = 0; i < NUM_PLATFORMS; i++) {
    if (!platforms[i].active) continue;
    platforms[i].y -= currentScrollSpeed;
    if (platforms[i].y < -10) spawnPlatform(i);
  }

  if (currentPhase > 1) {
    for (int i = 0; i < NUM_HAZARDS; i++) {
      if (!hazards[i].active) { if (random(0, 100) < 2) spawnHazard(i); continue; }
      hazards[i].y -= currentScrollSpeed; hazards[i].x += hazards[i].speed;
      if (hazards[i].y < -20 || hazards[i].x < -20 || hazards[i].x > 140) hazards[i].active = false;
    }
  }

  if (!powerUp.active && random(0, 250) == 0) { 
    powerUp.active = true; powerUp.y = 70; powerUp.x = random(10, 110); powerUp.type = random(0, 4); 
  }

  if (powerUp.active) {
    powerUp.y -= currentScrollSpeed;
    if (powerUp.y < -10) powerUp.active = false;
    if (player.x + 8 > powerUp.x && player.x < powerUp.x + 8 && player.y + 8 > powerUp.y && player.y < powerUp.y + 8) {
      powerUp.active = false;
      playSound(3); // Powerup Sound!
      if (powerUp.type == 0) { player.maxEnergy++; player.energy = player.maxEnergy; } 
      else if (powerUp.type == 1) player.lives++;
      else if (powerUp.type == 2) player.hasSlowdown = true;
      else if (powerUp.type == 3) player.hasBarrier = true;
      currentScore += 25; 
    }
  }
}

void updatePlayerPhysics() {
  if (player.respawnTimer > 0) return; 

  float currentScrollSpeed = scrollSpeed;
  if (player.hasSlowdown && player.y < 21) currentScrollSpeed *= 0.25;

  player.energy += 0.015;
  if (player.energy > player.maxEnergy) player.energy = player.maxEnergy;

  if (arduboy.pressed(LEFT_BUTTON) && player.x > 6) player.x -= 1.5; 
  if (arduboy.pressed(RIGHT_BUTTON) && player.x < 120) player.x += 1.5;

  if (arduboy.justPressed(A_BUTTON) && player.energy >= 1.0) {
    player.energy -= 1.0; player.yVelocity = -2.5; jumpTimer = 8; jumpX = player.x; jumpY = player.y + 8; 
    playSound(1); // Jump Sound!
  }

  if (arduboy.justPressed(B_BUTTON) && player.energy >= 1.0 && !player.isPlummeting) {
    player.energy -= 1.0; player.isPlummeting = true;
  }
  if (arduboy.pressed(B_BUTTON) && player.isPlummeting) player.yVelocity = 3.5;  
  else player.isPlummeting = false;

  if (!player.isPlummeting) { player.yVelocity += 0.15; if (player.yVelocity > 2.0) player.yVelocity = 2.0; }
  player.y += player.yVelocity;

  // --- NEW: Track if the player is standing on a platform ---
  player.isGrounded = false; 

  for (int i = 0; i < NUM_PLATFORMS; i++) {
    if (!platforms[i].active) continue;
    if (player.x + 6 > platforms[i].x && player.x + 2 < platforms[i].x + platforms[i].width) {
      if (player.yVelocity >= 0 && player.previousY + 8 <= platforms[i].y + 2 && player.y + 8 >= platforms[i].y) {
        if (platforms[i].type == TYPE_SOFT && player.isPlummeting) { 
          platforms[i].active = false; currentScore += 10; screenShake = 6; 
          playSound(2); // Smash Sound!
        } 
        else { 
          player.y = platforms[i].y - 8; player.yVelocity = 0; player.y -= currentScrollSpeed; 
          player.isGrounded = true; // Player is safely resting on a platform
        }
      }
    }
  }

  // Update animation frame
  uint8_t baseFrame = 0;
  if (player.isGrounded) {
    baseFrame = 3; // Squashed
  } else if (player.isPlummeting || player.yVelocity > 0.5) {
    baseFrame = 6; // Falling
  } else if (player.yVelocity < -0.5) {
    baseFrame = 9; // Jumping
  } else {
    baseFrame = 0; // Neutral
  }

  uint8_t moveOffset = 0;
  if (arduboy.pressed(LEFT_BUTTON)) moveOffset = 1;
  else if (arduboy.pressed(RIGHT_BUTTON)) moveOffset = 2;

  player.currentFrame = baseFrame + moveOffset;

  // --- NEW: Combat Hazard Collision ---
  for (int i = 0; i < NUM_HAZARDS; i++) {
    if (!hazards[i].active) continue;
    int hW = (hazards[i].type == TYPE_BIRD) ? 8 : 16; 
    
    if (player.x + 7 > hazards[i].x && player.x + 1 < hazards[i].x + hW && player.y + 7 > hazards[i].y && player.y + 1 < hazards[i].y + 8) {
      
      if (player.isPlummeting) {
        // You stomped the enemy!
        hazards[i].active = false;
        currentScore += 10;
        screenShake = 8;
        playSound(2); // Use the heavy smash sound
        
        // Give the player a satisfying little bounce up so they don't fall into the abyss
        player.yVelocity = -2.5; 
        player.isPlummeting = false; 
      } else {
        // You hit them normally
        playerDie(); 
      }
    }
  }

  // --- NEW: Updated Top Screen Death ---
  // Only die if crushed by the ceiling while standing on a cloud, or if knocked WAY off screen by a glitch
  if ((player.y < -8 && player.isGrounded) || player.y < -150) playerDie(); 
  
  if (player.y > 56) {
    if (player.hasBarrier) { 
      player.hasBarrier = false; player.yVelocity = -6.0; screenShake = 10; 
      playSound(5); // Bounce Sound!
    } 
    else if (player.y > 64) playerDie(); 
  }
}

// ==========================================
// HELP SCREEN LOGIC
// ==========================================
void updateHelp() {
  if (arduboy.justPressed(RIGHT_BUTTON) && helpPage < 3) helpPage++; 
  if (arduboy.justPressed(LEFT_BUTTON) && helpPage > 0) helpPage--; 
  if (arduboy.justPressed(B_BUTTON)) { gameState = STATE_MENU; helpPage = 0; }
}

void drawHelp() {
  arduboy.fillRect(0, 0, 128, 64, BLACK); 
  arduboy.setCursor(0, 0);
  if (helpPage == 0) arduboy.print(F("HELP: Controls"));
  if (helpPage == 1) arduboy.print(F("HELP: Clouds"));
  if (helpPage == 2) arduboy.print(F("HELP: Enemies"));
  if (helpPage == 3) arduboy.print(F("HELP: Powerups"));

  if (helpPage == 0) {
    arduboy.setCursor(0, 16); arduboy.print(F("< > : Move Left/Right"));
    arduboy.setCursor(0, 28); arduboy.print(F(" A  : Hop (-1 Energy)"));
    arduboy.setCursor(0, 40); arduboy.print(F(" B  : Hold to Plummet"));
    arduboy.setCursor(0, 52); arduboy.print(F("      (Breaks soft)"));
  } else if (helpPage == 1) {
    arduboy.drawRoundRect(0, 16, 20, 8, 2, WHITE); arduboy.setCursor(24, 16); arduboy.print(F("Soft (Breakable)"));
    arduboy.fillRoundRect(0, 30, 20, 8, 2, WHITE); arduboy.setCursor(24, 30); arduboy.print(F("Hard (Safe)"));
    arduboy.fillRect(0, 44, 20, 8, WHITE); arduboy.setCursor(24, 44); arduboy.print(F("Smog (Phase 3+)"));
  } else if (helpPage == 2) {
    Sprites::drawSelfMasked(6, 16, birdSprite, 0); arduboy.setCursor(24, 16); arduboy.print(F("Bird (Dodge!)"));
    Sprites::drawSelfMasked(2, 32, planeSprite, 0); arduboy.setCursor(24, 32); arduboy.print(F("Plane (Fast!)"));
    arduboy.setCursor(0, 48); arduboy.print(F("Touching = Instant KO"));
  } else if (helpPage == 3) {
    Sprites::drawSelfMasked(0, 14, jumpPowerSprite, 0); arduboy.setCursor(12, 14); arduboy.print(F("+ Max Energy"));
    Sprites::drawSelfMasked(0, 26, heartSprite, 0); arduboy.setCursor(12, 26); arduboy.print(F("+ 1 Extra Life"));
    Sprites::drawSelfMasked(0, 38, pausePowerSprite, 0); arduboy.setCursor(12, 38); arduboy.print(F("Top Screen Slowdown"));
    Sprites::drawSelfMasked(0, 50, barrierPowerSprite, 0); arduboy.setCursor(12, 50); arduboy.print(F("Bottom Floor Bounce"));
  }
  arduboy.setCursor(102, 0); arduboy.print(helpPage + 1); arduboy.print(F("/4"));
  arduboy.setCursor(72, 56); arduboy.print(F("[B] Back"));
}

// ==========================================
// DRAWING GAME LOGIC
// ==========================================
void drawGame() {
  arduboy.drawRect(0, 0, 4, 64);
  float maxP = 4000.0; float dP = levelProgress > maxP ? maxP : levelProgress;
  arduboy.fillRect(0, 0, 4, (dP / maxP) * 64);
  arduboy.drawLine(4, 21, 6, 21, WHITE); arduboy.drawLine(4, 42, 6, 42, WHITE);

  arduboy.setCursor(100, 2); arduboy.print(currentScore);

  for(int i = 0; i < player.maxEnergy; i++) {
    if (player.energy >= i + 1.0) arduboy.fillCircle(10 + i * 6, 4, 2, WHITE);
    else arduboy.drawCircle(10 + i * 6, 4, 2, WHITE);
  }

  for(int i = 0; i < player.lives; i++) Sprites::drawSelfMasked(10 + i * 10, 10, heartSprite, 0);
  if (player.hasSlowdown) Sprites::drawSelfMasked(88, 2, pausePowerSprite, 0);
  if (player.hasBarrier) { for (int i = 0; i < 128; i += 4) arduboy.drawLine(i, 63, i+2, 63, WHITE); }

  if (player.respawnTimer > 0) {
    if ((player.respawnTimer / 10) % 2 == 0) arduboy.setCursor(40, 30), arduboy.print(F("RESPAWN!"));
    return; 
  }

  int sX = 0, sY = 0;
  if (screenShake > 0) { sX = random(-screenShake, screenShake + 1); sY = random(-screenShake, screenShake + 1); }

  // Draw clouds in a single pass so that newer clouds (later in the loop) 
  // correctly overlap older ones (both interiors and outlines).
  for (int i = 0; i < NUM_PLATFORMS; i++) {
    if (!platforms[i].active) continue;
    
    if (platforms[i].type == TYPE_SOFT) {
      arduboy.fillRoundRect(platforms[i].x + sX, platforms[i].y + sY, platforms[i].width, 4, 2, BLACK);
      arduboy.drawRoundRect(platforms[i].x + sX, platforms[i].y + sY, platforms[i].width, 4, 2, WHITE);
    }
    else if (platforms[i].type == TYPE_HARD) {
      // Hard clouds are solid white, they hide whatever is behind them
      arduboy.fillRoundRect(platforms[i].x + sX, platforms[i].y + sY, platforms[i].width, 6, 2, WHITE);
    }
    else if (platforms[i].type == TYPE_SMOG) {
      arduboy.fillRect(platforms[i].x + sX, platforms[i].y + sY, platforms[i].width, 8, BLACK);
      arduboy.drawRect(platforms[i].x + sX, platforms[i].y + sY, platforms[i].width, 8, WHITE);
      // Dithered look for smog
      for (int dx = 0; dx < platforms[i].width; dx += 2) {
        for (int dy = 0; dy < 8; dy += 2) {
          arduboy.drawPixel(platforms[i].x + sX + dx + (dy % 4 == 0 ? 0 : 1), platforms[i].y + sY + dy, WHITE);
        }
      }
    }
  }

  for (int i = 0; i < NUM_HAZARDS; i++) {
    if (!hazards[i].active) continue;
    if (hazards[i].type == TYPE_BIRD) Sprites::drawSelfMasked((int)hazards[i].x + sX, (int)hazards[i].y + sY, birdSprite, 0);
    else Sprites::drawSelfMasked((int)hazards[i].x + sX, (int)hazards[i].y + sY, planeSprite, 0);
  }

  if (powerUp.active) {
    uint8_t const *sprite = (powerUp.type == 0) ? jumpPowerSprite : (powerUp.type == 1) ? heartSprite : (powerUp.type == 2) ? pausePowerSprite : barrierPowerSprite;
    Sprites::drawSelfMasked((int)powerUp.x + sX, (int)powerUp.y + sY, sprite, 0);
  }

  if (player.isPlummeting) {
    arduboy.drawLine(player.x+2+sX, player.y-2+sY, player.x+2+sX, player.y-2-random(4,12)+sY);
    arduboy.drawLine(player.x+5+sX, player.y-2+sY, player.x+5+sX, player.y-2-random(4,12)+sY);
  }

  if (jumpTimer > 0) {
    int drop = 8 - jumpTimer;
    arduboy.drawLine(jumpX+2+sX, jumpY+drop+sY, jumpX+2+sX, jumpY+drop+3+sY);
    arduboy.drawLine(jumpX+5+sX, jumpY+drop+sY, jumpX+5+sX, jumpY+drop+3+sY);
  }

  Sprites::drawSelfMasked((int)player.x + sX, (int)player.y + sY, playerSprite, player.currentFrame);
}

// ==========================================
// MAIN LOOP & DATA
// ==========================================
void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons(); arduboy.clear();

  if (gameState == STATE_MENU || gameState == STATE_SETTINGS || gameState == STATE_HELP || gameState == STATE_SCORES) {
    updateMusic(); // Play menu music!
    for (int i = 0; i < NUM_BG_CLOUDS; i++) {
      bgClouds[i].y -= bgClouds[i].speed;
      if (bgClouds[i].y < -10) { bgClouds[i].y = 64; bgClouds[i].x = random(40, 110); bgClouds[i].speed = random(1, 5) / 10.0; bgClouds[i].width = random(12, 28); }
      arduboy.fillRoundRect(bgClouds[i].x, bgClouds[i].y, bgClouds[i].width, 8, 3, BLACK);
      arduboy.drawRoundRect(bgClouds[i].x, bgClouds[i].y, bgClouds[i].width, 8, 3, WHITE);
    }
  }

  if (gameState == STATE_MENU) {
    if (arduboy.justPressed(UP_BUTTON) && menuSelection > 0) menuSelection--; 
    if (arduboy.justPressed(DOWN_BUTTON) && menuSelection < 3) menuSelection++; 
    if (arduboy.justPressed(A_BUTTON)) { 
      if (menuSelection == 0) initGame(); 
      if (menuSelection == 1) gameState = STATE_SCORES; 
      if (menuSelection == 2) gameState = STATE_SETTINGS; 
      if (menuSelection == 3) gameState = STATE_HELP; 
    }
    
    arduboy.fillRect(0, 0, 40, 64, BLACK); 
    arduboy.setCursor(12, 8);  arduboy.print(F("Start")); 
    arduboy.setCursor(12, 22); arduboy.print(F("Score")); 
    arduboy.setCursor(12, 36); arduboy.print(F("Sett"));
    arduboy.setCursor(12, 50); arduboy.print(F("Help"));
    arduboy.setCursor(2, 8 + (menuSelection * 14)); arduboy.print(F(">"));
    
    Sprites::drawExternalMask(60, 4, downdraft, downdraftMask, 0, 0);
  } 
  else if (gameState == STATE_SCORES) {
    arduboy.setCursor(0, 0); arduboy.print(F("TOP SCORES"));
    for (int i = 0; i < NUM_SCORES; i++) { arduboy.setCursor(0, 16 + (i * 8)); arduboy.print(i + 1); arduboy.print(F(". ")); arduboy.print(highScores[i]); }
    arduboy.setCursor(72, 54); arduboy.print(F("[B] Back"));
    if (arduboy.justPressed(B_BUTTON)) gameState = STATE_MENU;
  } 
  else if (gameState == STATE_SETTINGS) {
    if (arduboy.justPressed(UP_BUTTON) && settingsSelection > 0) settingsSelection--; 
    if (arduboy.justPressed(DOWN_BUTTON) && settingsSelection < 2) settingsSelection++; 
    if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(LEFT_BUTTON) || arduboy.justPressed(RIGHT_BUTTON)) {
      showResetMessage = false; 
      if (settingsSelection == 0) { musicOn = !musicOn; EEPROM.put(EEPROM_MUSIC, musicOn); }
      if (settingsSelection == 1) { soundOn = !soundOn; EEPROM.put(EEPROM_SOUND, soundOn); }
      if (settingsSelection == 2) resetData();
      
      // Hardware mute sync
      if (!musicOn && !soundOn) arduboy.audio.off();
      else arduboy.audio.on();
    }
    if (arduboy.justPressed(B_BUTTON)) { showResetMessage = false; gameState = STATE_MENU; }
    
    arduboy.fillRect(0, 0, 80, 64, BLACK); arduboy.setCursor(0, 0); arduboy.print(F("SETTINGS"));
    arduboy.setCursor(12, 16); arduboy.print(F("Music: ")); arduboy.print(musicOn ? F("ON") : F("OFF")); 
    arduboy.setCursor(12, 32); arduboy.print(F("Sound: ")); arduboy.print(soundOn ? F("ON") : F("OFF"));
    arduboy.setCursor(12, 48); arduboy.print(showResetMessage && settingsSelection == 2 ? F("Data Wiped!") : F("Reset Data"));
    arduboy.setCursor(2, 16 + (settingsSelection * 16)); arduboy.print(F(">")); arduboy.setCursor(72, 54); arduboy.print(F("[B] Back"));
  }
  else if (gameState == STATE_HELP) {
    updateHelp(); drawHelp();
  }
  else if (gameState == STATE_INTRO) {
    updateIntro(); drawIntro();
  }
  else if (gameState == STATE_GAMEOVER) {
    arduboy.setCursor(35, 20); arduboy.print(F("GAME OVER"));
    arduboy.setCursor(30, 32); arduboy.print(F("Score: ")); arduboy.print(currentScore);
    if (gameOverTimer > 0) gameOverTimer--;
    else {
      arduboy.setCursor(25, 48); arduboy.print(F("Press A/B key"));
      if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON)) gameState = STATE_MENU;
    }
  }
  else if (gameState == STATE_VICTORY) {
    arduboy.setCursor(10, 20); arduboy.print(F("!!! DOWNDRAFT !!!"));
    arduboy.setCursor(0, 32); arduboy.print(F("Final Score: ")); arduboy.print(currentScore);
    if (victoryTimer > 0) victoryTimer--;
    else {
      arduboy.setCursor(25, 48); arduboy.print(F("Press A/B key"));
      if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON)) gameState = STATE_MENU;
    }
  }
  else if (gameState == STATE_LANDING) {
    updateLanding(); drawLanding();
  }
  else if (gameState == STATE_GAME) {
    updateMusic(); // Call the music engine!
    updateLevel(); updateEntities(); updatePlayerPhysics(); drawGame();
  }
  arduboy.display();
}

void loadData() {
  for (int i = 0; i < NUM_SCORES; i++) { EEPROM.get(EEPROM_START + (i * sizeof(uint16_t)), highScores[i]); if (highScores[i] == 0xFFFF) highScores[i] = 0; }
  EEPROM.get(EEPROM_MUSIC, musicOn); EEPROM.get(EEPROM_SOUND, soundOn);
  if (EEPROM.read(EEPROM_MUSIC) == 255) musicOn = true; if (EEPROM.read(EEPROM_SOUND) == 255) soundOn = true;
  if (musicOn || soundOn) arduboy.audio.on(); else arduboy.audio.off();
}
void saveScore(uint16_t newScore) {
  for (int i = 0; i < NUM_SCORES; i++) {
    if (newScore > highScores[i]) {
      for (int j = NUM_SCORES - 1; j > i; j--) highScores[j] = highScores[j - 1];
      highScores[i] = newScore; break; 
    }
  }
  for (int i = 0; i < NUM_SCORES; i++) EEPROM.put(EEPROM_START + (i * sizeof(uint16_t)), highScores[i]);
}
void resetData() {
  for (int i = 0; i < NUM_SCORES; i++) highScores[i] = 0;
  musicOn = soundOn = true; arduboy.audio.on();
  for (int i = 0; i < NUM_SCORES; i++) EEPROM.put(EEPROM_START + (i * sizeof(uint16_t)), highScores[i]);
  EEPROM.put(EEPROM_MUSIC, musicOn); EEPROM.put(EEPROM_SOUND, soundOn); showResetMessage = true; 
}