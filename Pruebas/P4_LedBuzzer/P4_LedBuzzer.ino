/**
 * Prueba 4: pantalla LCD + LED RGB (cátodo común) + buzzer pasivo.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   LED RGB: rojo=6, verde=7, azul=8, pata larga (común) a GND
 *   Buzzer: S=10, - a GND
 * Cambia de color cada 2 segundos y suena un tono distinto con cada uno.
 */
#include <LiquidCrystal.h>

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

#define PIN_LED_ROJO  6
#define PIN_LED_VERDE 7
#define PIN_LED_AZUL  8
#define PIN_BUZZER    10

void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

void mostrar(const char *texto) {
  lcd.clear();
  lcd.print("Prueba LED");
  lcd.setCursor(0, 1);
  lcd.print(texto);
}

void setup() {
  lcd.begin(16, 2);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
}

void loop() {
  mostrar("Rojo");
  ponerColor(true, false, false);
  tone(PIN_BUZZER, 440, 300);
  delay(2000);

  mostrar("Verde");
  ponerColor(false, true, false);
  tone(PIN_BUZZER, 1000, 300);
  delay(2000);

  mostrar("Azul");
  ponerColor(false, false, true);
  tone(PIN_BUZZER, 300, 300);
  delay(2000);
}
