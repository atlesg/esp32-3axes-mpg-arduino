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
#define OUT_MPG_A 19 // 2DN
#define OUT_MPG_B 21 // 2PN

// Define your ESP32 GPIOs connected to the Controller's Select Pins
#define OUT_X_SEL 14
#define OUT_Y_SEL 27
#define OUT_Z_SEL 26

/* --- LOGIC CONSTANTS --- */
enum Axis { NONE, X_AXIS, Y_AXIS, Z_AXIS };
Axis currentFocus = NONE;

unsigned long lastMoveTime = 0;
const unsigned long AXIS_HOLD_TIME = 2000; // Keep axis selected for 2s
const int SWITCH_DELAY = 50;               // ms for Controller to sync

/* --- GLOBALS --- */
ESP32Encoder encoderX;
ESP32Encoder encoderY;
ESP32Encoder encoderZ;

long lastX = 0, lastY = 0, lastZ = 0;

/* --- HELPER FUNCTIONS --- */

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

void allSelectPinsHigh() {
  // Setting these HIGH turns OFF the optocoupler/transistor
  // so the CNC controller sees no axis selected.
  digitalWrite(OUT_X_SEL, HIGH);
  digitalWrite(OUT_Y_SEL, HIGH);
  digitalWrite(OUT_Z_SEL, HIGH);
}

void selectAxis(Axis requestedAxis) {
  // First, ensure a clean state
  allSelectPinsHigh();
  delay(5); // Tiny debounce delay for the CNC controller's logic

  switch (requestedAxis) {
  case X_AXIS:
    digitalWrite(OUT_X_SEL, LOW); // Pull X pin to GND
    break;
  case Y_AXIS:
    digitalWrite(OUT_Y_SEL, LOW); // Pull Y pin to GND
    break;
  case Z_AXIS:
    digitalWrite(OUT_Z_SEL, LOW); // Pull Z pin to GND
    break;
  case NONE:
    // Already handled by allSelectPinsHigh()
    break;
  }
}

void updateMPGOut(int valA, int valB) {
  digitalWrite(OUT_MPG_A, valA);
  digitalWrite(OUT_MPG_B, valB);
}

void generateQuadratureOutput(int delta) {
  int steps = abs(delta);
  bool forward = (delta > 0);

  for (int i = 0; i < steps; i++) {
    if (forward) {
      updateMPGOut(HIGH, LOW);
      delayMicroseconds(100);
      updateMPGOut(HIGH, HIGH);
      delayMicroseconds(100);
      updateMPGOut(LOW, HIGH);
      delayMicroseconds(100);
      updateMPGOut(LOW, LOW);
      delayMicroseconds(100);
    } else {
      updateMPGOut(LOW, HIGH);
      delayMicroseconds(100);
      updateMPGOut(HIGH, HIGH);
      delayMicroseconds(100);
      updateMPGOut(HIGH, LOW);
      delayMicroseconds(100);
      updateMPGOut(LOW, LOW);
      delayMicroseconds(100);
    }
  }
}

void spoofController(Axis requestedAxis, int delta) {
  if (requestedAxis != currentFocus) {
    selectAxis(requestedAxis);
    currentFocus = requestedAxis;
    delay(SWITCH_DELAY);
  }
  generateQuadratureOutput(delta);
}

void handleMPG() {
  int dx = getDeltaX();
  int dy = getDeltaY();
  int dz = getDeltaZ();

  // Debug UART
  if (dx != 0 || dy != 0 || dz != 0) {
    Serial.print("X: ");
    Serial.print(dx);
    Serial.print(" Y: ");
    Serial.print(dy);
    Serial.print(" Z: ");
    Serial.println(dz);
  }

  if (dx != 0) {
    spoofController(X_AXIS, dx);
    lastMoveTime = millis();
  } else if (dy != 0) {
    spoofController(Y_AXIS, dy);
    lastMoveTime = millis();
  } else if (dz != 0) {
    spoofController(Z_AXIS, dz);
    lastMoveTime = millis();
  }
  // Auto-release axis if idle
  else if (currentFocus != NONE && (millis() - lastMoveTime > AXIS_HOLD_TIME)) {
    allSelectPinsHigh();
    currentFocus = NONE;
  }
}

/* --- MAIN --- */

void setup() {
  // Initialize Serial Communication
  Serial.begin(115200);
  Serial.println("Hello ESP32 MPG");
  // GPIO Outputs
  pinMode(LED_GREEN, OUTPUT);
  pinMode(OUT_MPG_A, OUTPUT);
  pinMode(OUT_MPG_B, OUTPUT);
  pinMode(OUT_X_SEL, OUTPUT);
  pinMode(OUT_Y_SEL, OUTPUT);
  pinMode(OUT_Z_SEL, OUTPUT);

  allSelectPinsHigh();
  // GPIO Inputs
  pinMode(ENCODER_X_A, INPUT_PULLUP);
  pinMode(ENCODER_X_B, INPUT_PULLUP);
  pinMode(ENCODER_Y_A, INPUT_PULLUP);
  pinMode(ENCODER_Y_B, INPUT_PULLUP);
  pinMode(ENCODER_Z_A, INPUT);
  pinMode(ENCODER_Z_B, INPUT);
  // Note: Use pins that are NOT "input-only" (Avoid 34, 35, 36, 39)
  // Initialize Encoders
  // ESP32Encoder::useInternalWeakPullResistors = UP; // Only if encoders are
  // Open-Collector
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
  handleMPG();
  // Small delay to prevent CPU thrashing, but keep it responsive
  delay(1);
}