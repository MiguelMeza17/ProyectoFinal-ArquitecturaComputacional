/**
 * Prueba 10: sensor de la puerta (potenciómetro) + LED RGB + buzzer + LCD.
 * Mismos pines, límite y alarma que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Potenciómetro (Hall): A3 - LED RGB: rojo=6, verde=7, azul=8 - Buzzer: 10
 * Lectura menor que 500 = puerta CERRADA: LED apagado y sin sonido.
 * Lectura de 500 o más  = puerta ABIERTA: alarma (LED rojo titilando y sonido).
 */
#include <LiquidCrystal.h>

#define PIN_HALL      A3
#define HALL_LIMITE   500
#define PIN_LED_ROJO  6
#define PIN_LED_VERDE 7
#define PIN_LED_AZUL  8
#define PIN_BUZZER    10

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

/** Igual que la tarea de alarma del proyecto: alterna rojo y sonido. */
void sonarAlarma() {
  static bool encendido = false;
  encendido = !encendido;
  ponerColor(encendido, false, false);
  if (encendido) tone(PIN_BUZZER, 880, 250);
  else tone(PIN_BUZZER, 440, 250);
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
}

void loop() {
  int lectura = analogRead(PIN_HALL);
  bool abierta = lectura >= HALL_LIMITE;

  lcd.setCursor(0, 0);
  lcd.print("Lectura: ");
  lcd.print(lectura);
  lcd.print("    ");
  lcd.setCursor(0, 1);

  if (abierta) {
    lcd.print("ALR Puerta abier");
    sonarAlarma();
  } else {
    lcd.print("Puerta cerrada  ");
    ponerColor(false, false, false);
    noTone(PIN_BUZZER);
  }

  Serial.print("Lectura ");
  Serial.print(lectura);
  Serial.println(abierta ? " -> ABIERTA: alarma" : " -> CERRADA");
  delay(300);   // mismo ritmo que la tarea de alarma del proyecto
}
