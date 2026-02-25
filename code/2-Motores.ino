// Este código nos ayuda a mover dos motores con nuestro control, esta programado para que cada joystick controle un motor

#include <Arduino.h>

#define PPM_PIN 4
#define CHANNELS 8
#define FRAME_GAP 4000

// TB6612 Pines
#define PWMA 25
#define AIN1 26
#define AIN2 27

#define PWMB 33
#define BIN1 32
#define BIN2 14

#define STBY 12

volatile uint16_t ppmRaw[CHANNELS];
volatile uint8_t channelIndex = 0;
volatile unsigned long lastTime = 0;

// ----------- PPM ISR -----------
void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  if (duration > FRAME_GAP) {
    channelIndex = 0;
  } else {
    if (channelIndex < CHANNELS) {
      ppmRaw[channelIndex] = duration;
      channelIndex++;
    }
  }
}

// ----------- Motor Control -----------
void setMotor(int pwmPin, int in1, int in2, int speedValue) {

  if (speedValue > 0) {
    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);
  } 
  else if (speedValue < 0) {
    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);
  } 
  else {
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
  }

  ledcWrite(pwmPin == PWMA ? 0 : 1, abs(speedValue));
}

// ----------- Setup -----------
void setup() {

  Serial.begin(115200);

  pinMode(PPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, FALLING);

  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);
  pinMode(STBY, OUTPUT);

  digitalWrite(STBY, HIGH);

  // Configuración PWM ESP32
  ledcSetup(0, 20000, 8); // canal 0
  ledcAttachPin(PWMA, 0);

  ledcSetup(1, 20000, 8); // canal 1
  ledcAttachPin(PWMB, 1);
}

// ----------- Loop -----------
void loop() {

  uint16_t values[CHANNELS];

  noInterrupts();
  for (int i = 0; i < CHANNELS; i++) {
    values[i] = ppmRaw[i];
  }
  interrupts();

  // LJ/UD = Canal 3 (index 2)
  int leftJoystick = values[2];

  // RJ/UD = Canal 2 (index 1)
  int rightJoystick = values[1];

  // Zona muerta
  int deadzoneMin = 1450;
  int deadzoneMax = 1550;

  int motorA = 0;
  int motorB = 0;

  // ---- Motor A (LJ) ----
  if (leftJoystick < deadzoneMin) {
    motorA = map(leftJoystick, 1000, deadzoneMin, -255, 0);
  } 
  else if (leftJoystick > deadzoneMax) {
    motorA = map(leftJoystick, deadzoneMax, 2000, 0, 255);
  }

  // ---- Motor B (RJ) ----
  if (rightJoystick < deadzoneMin) {
    motorB = map(rightJoystick, 1000, deadzoneMin, -255, 0);
  } 
  else if (rightJoystick > deadzoneMax) {
    motorB = map(rightJoystick, deadzoneMax, 2000, 0, 255);
  }

  setMotor(PWMA, AIN1, AIN2, motorA);
  setMotor(PWMB, BIN1, BIN2, motorB);

  delay(20);
}
