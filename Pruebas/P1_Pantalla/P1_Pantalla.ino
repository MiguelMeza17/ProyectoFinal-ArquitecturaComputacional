/**
 * Prueba 1: pantalla LCD 16x2.
 * Mismos pines que ControlAcceso: RS=22, E=23, D4..D7 = 24..27.
 */
#include <LiquidCrystal.h>

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void setup() {
  lcd.begin(16, 2);
  lcd.setCursor(0, 0);
  lcd.print("Control acceso");
  lcd.setCursor(0, 1);
  lcd.print("Prueba LCD OK");
}

void loop() {
}
