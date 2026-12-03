/**
 * Prueba 12: pantalla LCD + sensor de luz KY-018.
 * Mismo pin y cálculo que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   KY-018: S=A1, medio=5V, -=GND
 * Muestra la lectura (0 a 1023) y el porcentaje de luz.
 */
#include <LiquidCrystal.h>

#define PIN_LUZ       A1
#define LUZ_INVERTIDA true    // igual que en ControlAcceso (nuestro KY-018 marca más en la oscuridad)

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
}

void loop() {
  int lectura = analogRead(PIN_LUZ);
  float porcentajeLuz = lectura * 100.0 / 1023.0;
  if (LUZ_INVERTIDA) porcentajeLuz = 100.0 - porcentajeLuz;

  lcd.setCursor(0, 0);
  lcd.print("Lectura: ");
  lcd.print(lectura);
  lcd.print("    ");
  lcd.setCursor(0, 1);
  lcd.print("Luz: ");
  lcd.print(porcentajeLuz, 0);
  lcd.print(" %    ");

  Serial.print("Lectura ");
  Serial.print(lectura);
  Serial.print("  Luz ");
  Serial.print(porcentajeLuz, 0);
  Serial.println(" %");
  delay(500);
}
