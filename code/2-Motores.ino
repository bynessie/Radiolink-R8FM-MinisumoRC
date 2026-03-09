/* código para mover ambos motores con el joystick izq y derecho, 
el joystick izq nos ayuda al giro con el canal 4
el joystick derecho nos ayuda a mover de adelante a atrás con el canal 2
*/
#include <Arduino.h>

// ================== CONFIGURACIÓN PPM ==================

// Pin donde llega la señal PPM del receptor RC
#define PPM_PIN 21

// Número de canales que se esperan en la señal PPM
#define CHANNELS 8

// Tiempo que indica el inicio de un nuevo frame PPM (microsegundos)
#define FRAME_GAP 4000


// ================== PINES DRIVER TB6612 ==================

// Motor A
#define PWMA 5   // Pin PWM velocidad motor A
#define AIN1 4   // Control dirección motor A
#define AIN2 6   // Control dirección motor A

// Motor B
#define PWMB 2   // Pin PWM velocidad motor B
#define BIN1 8   // Control dirección motor B
#define BIN2 9   // Control dirección motor B


// ================== VARIABLES GLOBALES ==================

// Arreglo donde se guardan los valores crudos recibidos por PPM
volatile uint16_t ppmRaw[CHANNELS];

// Índice del canal que se está leyendo actualmente
volatile uint8_t channelIndex = 0;

// Tiempo del último pulso recibido
volatile unsigned long lastTime = 0;

// Variable de seguridad para activar el sistema
bool systemArmed = false;


// ================== INTERRUPCIÓN PPM ==================
/*
Esta interrupción se ejecuta cada vez que llega un pulso PPM
al pin definido. Calcula la duración entre pulsos para determinar
el valor de cada canal.
*/
void IRAM_ATTR ppmISR() {

  unsigned long now = micros();          // Tiempo actual
  unsigned long duration = now - lastTime; // Duración desde el último pulso
  lastTime = now;

  // Si el pulso es muy largo, significa que inició un nuevo frame
  if (duration > FRAME_GAP) {
    channelIndex = 0;
  } 
  // Guardar el valor del canal
  else if (channelIndex < CHANNELS) {
    ppmRaw[channelIndex] = duration;
    channelIndex++;
  }
}


// ================== CONTROL DE MOTORES ==================
/*
Controla la velocidad y dirección de un motor usando
el driver TB6612.

pwmChannel -> canal PWM usado por ledc
in1, in2   -> pines de dirección
speedValue -> velocidad entre -255 y 255
*/
void setMotor(int pwmChannel, int in1, int in2, int speedValue) {

  // Seguridad: si el sistema no está armado, motores apagados
  if (!systemArmed) {
    ledcWrite(pwmChannel, 0);
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
    return;
  }

  // Motor hacia adelante
  if (speedValue > 0) {
    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);
  } 
  // Motor hacia atrás
  else if (speedValue < 0) {
    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);
  } 
  // Motor detenido
  else {
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
  }

  // Aplicar velocidad PWM
  ledcWrite(pwmChannel, abs(speedValue));
}


// ================== SETUP ==================
/*
Configuración inicial del microcontrolador:
- Serial
- Interrupción PPM
- Pines del driver
- PWM
*/
void setup() {

  Serial.begin(115200);

  // Configuración del pin PPM
  pinMode(PPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, FALLING);

  // Pines de dirección de motores
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  // Inicializar todos los pines en LOW para evitar arranque inesperado
  digitalWrite(AIN1, LOW);
  digitalWrite(AIN2, LOW);
  digitalWrite(BIN1, LOW);
  digitalWrite(BIN2, LOW);

  // Configuración PWM motor A
  ledcSetup(0, 20000, 8);   // canal 0, 20 kHz, resolución 8 bits
  ledcAttachPin(PWMA, 0);

  // Configuración PWM motor B
  ledcSetup(1, 20000, 8);   // canal 1, 20 kHz, resolución 8 bits
  ledcAttachPin(PWMB, 1);

  // Motores apagados al iniciar
  ledcWrite(0, 0);
  ledcWrite(1, 0);

  delay(2000);   // tiempo de estabilización del sistema

  // Activar sistema
  systemArmed = true;
}


// ================== LOOP PRINCIPAL ==================
/*
Lee los canales PPM, convierte los valores del joystick
en velocidad y giro, y controla los motores.
*/
void loop() {

  uint16_t values[CHANNELS];

  // Copiar valores de PPM de forma segura (evitar conflictos con la ISR)
  noInterrupts();
  for (int i = 0; i < CHANNELS; i++) {
    values[i] = ppmRaw[i];
  }
  interrupts();

  // Canales usados
  int throttle = values[1];  // CH2 -> adelante / atrás
  int turn = values[3];      // CH4 -> giro izquierda / derecha

  // Zona muerta del joystick
  int deadMin = 1450;
  int deadMax = 1550;

  int throttleMapped = 0;
  int turnMapped = 0;

  // Convertir señal de throttle a rango -255 a 255
  if (throttle < deadMin)
    throttleMapped = map(throttle, 1000, deadMin, -255, 0);
  else if (throttle > deadMax)
    throttleMapped = map(throttle, deadMax, 2000, 0, 255);

  // Convertir señal de giro a rango -255 a 255
  if (turn < deadMin)
    turnMapped = map(turn, 1000, deadMin, -255, 0);
  else if (turn > deadMax)
    turnMapped = map(turn, deadMax, 2000, 0, 255);

  // Mezcla diferencial para robot tipo tanque
  int motorA = throttleMapped + turnMapped;
  int motorB = throttleMapped - turnMapped;

  // Limitar valores al rango permitido
  motorA = constrain(motorA, -255, 255);
  motorB = constrain(motorB, -255, 255);

  // Aplicar control a los motores
  setMotor(0, AIN1, AIN2, motorA);
  setMotor(1, BIN1, BIN2, motorB);

  delay(20);  // frecuencia de actualización ~50 Hz
}
