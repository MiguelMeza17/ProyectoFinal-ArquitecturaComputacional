/**
 * Prueba 11: sensor de la puerta (potenciómetro) + LED RGB + LCD, sin buzzer.
 * Mismos pines y límite que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Potenciómetro (Hall): A3 - LED RGB: rojo=6, verde=7, azul=8
 * Lectura menor que 500 = puerta CERRADA: LED apagado.
 * Lectura de 500 o más  = puerta ABIERTA: LED rojo titilando (alarma).
 */
#include <LiquidCrystal.h>

#define PIN_HALL      A3
#define HALL_LIMITE   500
#define PIN_LED_ROJO  6
#define PIN_LED_VERDE 7
#define PIN_LED_AZUL  8

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
}

void loop() {
  static bool encendido = false;
  int lectura = analogRead(PIN_HALL);
  bool abierta = lectura >= HALL_LIMITE;

  lcd.setCursor(0, 0);
  lcd.print("Lectura: ");
  lcd.print(lectura);
  lcd.print("    ");
  lcd.setCursor(0, 1);

  if (abierta) {
    lcd.print("ALR Puerta abier");
    encendido = !encendido;              // rojo titilando
    ponerColor(encendido, false, false);
  } else {
    lcd.print("Puerta cerrada  ");
    ponerColor(false, false, false);
  }

  Serial.print("Lectura ");
  Serial.print(lectura);
  Serial.println(abierta ? " -> ABIERTA: LED rojo" : " -> CERRADA: LED apagado");
  delay(300);
}
