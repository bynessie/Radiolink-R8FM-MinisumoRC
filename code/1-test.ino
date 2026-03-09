// Este código nos ayuda a leer los 8 canales de  nuestro control radiolink - prueba con ESP32 DEVKIT V1

#include <Arduino.h>

#define PPM_PIN 4          // Pin donde conectas PPM
#define CHANNELS 8         // Número de canales
#define FRAME_GAP 4000     // Separación de frame (>3ms normalmente)

volatile uint16_t ppmRaw[CHANNELS];
volatile uint8_t channelIndex = 0;
volatile unsigned long lastTime = 0;

void IRAM_ATTR ppmISR() {
  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  if (duration > FRAME_GAP) {
    // Nuevo frame
    channelIndex = 0;
  } 
  else {
    if (channelIndex < CHANNELS) {
      ppmRaw[channelIndex] = duration;
      channelIndex++;
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PPM_PIN), ppmISR, FALLING);
}

void loop() {

  uint16_t ppmValues[CHANNELS];

  noInterrupts();
  for (int i = 0; i < CHANNELS; i++) {
    ppmValues[i] = ppmRaw[i];
  }
  interrupts();

  for (int i = 0; i < CHANNELS; i++) {
    Serial.print(ppmValues[i]);

    if (i < CHANNELS - 1) {
      Serial.print(" | ");
    }
  }

  Serial.println();  // salto de línea al final
  delay(20);
}
