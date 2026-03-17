# Información adicional

PCB choco:

- lector de canales pin 0,7 y 21

- Neopixel: 1 Y 20
  
ESP32 beetle C3

<img width="1280" height="686" alt="image" src="https://github.com/user-attachments/assets/c4fe582c-7a3d-44e6-b954-cd28e80abf04" />

Pines programados para el chocorobot

#define PPM_PIN 21 // Pin donde llega la señal PPM del receptor RC

#define CHANNELS 8 // Número de canales que se esperan en la señal PPM

#define FRAME_GAP 4000 // Tiempo que indica el inicio de un nuevo frame PPM (microsegundos)

// ================== PINES DRIVER TB6612 ==================

// Motor A

#define PWMA 5   // Pin PWM velocidad motor A

#define AIN1 4   // Control dirección motor A

#define AIN2 6   // Control dirección motor A

// Motor B

#define PWMB 2   // Pin PWM velocidad motor B

#define BIN1 8   // Control dirección motor B

#define BIN2 9   // Control dirección motor B
