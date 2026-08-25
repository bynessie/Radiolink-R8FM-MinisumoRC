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
                FUNCIÓN EXPO CORREGIDA
==================================================
*/

int applyExpo(int value, float expo) {
  float x = abs(value) / 255.0;   // trabajar en positivo
  float y = (1 - expo) * x + expo * x * x * x;

  int result = (int)(y * 255);

  if (value < 0) result *= -1;   // restaurar signo
  return result;
}

/*
==================================================
        SUAVIZADO DE ZONA BAJA (ANTI DEAD FEEL)
==================================================
*/

int softenNearZero(int value, int threshold) {
  if (abs(value) < threshold) return 0;

  int sign = (value > 0) ? 1 : -1;
  int v = abs(value);

  v = map(v, threshold, 255, 0, 255);
  return v * sign;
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

  CH3 → Adelante/atrás
  CH1 → Giro
  */

  int throttle = values[2]; // CH3
  int turn = values[0];     // CH1

  int ch5 = values[4];
  int ch6 = values[5];

  /*
  ==============================================
                DEADZONE AJUSTADA
  ==============================================
  */

  int deadMin = 1470;
  int deadMax = 1530;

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
                INVERSIÓN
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

  /*
  ==============================================
        SUAVIZADO CERCA DEL CENTRO
  ==============================================
  */

  throttleMapped = softenNearZero(throttleMapped, 10);
  turnMapped = softenNearZero(turnMapped, 10);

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

    // 🔥 giro más agresivo
    float turnGain = 1.2;

    motorA = throttleMapped - (turnMapped * turnGain);
    motorB = throttleMapped + (turnMapped * turnGain);
  }

  /*
  ==============================================
                SALIDA
  ==============================================
  */

  motorA = constrain(motorA, -255, 255);
  motorB = constrain(motorB, -255, 255);

  setMotor(0, AIN1, AIN2, motorA);
  setMotor(1, BIN1, BIN2, -motorB);

  delay(20);
}
