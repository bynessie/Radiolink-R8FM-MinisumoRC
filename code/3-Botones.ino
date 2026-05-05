#include <Arduino.h>

/*
==================================================
                CONFIGURACIÓN GENERAL
==================================================
*/

#define PPM_PIN 21
#define CHANNELS 8
#define FRAME_GAP 4000

/*
==================================================
                CONFIGURACIÓN DE MOTORES
==================================================
*/

// Motor A (izquierdo)
#define PWMA 5
#define AIN1 4
#define AIN2 6

// Motor B (derecho)
#define PWMB 2
#define BIN1 8
#define BIN2 9

/*
==================================================
                AJUSTES
==================================================
*/

// 🔥 Invierte el avance (ya corregido)
#define INVERT_THROTTLE -1

/*
==================================================
                VARIABLES GLOBALES
==================================================
*/

volatile uint16_t ppmRaw[CHANNELS];
volatile uint8_t channelIndex = 0;
volatile unsigned long lastTime = 0;

bool systemArmed = false;

/*
==================================================
                GIRO AUTOMÁTICO
==================================================
*/

bool autoTurn = false;
unsigned long turnStart = 0;

// Ajusta para 90°
#define TURN_90_TIME 300

/*
==================================================
                INTERRUPCIÓN PPM
==================================================
*/

void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  if (duration > FRAME_GAP) {
    channelIndex = 0;
  } else if (channelIndex < CHANNELS) {
    ppmRaw[channelIndex++] = duration;
  }
}

/*
==================================================
                FUNCIÓN EXPO
==================================================
*/

int applyExpo(int value, float expo) {
  float x = value / 255.0;
  float y = (1 - expo) * x + expo * x * x * x;
  return (int)(y * 255);
}

/*
==================================================
                CONTROL DE MOTORES
==================================================
*/

void setMotor(int pwm, int in1, int in2, int speed) {

  if (!systemArmed) {
    ledcWrite(pwm, 0);
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
    return;
  }

  if (speed > 0) {
    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);
  } 
  else if (speed < 0) {
    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);
  } 
  else {
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
  }

  ledcWrite(pwm, abs(speed));
}

/*
==================================================
                    SETUP
==================================================
*/

void setup() {

  Serial.begin(115200);

  pinMode(PPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, FALLING);

  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  ledcSetup(0, 20000, 8);
  ledcAttachPin(PWMA, 0);

  ledcSetup(1, 20000, 8);
  ledcAttachPin(PWMB, 1);

  delay(2000);
  systemArmed = true;
}

/*
==================================================
                    LOOP PRINCIPAL
==================================================
*/

void loop() {

  uint16_t values[CHANNELS];

  noInterrupts();
  for (int i = 0; i < CHANNELS; i++) {
    values[i] = ppmRaw[i];
  }
  interrupts();

  /*
  ==============================================
          MAPEO DE JOYSTICKS
  ==============================================

  CH3 → Joystick izquierdo (adelante/atrás)
  CH1 → Joystick derecho (izquierda/derecha)
  */

  int throttle = values[2]; // CH3
  int turn = values[0];     // CH1

  int ch5 = values[4];
  int ch6 = values[5];

  /*
  ==============================================
                ZONA MUERTA
  ==============================================
  */

  int deadMin = 1450;
  int deadMax = 1550;

  int throttleMapped = 0;
  int turnMapped = 0;

  /*
  ==============================================
                MAPEO
  ==============================================
  */

  if (throttle < deadMin)
    throttleMapped = map(throttle, 1000, deadMin, -255, 0);
  else if (throttle > deadMax)
    throttleMapped = map(throttle, deadMax, 2000, 0, 255);

  if (turn < deadMin)
    turnMapped = map(turn, 1000, deadMin, -255, 0);
  else if (turn > deadMax)
    turnMapped = map(turn, deadMax, 2000, 0, 255);

  /*
  ==============================================
                INVERSIÓN CORREGIDA
  ==============================================
  */

  throttleMapped *= INVERT_THROTTLE;

  /*
  ==============================================
                EXPO
  ==============================================
  */

  throttleMapped = applyExpo(throttleMapped, 0.4);
  turnMapped = applyExpo(turnMapped, 0.6);

  if (abs(throttleMapped) < 15) throttleMapped = 0;
  if (abs(turnMapped) < 15) turnMapped = 0;

  /*
  ==============================================
          GIRO AUTOMÁTICO
  ==============================================
  */

  if (ch6 > 1500 && !autoTurn) {
    autoTurn = true;
    turnStart = millis();
  }

  int motorA = 0;
  int motorB = 0;

  if (autoTurn) {

    unsigned long elapsed = millis() - turnStart;

    if (elapsed < TURN_90_TIME) {
      motorA = 200;
      motorB = -200;
    } else {
      autoTurn = false;
    }
  }

  /*
  ==============================================
                CONTROL NORMAL
  ==============================================
  */

  if (!autoTurn) {

    int turnOverride = 0;
    if (ch5 > 1800) turnOverride = 200;
    else if (ch5 < 1200) turnOverride = -200;

    if (turnOverride != 0) turnMapped = turnOverride;

    motorA = throttleMapped - turnMapped;
    motorB = throttleMapped + turnMapped;
  }

  /*
  ==============================================
                SALIDA
  ==============================================
  */

  motorA = constrain(motorA, -255, 255);
  motorB = constrain(motorB, -255, 255);

  setMotor(0, AIN1, AIN2, motorA);
  setMotor(1, BIN1, BIN2, motorB);

  delay(20);
}
