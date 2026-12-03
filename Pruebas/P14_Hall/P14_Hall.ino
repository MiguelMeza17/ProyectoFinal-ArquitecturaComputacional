/**
 * Prueba 14: pantalla LCD + sensor de efecto Hall KY-035.
 * Mismo pin y límite que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   KY-035: S=A3, medio=5V, -=GND
 * Con el imán pegado (cualquier polo) la lectura se aleja más de HALL_UMBRAL = CERRADA.
 * Sin imán la lectura queda cerca de HALL_REPOSO = ABIERTA.
 */
#include <LiquidCrystal.h>

#define PIN_HALL    A3
#define HALL_REPOSO 590   // lectura sin imán (medida con nuestro KY-035)
#define HALL_UMBRAL 25    // cuánto tiene que cambiar para contar como imán

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
}

void loop() {
  int lectura = analogRead(PIN_HALL);
  bool abierta = abs(lectura - HALL_REPOSO) <= HALL_UMBRAL;   // sin imán = abierta

  lcd.setCursor(0, 0);
  lcd.print("Hall: ");
  lcd.print(lectura);
  lcd.print("     ");
  lcd.setCursor(0, 1);
  lcd.print(abierta ? "Puerta: ABIERTA" : "Puerta: CERRADA");

  Serial.print("Hall ");
  Serial.print(lectura);
  Serial.println(abierta ? " -> ABIERTA" : " -> CERRADA");
  delay(300);
}
