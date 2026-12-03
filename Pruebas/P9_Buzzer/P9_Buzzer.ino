/**
 * Prueba 9: pantalla LCD + buzzer pasivo.
 * Mismos pines y sonidos que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Buzzer: S=10, - a GND
 * Repite los tres sonidos del proyecto: acceso, error y alarma.
 */
#include <LiquidCrystal.h>

#define PIN_BUZZER 10

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

void mostrar(const char *texto) {
  lcd.clear();
  lcd.print("Prueba buzzer");
  lcd.setCursor(0, 1);
  lcd.print(texto);
}

void setup() {
  lcd.begin(16, 2);
  pinMode(PIN_BUZZER, OUTPUT);
}

void loop() {
  mostrar("Acceso");          // como en EST_OPEN
  tone(PIN_BUZZER, 1000, 300);
  delay(2000);

  mostrar("Error");           // como en EST_ERR
  tone(PIN_BUZZER, 300, 500);
  delay(2000);

  mostrar("Alarma");          // como en EST_ALR
  for (int i = 0; i < 4; i++) {
    tone(PIN_BUZZER, 880, 250);
    delay(300);
    tone(PIN_BUZZER, 440, 250);
    delay(300);
  }
  delay(2000);
}
