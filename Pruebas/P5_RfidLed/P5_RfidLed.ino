/**
 * Prueba 5: pantalla LCD + lector RFID + LED RGB + buzzer.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   RC522: SDA=53, SCK=52, MOSI=51, MISO=50, RST=9, 3.3V
 *   LED RGB: rojo=6, verde=7, azul=8 - Buzzer: 10
 * Esperando: LED azul. Tarjeta leída: LED verde y pitido agudo.
 * Tarjeta sin datos: LED rojo y pitido grave.
 */
#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal.h>

#define PIN_LED_ROJO  6
#define PIN_LED_VERDE 7
#define PIN_LED_AZUL  8
#define PIN_BUZZER    10

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);
MFRC522 rfid(53, 9);
MFRC522::MIFARE_Key clave;

void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

void esperarTarjeta() {
  lcd.clear();
  lcd.print("Pase la tarjeta");
  ponerColor(false, false, true);   // azul
  Serial.println("Esperando tarjeta - LED azul");
}

/** Lee un bloque de la tarjeta y lo escribe en el texto. */
bool leerBloque(byte bloque, char *texto) {
  byte buffer[18];
  byte tam = sizeof(buffer);
  if (rfid.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, bloque, &clave, &(rfid.uid)) != MFRC522::STATUS_OK) return false;
  if (rfid.MIFARE_Read(bloque, buffer, &tam) != MFRC522::STATUS_OK) return false;
  for (byte i = 0; i < 16; i++) texto[i] = buffer[i];
  texto[16] = '\0';
  return true;
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) clave.keyByte[i] = 0xFF;
  Serial.print("Lector: 0x");
  Serial.println(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);
  esperarTarjeta();
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  char nombre[17] = "";
  char rol[17] = "";
  lcd.clear();
  if (leerBloque(4, nombre) && leerBloque(8, rol) && rol[0] != '\0') {
    lcd.print(nombre);
    lcd.setCursor(0, 1);
    lcd.print(rol);
    ponerColor(false, true, false);   // verde
    tone(PIN_BUZZER, 1000, 300);
    Serial.print("Leida: ");
    Serial.print(nombre);
    Serial.print(" / ");
    Serial.print(rol);
    Serial.println(" - LED verde");
  } else {
    lcd.print("Tarjeta sin datos");
    ponerColor(true, false, false);   // rojo
    tone(PIN_BUZZER, 300, 500);
    Serial.println("Tarjeta sin datos - LED rojo");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(3000);
  esperarTarjeta();
}
