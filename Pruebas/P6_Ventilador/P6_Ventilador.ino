/**
 * Prueba 6: pantalla LCD + relé del ventilador.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Relé: IN=12
 * Prende el ventilador 3 segundos y lo apaga 3 segundos, una y otra vez.
 */
#include <LiquidCrystal.h>

#define PIN_RELE 12

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_RELE, OUTPUT);
  lcd.print("Prueba ventilad.");
}

void loop() {
  digitalWrite(PIN_RELE, HIGH);
  lcd.setCursor(0, 1);
  lcd.print("FAN: ON ");
  Serial.println("Ventilador ON");
  delay(3000);

  digitalWrite(PIN_RELE, LOW);
  lcd.setCursor(0, 1);
  lcd.print("FAN: OFF");
  Serial.println("Ventilador OFF");
  delay(3000);
}
