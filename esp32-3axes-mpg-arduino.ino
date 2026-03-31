#include <ESP32Encoder.h>

// PINS DECLARATION

#define LED_GREEN 18

#define ENCODER_X_A 26
#define ENCODER_X_B 25
#define ENCODER_Y_A 33
#define ENCODER_Y_B 32
#define ENCODER_Z_A 35
#define ENCODER_Z_B 34

// Compliment A/B pulses to CNC controller
#define OUT_A 19 // 2DN
#define OUT_B 21 // 2PN

// Define your ESP32 GPIOs connected to the Controller's Select Pins
#define PIN_SELECT_X 14
#define PIN_SELECT_Y 27
#define PIN_SELECT_Z 26

enum Axis { NONE, X_AXIS, Y_AXIS, Z_AXIS };
Axis currentFocus = NONE;
long lastMoveTime = 0;
const int SWITCH_DELAY = 50; // ms

// ENCODERS
ESP32Encoder encoderX;
ESP32Encoder encoderY;
ESP32Encoder encoderZ;
// Global variables to store the "last known" position
long lastX = 0;
long lastY = 0;
long lastZ = 0;

void allSelectPinsHigh() {
  // Setting these HIGH turns OFF the optocoupler/transistor
  // so the CNC controller sees no axis selected.
  digitalWrite(PIN_SELECT_X, HIGH);
  digitalWrite(PIN_SELECT_Y, HIGH);
  digitalWrite(PIN_SELECT_Z, HIGH);
}

void selectAxis(Axis requestedAxis) {
  // First, ensure a clean state
  allSelectPinsHigh();
  delay(5); // Tiny debounce delay for the CNC controller's logic

  switch (requestedAxis) {
  case X_AXIS:
    digitalWrite(PIN_SELECT_X, LOW); // Pull X pin to GND
    break;
  case Y_AXIS:
    digitalWrite(PIN_SELECT_Y, LOW); // Pull Y pin to GND
    break;
  case Z_AXIS:
    digitalWrite(PIN_SELECT_Z, LOW); // Pull Z pin to GND
    break;
  case NONE:
    // Already handled by allSelectPinsHigh()
    break;
  }
}

int getDeltaX() {
  long currentX = encoderX.getCount(); // Get raw hardware count
  int delta = currentX - lastX;        // Calculate difference
  lastX = currentX;                    // Update last known position
  return delta;                        // Return the movement (e.g., +1, -5, 0)
}

int getDeltaY() {
  long currentY = encoderY.getCount();
  int delta = currentY - lastY;
  lastY = currentY;
  return delta;
}

int getDeltaZ() {
  long currentZ = encoderZ.getCount();
  int delta = currentZ - lastZ;
  lastZ = currentZ;
  return delta;
}

void generateQuadratureOutput(int delta) {
  int steps = abs(delta);
  bool direction = (delta > 0);

  for (int i = 0; i < steps; i++) {
    if (direction) {
      // Forward Sequence
      digitalWrite(OUT_A, HIGH);
      delayMicroseconds(100);
      digitalWrite(OUT_B, HIGH);
      delayMicroseconds(100);
      digitalWrite(OUT_A, LOW);
      delayMicroseconds(100);
      digitalWrite(OUT_B, LOW);
      delayMicroseconds(100);
    } else {
      // Reverse Sequence
      digitalWrite(OUT_B, HIGH);
      delayMicroseconds(100);
      digitalWrite(OUT_A, HIGH);
      delayMicroseconds(100);
      digitalWrite(OUT_B, LOW);
      delayMicroseconds(100);
      digitalWrite(OUT_A, LOW);
      delayMicroseconds(100);
    }
  }
}

void setup() {
  // Initialize Serial Communication
  Serial.begin(115200);
  Serial.println("Hello ESP32 MPG");
  // GPIO Outputs
  pinMode(LED_GREEN, OUTPUT);
  pinMode(OUT_A, OUTPUT);
  pinMode(OUT_B, OUTPUT);
  pinMode(PIN_SELECT_X, OUTPUT);
  pinMode(PIN_SELECT_Y, OUTPUT);
  pinMode(PIN_SELECT_Z, OUTPUT);

  allSelectPinsHigh();
  // GPIO Inputs
  pinMode(ENCODER_X_A, INPUT_PULLUP);
  pinMode(ENCODER_X_B, INPUT_PULLUP);
  pinMode(ENCODER_Y_A, INPUT_PULLUP);
  pinMode(ENCODER_Y_B, INPUT_PULLUP);
  pinMode(ENCODER_Z_A, INPUT);
  pinMode(ENCODER_Z_B, INPUT);
  // Note: Use pins that are NOT "input-only" (Avoid 34, 35, 36, 39)
  encoderX.attachHalfQuad(ENCODER_X_A, ENCODER_X_B);
  encoderY.attachHalfQuad(ENCODER_Y_A, ENCODER_Y_B);
  encoderZ.attachHalfQuad(ENCODER_Z_A, ENCODER_Z_A);
  // LEDs flashing
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_GREEN, HIGH);
    delay(200);
    digitalWrite(LED_GREEN, LOW);
    delay(200);
  }
}

void loop() {
  // 1. Read all encoder deltas
  int dx = getDeltaX();
  int dy = getDeltaY();
  int dz = getDeltaZ();

  // Debugging: Print encoder values
  if (dx != 0 || dy != 0 || dz != 0) {
    Serial.print("X: ");
    Serial.print(dx);
    Serial.print(" Y: ");
    Serial.print(dy);
    Serial.print(" Z: ");
    Serial.println(dz);
  }

  // 2. Determine which axis wants control
  Axis requestedAxis = NONE;
  int activeDelta = 0;

  if (dx != 0) {
    requestedAxis = X_AXIS;
    activeDelta = dx;
  } else if (dy != 0) {
    requestedAxis = Y_AXIS;
    activeDelta = dy;
  } else if (dz != 0) {
    requestedAxis = Z_AXIS;
    activeDelta = dz;
  }

  // 3. Handle Axis Switching
  if (requestedAxis != NONE) {
    if (requestedAxis != currentFocus) {
      allSelectPinsHigh();       // Deselect everything first
      delay(10);                 // Safety gap
      selectAxis(requestedAxis); // Pull X, Y, or Z select pin LOW
      currentFocus = requestedAxis;
      delay(SWITCH_DELAY); // Wait for CNC controller to "wake up" to new axis
    }

    // 4. Output the pulses to the CNC Controller
    generateQuadratureOutput(activeDelta);
    lastMoveTime = millis();
  }
}