/**
 * Prueba 8: pantalla LCD + sensor de la puerta (potenciómetro en lugar del Hall).
 * Mismos pines y valores que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Potenciómetro: patas de los lados a 5V y GND, la del medio a A3
 * Lectura menor que 500 = puerta CERRADA.
 * Lectura de 500 o más  = puerta ABIERTA.
 */
#include <LiquidCrystal.h>

#define PIN_HALL    A3
#define HALL_LIMITE 500

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
}

void loop() {
  int lectura = analogRead(PIN_HALL);
  bool abierta = lectura >= HALL_LIMITE;

  lcd.setCursor(0, 0);
  lcd.print("Lectura: ");
  lcd.print(lectura);
  lcd.print("    ");
  lcd.setCursor(0, 1);
  lcd.print(abierta ? "Puerta: ABIERTA" : "Puerta: CERRADA");

  Serial.print("Lectura ");
  Serial.print(lectura);
  Serial.println(abierta ? " -> ABIERTA" : " -> CERRADA");
  delay(500);
}
