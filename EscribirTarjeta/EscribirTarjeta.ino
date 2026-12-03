/**
 * @file EscribirTarjeta.ino
 * @brief Graba en una tarjeta MIFARE Classic 1K (lector RC522) los datos de
 *        una persona para el sistema de control de acceso.
 *
 * Datos grabados: nombre, apellido, cédula, rol, hora de inicio y hora de fin.
 * Los profesores solo pueden tener horario dentro de 06:00 - 19:00.
 *
 * Uso: abrir el Monitor Serie a 9600 baudios con "Nueva línea" como fin de
 * línea, responder las preguntas y acercar la tarjeta cuando lo pida.
 *
 * Conexión RC522 -> Arduino Mega 2560 (en UNO: SDA=10, MOSI=11, MISO=12, SCK=13)
 *   SDA(SS) -> 53   SCK -> 52   MOSI -> 51   MISO -> 50
 *   RST     -> 9    3.3V -> 3.3V (¡no a 5V!)   GND -> GND   IRQ -> sin conectar
 *
 * Mapa de memoria en la tarjeta (16 bytes por bloque, clave A de fábrica FF..FF):
 *   Bloque 4  nombre      Bloque 5  apellido     Bloque 6  cédula
 *   Bloque 8  rol         Bloque 9  horario "HH:MM-HH:MM"
 *   (Los bloques 7 y 11 son "trailers" de sector: NO se escriben nunca.)
 */

#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN  53          // Arduino Mega. En Arduino UNO usar 10.

const byte BLOQUE_NOMBRE   = 4;
const byte BLOQUE_APELLIDO = 5;
const byte BLOQUE_CEDULA   = 6;
const byte BLOQUE_ROL      = 8;
const byte BLOQUE_HORARIO  = 9;

const int PROFESOR_INICIO = 6 * 60;   // 06:00 en minutos
const int PROFESOR_FIN    = 19 * 60;  // 19:00 en minutos

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key clave;

/** Lee una línea completa del Monitor Serie (espera hasta que llegue). */
String leerLinea(const char *pregunta) {
  Serial.println(pregunta);   // println: el Monitor Serie del IDE 2 no muestra líneas sin salto
  String texto = "";
  while (true) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') {
        if (texto.length() > 0) break;   // ignora fines de línea sueltos
        continue;
      }
      texto += c;
    }
  }
  texto.trim();
  Serial.print(F("  > "));
  Serial.println(texto);
  return texto;
}

/** Convierte "H:MM" o "HH:MM" a minutos desde medianoche. -1 si no es válida. */
int horaAMinutos(const String &hora) {
  int dosPuntos = hora.indexOf(':');
  if (dosPuntos < 1 || dosPuntos > 2 || hora.length() != (unsigned)(dosPuntos + 3)) return -1;
  for (unsigned i = 0; i < hora.length(); i++) {
    if (i != (unsigned)dosPuntos && !isDigit(hora[i])) return -1;
  }
  int h = hora.substring(0, dosPuntos).toInt();
  int m = hora.substring(dosPuntos + 1).toInt();
  if (h > 23 || m > 59) return -1;
  return h * 60 + m;
}

/** Formatea minutos como "HH:MM". */
String minutosAHora(int minutos) {
  char buf[6];
  sprintf(buf, "%02d:%02d", minutos / 60, minutos % 60);
  return String(buf);
}

/** Pide una hora válida. Si se deja vacía (solo "-") usa el valor por defecto. */
int pedirHora(const char *pregunta, int porDefecto) {
  while (true) {
    String h = leerLinea(pregunta);
    if (h == "-" && porDefecto >= 0) return porDefecto;
    int m = horaAMinutos(h);
    if (m >= 0) return m;
    Serial.println(F("  Hora no válida. Use el formato HH:MM, por ejemplo 07:30"));
  }
}

/** Escribe un texto (máx. 16 caracteres) en un bloque de la tarjeta. */
bool escribirBloque(byte bloque, const String &texto) {
  byte datos[16];
  memset(datos, 0, sizeof(datos));                   // relleno con ceros
  for (byte i = 0; i < 16 && i < texto.length(); i++) datos[i] = texto[i];

  MFRC522::StatusCode estado = rfid.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, bloque, &clave, &(rfid.uid));
  if (estado != MFRC522::STATUS_OK) {
    Serial.print(F("  Error de autenticación en bloque "));
    Serial.print(bloque);
    Serial.print(F(": "));
    Serial.println(rfid.GetStatusCodeName(estado));
    return false;
  }
  estado = rfid.MIFARE_Write(bloque, datos, 16);
  if (estado != MFRC522::STATUS_OK) {
    Serial.print(F("  Error escribiendo bloque "));
    Serial.print(bloque);
    Serial.print(F(": "));
    Serial.println(rfid.GetStatusCodeName(estado));
    return false;
  }
  return true;
}

void setup() {
  Serial.begin(9600);
  while (!Serial) {}
  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) clave.keyByte[i] = 0xFF;  // clave de fábrica

  Serial.println(F("=== GRABADOR DE TARJETAS - CONTROL DE ACCESO ==="));
  Serial.print(F("Lector RC522 versión: 0x"));
  Serial.println(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);
  Serial.println(F("(0x91 o 0x92 = OK; 0x00 o 0xFF = revise el cableado)"));
  Serial.println(F("Máximo 16 caracteres por campo. Evite tildes y ñ."));
}

void loop() {
  Serial.println();
  String nombre   = leerLinea("Nombre: ");
  String apellido = leerLinea("Apellido: ");
  String cedula   = leerLinea("Cedula: ");
  String rol      = leerLinea("Rol (GERENTE, COORDINADOR u OPERARIO): ");
  rol.toUpperCase();

  bool esProfesor = (rol == "PROFESOR");
  int inicio, fin;
  while (true) {
    if (esProfesor) {
      Serial.println(F("Profesor: horario permitido entre 06:00 y 19:00 (escriba - para usarlo completo)."));
      inicio = pedirHora("Hora de inicio (HH:MM): ", PROFESOR_INICIO);
      fin    = pedirHora("Hora de fin (HH:MM): ", PROFESOR_FIN);
    } else {
      inicio = pedirHora("Hora de inicio (HH:MM): ", -1);
      fin    = pedirHora("Hora de fin (HH:MM): ", -1);
    }

    if (fin <= inicio) {
      Serial.println(F("  La hora de fin debe ser posterior a la de inicio. Intente de nuevo."));
    } else if (esProfesor && (inicio < PROFESOR_INICIO || fin > PROFESOR_FIN)) {
      Serial.println(F("  Los profesores solo pueden tener horario entre 06:00 y 19:00."));
    } else {
      break;
    }
  }
  String horario = minutosAHora(inicio) + "-" + minutosAHora(fin);

  Serial.println(F("\nDatos a grabar:"));
  Serial.println("  Nombre:   " + nombre);
  Serial.println("  Apellido: " + apellido);
  Serial.println("  Cedula:   " + cedula);
  Serial.println("  Rol:      " + rol);
  Serial.println("  Horario:  " + horario);
  Serial.println(F("\nAcerque la tarjeta al lector..."));

  while (!(rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial())) {
    delay(50);
  }

  Serial.print(F("Tarjeta detectada, UID:"));
  for (byte i = 0; i < rfid.uid.size; i++) {
    Serial.print(rfid.uid.uidByte[i] < 0x10 ? " 0" : " ");
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();

  bool ok = escribirBloque(BLOQUE_NOMBRE, nombre) &&
            escribirBloque(BLOQUE_APELLIDO, apellido) &&
            escribirBloque(BLOQUE_CEDULA, cedula) &&
            escribirBloque(BLOQUE_ROL, rol) &&
            escribirBloque(BLOQUE_HORARIO, horario);

  Serial.println(ok ? F(">> Tarjeta grabada correctamente. Retírela.")
                    : F(">> No se pudo grabar. Mantenga la tarjeta quieta e intente de nuevo."));

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(1500);
}
