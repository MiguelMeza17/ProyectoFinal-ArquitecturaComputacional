/**
 * Prueba 2: pantalla LCD 16x2 + teclado 4x4.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Teclado: filas 30, 32, 34, 36 - columnas 38, 40, 42, 44
 */
#include <LiquidCrystal.h>
#include <Keypad.h>

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

const byte FILAS = 4;
const byte COLUMNAS = 4;
char teclas[FILAS][COLUMNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};
byte pinesFilas[FILAS] = {30, 32, 34, 36};
byte pinesColumnas[COLUMNAS] = {38, 40, 42, 44};
Keypad teclado = Keypad(makeKeymap(teclas), pinesFilas, pinesColumnas, FILAS, COLUMNAS);

void setup() {
  lcd.begin(16, 2);
  lcd.setCursor(0, 0);
  lcd.print("Prueba teclado");
  lcd.setCursor(0, 1);
  lcd.print("Tecla: ");
}

void loop() {
  char tecla = teclado.getKey();
  if (tecla) {
    lcd.setCursor(7, 1);
    lcd.print(tecla);
  }
}
