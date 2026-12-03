/**
 * Prueba 13: botón de salida con interrupción + LED RGB + LCD.
 * Mismos pines y forma de leerlo que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   Botón: una pata al pin 2 y la otra a GND (INPUT_PULLUP, interrupción FALLING)
 *   LED RGB: rojo=6, verde=7, azul=8
 * Al presionar el botón: LED verde 2 segundos, "Hasta luego" y cuenta las salidas.
 */
#include <LiquidCrystal.h>

#define PIN_BOTON_SALIDA 2
#define PIN_LED_ROJO     6
#define PIN_LED_VERDE    7
#define PIN_LED_AZUL     8

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

volatile bool botonPresionado = false;
int salidas = 0;

/** Interrupción del botón: solo avisa, el trabajo se hace en loop(). */
void botonSalidaISR() {
  botonPresionado = true;
}

void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

void mostrarEspera() {
  lcd.clear();
  lcd.print("IDLE");
  lcd.setCursor(0, 1);
  lcd.print("Salidas: ");
  lcd.print(salidas);
  ponerColor(false, false, false);
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
  pinMode(PIN_BOTON_SALIDA, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BOTON_SALIDA), botonSalidaISR, FALLING);
  mostrarEspera();
}

void loop() {
  if (botonPresionado) {
    salidas++;
    lcd.clear();
    lcd.print("OPEN");
    lcd.setCursor(0, 1);
    lcd.print("Hasta luego");
    ponerColor(false, true, false);   // verde
    Serial.print("Boton presionado - salida ");
    Serial.println(salidas);
    delay(2000);
    botonPresionado = false;          // ignora rebotes durante la apertura
    mostrarEspera();
  }
}
