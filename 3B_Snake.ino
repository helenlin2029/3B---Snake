#include <Arduino.h>

//Define global variables
const int ANODE_PINS[8] = {13, 12, 11, 10, 9, 8, 7, 6};     
const int CATHODE_PINS[8] = {A3, A2, A1, A0, 5, 4, 3, 2}; 

const int VRX_PIN = A5;  
const int VRY_PIN = A4; 


// --- GAME CONFIGURATION ---
const int MAX_SNAKE_LENGTH = 64; // 8x8 LED Array 
unsigned long lastGameTick = 0;
const unsigned long gameTickInterval = 300; // Game rate / snake speed


// --- FLASHING FOOD CONFIGURATION ---
unsigned long lastFoodFlash = 0;
const unsigned long foodFlashInterval = 150; // Blink rate (ms) 
byte foodState = 1;                          // 1 = On, 0 = Off


// --- SYSTEM MATRIX ---
byte matrixBuffer[8][8] = {0};


// --- SNAKE & FOOD STATE VARIABLES ---
// Coordinate queues to track snake body
int snakeX[MAX_SNAKE_LENGTH];
int snakeY[MAX_SNAKE_LENGTH];
int snakeLength = 3; // Starting length


// Direction tracking: 0 = UP, 1 = RIGHT, 2 = DOWN, 3 = LEFT
int currentDirection = 1; 

int foodX = 0;
int foodY = 0;
bool gameOver = false;


// --- FUNCTIONS ---
void refreshDisplay();
void readJoystick();
void updateGameLogic();
void foodFlashing();
void generateFood();
void resetGame();
void updateBuffer();


void setup() {
  for (int i = 0; i < 8; i++) {
    pinMode(ANODE_PINS[i], OUTPUT);
    pinMode(CATHODE_PINS[i], OUTPUT);
    
    // Setup: LEDs are initially off
    digitalWrite(ANODE_PINS[i], LOW); 
    digitalWrite(CATHODE_PINS[i], HIGH); 
  }

  pinMode(VRX_PIN, INPUT);
  pinMode(VRY_PIN, INPUT);

  resetGame();
}


void loop() {
  refreshDisplay();
  readJoystick();
  foodFlashing();

  // Ensures that gameTickInterval (ms) have passed since snake last moved. Prevents locking
  unsigned long currentMillis = millis();
  if (currentMillis - lastGameTick >= gameTickInterval) {
    lastGameTick = currentMillis;
    if (!gameOver) {
      updateGameLogic();
    } else {
      // If game over, pressing any direction resets the game
      int rawX = analogRead(VRX_PIN);
      int rawY = analogRead(VRY_PIN);
      if (abs(rawX - 512) > 200 || abs(rawY - 512) > 200) {
        resetGame();
      }
    }
  }
}


// --- DISPLAY REFRESH (MULTIPLEXING) ---
void refreshDisplay() {
  for (int i = 0; i < 8; i++) {
    digitalWrite(ANODE_PINS[i], LOW);

    for (int j = 0; j < 8; j++) {
      if (matrixBuffer[i][j] == 1) {
        digitalWrite(CATHODE_PINS[j], LOW); 
      } else {
        digitalWrite(CATHODE_PINS[j], HIGH);
      }
    }

    delayMicroseconds(500); 

    // Clear row before moving to the next line to eliminate bleeding
    digitalWrite(ANODE_PINS[i], HIGH);
    for(int j = 0; j < 8; j++) {
      digitalWrite(CATHODE_PINS[j], HIGH);
    }
  }
}


// --- NON-BLOCKING FOOD ---
void foodFlashing() {
  if (gameOver) return;

  unsigned long currentMillis = millis();
  if (currentMillis - lastFoodFlash >= foodFlashInterval) {
    lastFoodFlash = currentMillis;
    
    foodState = !foodState; // Toggle between 1 and 0
    updateBuffer();        
  }
}


// --- JOYSTICK INTERPRETATION ---
void readJoystick() {
  int rawX = analogRead(VRX_PIN); // Midpoint ~512
  int rawY = analogRead(VRY_PIN); // Midpoint ~512
  int threshold = 200;

  int dx = 0;
  int dy = 0;

  if (rawX - 512 > threshold)  dx = 1;   // Physical Right
  if (512 - rawX > threshold)  dx = -1;  // Physical Left
  if (rawY - 512 > threshold)  dy = 1;   // Physical Up
  if (512 - rawY > threshold)  dy = -1;  // Physical Down

  // Negate due to the matrix being rotated 90 degrees relative to joystick
  int mappedX = -dy; 
  int mappedY = -dx;

  // Set new direction while guarding against reversing into yourself
  if (mappedY == 1 && currentDirection != 2)  currentDirection = 0; // Move UP
  if (mappedX == 1 && currentDirection != 3)  currentDirection = 1; // Move RIGHT
  if (mappedY == -1 && currentDirection != 0) currentDirection = 2; // Move DOWN
  if (mappedX == -1 && currentDirection != 1) currentDirection = 3; // Move LEFT
}


// --- SNAKE MOVEMENT ---
void updateGameLogic() {
  // Calculate the new Head position based on the current direction tracker
  int nextX = snakeX[0];
  int nextY = snakeY[0];

  switch (currentDirection) {
    case 0: nextY--; break; // UP
    case 1: nextX++; break; // RIGHT
    case 2: nextY++; break; // DOWN
    case 3: nextX--; break; // LEFT
  }

  // Wall Collision Check 
  if (nextX < 0 || nextX >= 8 || nextY < 0 || nextY >= 8) {
    gameOver = true;
    return;
  }

  // Self-Eating Collision Check
  for (int i = 0; i < snakeLength; i++) {
    if (nextX == snakeX[i] && nextY == snakeY[i]) {
      gameOver = true;
      return;
    }
  }

  // Food Eating Check
  if (nextX == foodX && nextY == foodY) {
    // Grow snake: increase length without deleting tail data
    if (snakeLength < MAX_SNAKE_LENGTH) {
      snakeLength++;
    }
    generateFood();
  }

  // Shift the rest of the body forward
  for (int i = snakeLength - 1; i > 0; i--) {
    snakeX[i] = snakeX[i - 1];
    snakeY[i] = snakeY[i - 1];
  }
  
  // Place the new calculation into the head node array
  snakeX[0] = nextX;
  snakeY[0] = nextY;

  // 6. Push updates into rendering matrixBuffer
  updateBuffer();
}


// --- RANDOMIZED FOOD GENERATION ---
void generateFood() {
  bool emptySpaceFound = false;
  
  while (!emptySpaceFound) {
    foodX = random(0, 8);
    foodY = random(0, 8);
    
    // Ensure that food hasn't spawned directly inside the snake's body
    emptySpaceFound = true;
    for (int i = 0; i < snakeLength; i++) {
      if (snakeX[i] == foodX && snakeY[i] == foodY) {
        emptySpaceFound = false;
        break;
      }
    }
  }
}


// --- BUFFER ---
void updateBuffer() {
  memset(matrixBuffer, 0, sizeof(matrixBuffer)); // Clear screen state

  // Draw snake (Solid)
  for (int i = 0; i < snakeLength; i++) {
    matrixBuffer[snakeY[i]][snakeX[i]] = 1;
  }

  // Draw food (flashing)
  if (foodState == 1) {
    matrixBuffer[foodY][foodX] = 1;
  }
}


// --- GAME RESET ---
void resetGame() {
  snakeLength = 3;
  currentDirection = 1; // Default movement: RIGHT
  gameOver = false;

  // Starting snake
  snakeX[0] = 3; snakeY[0] = 4; 
  snakeX[1] = 2; snakeY[1] = 4; 
  snakeX[2] = 1; snakeY[2] = 4; 

  generateFood();
  updateBuffer();
}

