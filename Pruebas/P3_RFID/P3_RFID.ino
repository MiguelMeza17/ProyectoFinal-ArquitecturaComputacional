/**
 * Prueba 3: pantalla LCD + lector RFID RC522.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   RC522: SDA=53, SCK=52, MOSI=51, MISO=50, RST=9, 3.3V
 * Al pasar la tarjeta muestra el nombre (bloque 4) y el rol (bloque 8).
 */
#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal.h>

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);
MFRC522 rfid(53, 9);
MFRC522::MIFARE_Key clave;

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) clave.keyByte[i] = 0xFF;

  lcd.setCursor(0, 0);
  lcd.print("Lector: 0x");
  lcd.print(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);   // 91 o 92 = bien
  lcd.setCursor(0, 1);
  lcd.print("Pase la tarjeta");

  Serial.print("Lector: 0x");
  Serial.println(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);
  Serial.println("Pase la tarjeta");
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

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  char nombre[17] = "";
  char rol[17] = "";
  lcd.clear();
  if (leerBloque(4, nombre) && leerBloque(8, rol)) {
    lcd.setCursor(0, 0);
    lcd.print(nombre);
    lcd.setCursor(0, 1);
    lcd.print(rol);
    Serial.print("Nombre: ");
    Serial.println(nombre);
    Serial.print("Rol: ");
    Serial.println(rol);
  } else {
    lcd.print("Error al leer");
    Serial.println("Error al leer");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(1500);
}
