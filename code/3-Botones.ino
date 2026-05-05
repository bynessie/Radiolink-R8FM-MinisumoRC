#include <Arduino.h>

/*
==================================================
                CONFIGURACIÓN GENERAL
==================================================
*/

// Pin donde entra la señal PPM del receptor
#define PPM_PIN 21

// Número de canales del receptor
#define CHANNELS 8

// Tiempo que indica inicio de un nuevo frame PPM (microsegundos)
#define FRAME_GAP 4000


/*
==================================================
                CONFIGURACIÓN DE MOTORES
==================================================
*/

// Motor A (izquierdo)
#define PWMA 5     // PWM
#define AIN1 4     // Dirección
#define AIN2 6     // Dirección

// Motor B (derecho)
#define PWMB 2
#define BIN1 8
#define BIN2 9


/*
==================================================
                VARIABLES GLOBALES
==================================================
*/

// Arreglo donde se guardan los canales PPM
volatile uint16_t ppmRaw[CHANNELS];

// Índice del canal actual que se está leyendo
volatile uint8_t channelIndex = 0;

// Tiempo de la última interrupción
volatile unsigned long lastTime = 0;

// Variable de seguridad (habilita motores)
bool systemArmed = false;


/*
==================================================
                GIRO AUTOMÁTICO
==================================================
*/

// Bandera que indica si el giro está activo
bool autoTurn = false;

// Tiempo en el que inició el giro
unsigned long turnStart = 0;

// Tiempo necesario para girar ~90° (ajustable)
#define TURN_90_TIME 300   // ms


/*
==================================================
                INTERRUPCIÓN PPM
==================================================
Lee la señal PPM midiendo el tiempo entre pulsos
*/
void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  // Si el pulso es muy largo → nuevo frame
  if (duration > FRAME_GAP) {
    channelIndex = 0;
  }
  // Si no, guardar el canal
  else if (channelIndex < CHANNELS) {
    ppmRaw[channelIndex++] = duration;
  }
}


/*
==================================================
                FUNCIÓN EXPO
==================================================
Suaviza el control (menos brusco cerca del centro)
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
Controla dirección y velocidad usando PWM
*/
void setMotor(int pwm, int in1, int in2, int speed) {

  // Seguridad: si no está armado, no se mueve
  if (!systemArmed) {
    ledcWrite(pwm, 0);
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
    return;
  }

  // Dirección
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

  // Velocidad (PWM)
  ledcWrite(pwm, abs(speed));
}


/*
==================================================
                    SETUP
==================================================
*/
void setup() {

  Serial.begin(115200);

  // Configuración de entrada PPM
  pinMode(PPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, FALLING);

  // Pines de motores
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  // Configuración PWM (20 kHz, 8 bits)
  ledcSetup(0, 20000, 8);
  ledcAttachPin(PWMA, 0);

  ledcSetup(1, 20000, 8);
  ledcAttachPin(PWMB, 1);

  // Delay de seguridad al iniciar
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

  // Copia segura de los datos PPM
  noInterrupts();
  for (int i = 0; i < CHANNELS; i++) {
    values[i] = ppmRaw[i];
  }
  interrupts();


  /*
  ==============================================
          MAPEO DE JOYSTICKS (CONFIGURADO)
  ==============================================

  CH3 → Joystick izquierdo (adelante/atrás)
  CH1 → Joystick derecho (izquierda/derecha)
  */
  int throttle = values[2];
  int turn = values[0];

  // Canales auxiliares
  int ch5 = values[4];
  int ch6 = values[5];


  /*
  ==============================================
                ZONA MUERTA
  ==============================================
  Evita movimientos cuando el joystick está centrado
  */
  int deadMin = 1450;
  int deadMax = 1550;

  int throttleMapped = 0;
  int turnMapped = 0;


  /*
  ==============================================
                MAPEO DE SEÑALES
  ==============================================
  Convierte señal de 1000–2000 µs a -255 a 255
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
                SUAVIZADO (EXPO)
  ==============================================
  */
  throttleMapped = applyExpo(throttleMapped, 0.4);
  turnMapped = applyExpo(turnMapped, 0.6);

  // Eliminación de ruido pequeño
  if (abs(throttleMapped) < 15) throttleMapped = 0;
  if (abs(turnMapped) < 15) turnMapped = 0;


  /*
  ==============================================
          ACTIVAR GIRO AUTOMÁTICO
  ==============================================
  CH6 activa un giro de 90°
  */
  if (ch6 > 1500 && !autoTurn) {
    autoTurn = true;
    turnStart = millis();
  }

  int motorA = 0;
  int motorB = 0;


  /*
  ==============================================
            MODO GIRO AUTOMÁTICO
  ==============================================
  */
  if (autoTurn) {

    unsigned long elapsed = millis() - turnStart;

    if (elapsed < TURN_90_TIME) {
      // Giro en sitio
      motorA = 200;
      motorB = -200;
    }
    else {
      autoTurn = false;
    }
  }


  /*
  ==============================================
                CONTROL NORMAL
  ==============================================
  */
  if (!autoTurn) {

    // Override con CH5 (giro forzado)
    int turnOverride = 0;
    if (ch5 > 1800) turnOverride = 200;
    else if (ch5 < 1200) turnOverride = -200;

    if (turnOverride != 0) turnMapped = turnOverride;

    // Mezcla diferencial
    motorA = throttleMapped - turnMapped;
    motorB = throttleMapped + turnMapped;
  }


  /*
  ==============================================
                LÍMITES Y SALIDA
  ==============================================
  */
  motorA = constrain(motorA, -255, 255);
  motorB = constrain(motorB, -255, 255);

  setMotor(0, AIN1, AIN2, motorA);
  setMotor(1, BIN1, BIN2, motorB);

  delay(20);
}
