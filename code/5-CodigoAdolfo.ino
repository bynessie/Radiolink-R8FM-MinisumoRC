#include <Bluepad32.h>

// =====================================================
//              PINES DRIVER TB6612
// =====================================================

// Motor A
#define PWMA 5
#define AIN1 6
#define AIN2 4

// Motor B
#define PWMB 2
#define BIN1 9
#define BIN2 8

// =====================================================
//              CONFIGURACIÓN PWM
// =====================================================

#define PWM_FREQ 1000
#define PWM_RESOLUTION 8

// =====================================================
//              CONFIGURACIÓN JOYSTICK
// =====================================================

#define DEADZONE 50

GamepadPtr myGamepads[BP32_MAX_GAMEPADS] = {};

// =====================================================
//                     SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  // Pines Motor A
  pinMode(PWMA, OUTPUT);
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);

  // Pines Motor B
  pinMode(PWMB, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  // Motores apagados al iniciar
  stopMotors();

  // ===================================================
  //                  PWM
  // ===================================================

  ledcSetup(0, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(PWMA, 0);

  ledcSetup(1, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(PWMB, 1);

  // ===================================================
  //                BLUEPAD32
  // ===================================================

  BP32.setup(&onConnectedGamepad, &onDisconnectedGamepad);

  BP32.forgetBluetoothKeys();

  Serial.println("Robot listo. Esperando control...");
}

// =====================================================
//                     LOOP
// =====================================================

void loop() {

  BP32.update();

  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {

    GamepadPtr gp = myGamepads[i];

    if (!gp || !gp->isConnected())
      continue;

    // =================================================
    //                  LEER CONTROLES
    // =================================================

    // Joystick izquierdo:
    // X = izquierda / derecha
    int steering = gp->axisX();

    // Trigger derecho = avanzar
    int forward = gp->throttle();

    // Trigger izquierdo = retroceder
    int backward = gp->brake();

    // =================================================
    //              CONVERTIR TRIGGERS
    // =================================================

    // Los triggers normalmente entregan valores
    // positivos. Los convertimos a 0 - 255.

    forward = map(forward, 0, 1023, 0, 255);
    backward = map(backward, 0, 1023, 0, 255);

    forward = constrain(forward, 0, 255);
    backward = constrain(backward, 0, 255);

    // Velocidad base
    int speed = forward - backward;

    // =================================================
    //              JOYSTICK IZQUIERDO
    // =================================================

    if (abs(steering) < DEADZONE) {
      steering = 0;
    }

    // Convertir joystick:
    // -512 = izquierda
    // +512 = derecha

    int turn = map(steering, -512, 512, -255, 255);

    turn = constrain(turn, -255, 255);

    // =================================================
    //             MEZCLA DIFERENCIAL
    // =================================================

    // Adelante:
    // Motor A + Motor B = misma dirección

    // Giro a la izquierda:
    // Motor A disminuye
    // Motor B aumenta

    // Giro a la derecha:
    // Motor A aumenta
    // Motor B disminuye

    int leftPower  = speed + turn;
    int rightPower = speed - turn;

    // Limitar valores
    leftPower = constrain(leftPower, -255, 255);
    rightPower = constrain(rightPower, -255, 255);

    // =================================================
    //                  MOTORES
    // =================================================

    driveMotor(0, AIN1, AIN2, leftPower);
    driveMotor(1, BIN1, BIN2, rightPower);

    // =================================================
    //                  DEBUG SERIAL
    // =================================================

    Serial.print("Trigger adelante: ");
    Serial.print(forward);

    Serial.print(" | Trigger atras: ");
    Serial.print(backward);

    Serial.print(" | Joystick X: ");
    Serial.print(steering);

    Serial.print(" | Motor A: ");
    Serial.print(leftPower);

    Serial.print(" | Motor B: ");
    Serial.println(rightPower);
  }

  delay(20);
}

// =====================================================
//                  CONTROL MOTOR
// =====================================================

void driveMotor(int pwmChannel, int pin1, int pin2, int power) {

  power = constrain(power, -255, 255);

  if (power > 0) {

    // Adelante
    digitalWrite(pin1, HIGH);
    digitalWrite(pin2, LOW);

    ledcWrite(pwmChannel, power);

  } 
  else if (power < 0) {

    // Atrás
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, HIGH);

    ledcWrite(pwmChannel, -power);

  } 
  else {

    // Stop
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, LOW);

    ledcWrite(pwmChannel, 0);
  }
}

// =====================================================
//                  DETENER MOTORES
// =====================================================

void stopMotors() {

  digitalWrite(AIN1, LOW);
  digitalWrite(AIN2, LOW);

  digitalWrite(BIN1, LOW);
  digitalWrite(BIN2, LOW);

  analogWrite(PWMA, 0);
  analogWrite(PWMB, 0);
}

// =====================================================
//              GAMEPAD CONECTADO
// =====================================================

void onConnectedGamepad(GamepadPtr gp) {

  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {

    if (myGamepads[i] == nullptr) {

      myGamepads[i] = gp;

      Serial.println("Control conectado.");
      break;
    }
  }
}

// =====================================================
//            GAMEPAD DESCONECTADO
// =====================================================

void onDisconnectedGamepad(GamepadPtr gp) {

  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {

    if (myGamepads[i] == gp) {

      myGamepads[i] = nullptr;

      stopMotors();

      Serial.println("Control desconectado. Motores detenidos.");

      break;
    }
  }
}
