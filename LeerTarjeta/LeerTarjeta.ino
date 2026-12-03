/**
 * @file LeerTarjeta.ino
 * @brief Lee una tarjeta grabada con EscribirTarjeta.ino y decide si la
 *        persona puede entrar según su horario y su rol.
 *
 * Reglas:
 *   - Se permite el acceso si la hora actual está entre la hora de inicio y la
 *     hora de fin grabadas en la tarjeta.
 *   - Si el rol es PROFESOR, además debe estar entre 06:00 y 19:00.
 *
 * LED RGB: azul = esperando tarjeta, verde = acceso permitido,
 *          rojo = acceso denegado o tarjeta inválida.
 *
 * Reloj: el montaje de clase NO tiene módulo RTC, así que la hora se lleva por
 * software. Arranca con la hora en que se compiló el programa (casi la real si
 * se sube enseguida) y se puede ajustar escribiendo HH:MM en el Monitor Serie
 * (9600 baudios, fin de línea "Nueva línea"). Escriba "hora" para verla.
 *
 * Conexión RC522 -> Arduino Mega 2560 (en UNO: SDA=10, MOSI=11, MISO=12, SCK=13)
 *   SDA(SS) -> 53   SCK -> 52   MOSI -> 51   MISO -> 50
 *   RST     -> 9    3.3V -> 3.3V (¡no a 5V!)   GND -> GND   IRQ -> sin conectar
 * LED RGB (cátodo común, cada pata con resistencia de 220 ohm):
 *   R -> 6   G -> 7   B -> 8   pata larga -> GND
 *   (Si su LED es de ánodo común: pata larga a 5V y ANODO_COMUN = true.)
 */

#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN  53

#define PIN_ROJO  6
#define PIN_VERDE 7
#define PIN_AZUL  8
const bool ANODO_COMUN = false;

const byte BLOQUE_NOMBRE   = 4;
const byte BLOQUE_APELLIDO = 5;
const byte BLOQUE_CEDULA   = 6;
const byte BLOQUE_ROL      = 8;
const byte BLOQUE_HORARIO  = 9;

const int PROFESOR_INICIO = 6 * 60;   // 06:00
const int PROFESOR_FIN    = 19 * 60;  // 19:00

const unsigned long TIEMPO_RESULTADO_MS = 2000;

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key clave;

// ---------------- Reloj por software ----------------
long minutosBase = 0;            // hora (en minutos) cuando millis() valía msBase
unsigned long msBase = 0;

int minutosActuales() {
  return (minutosBase + (millis() - msBase) / 60000UL) % (24L * 60);
}

void ajustarReloj(int minutos) {
  minutosBase = minutos;
  msBase = millis();
}

String minutosAHora(int minutos) {
  char buf[6];
  sprintf(buf, "%02d:%02d", minutos / 60, minutos % 60);
  return String(buf);
}

/** Convierte "H:MM" o "HH:MM" a minutos. -1 si no es válida. */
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

/** Atiende comandos del Monitor Serie sin bloquear el programa. */
void revisarSerial() {
  static String linea = "";
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { linea += c; continue; }
    linea.trim();
    if (linea.length() == 0) continue;
    if (linea.equalsIgnoreCase("hora")) {
      Serial.println("Hora actual: " + minutosAHora(minutosActuales()));
    } else {
      int m = horaAMinutos(linea);
      if (m >= 0) {
        ajustarReloj(m);
        Serial.println("Reloj ajustado a " + minutosAHora(m));
      } else {
        Serial.println(F("Comando no reconocido. Escriba HH:MM para ajustar la hora o 'hora' para verla."));
      }
    }
    linea = "";
  }
}

// ---------------- LED RGB ----------------
void colorLed(bool r, bool g, bool b) {
  digitalWrite(PIN_ROJO,  r != ANODO_COMUN);
  digitalWrite(PIN_VERDE, g != ANODO_COMUN);
  digitalWrite(PIN_AZUL,  b != ANODO_COMUN);
}

// ---------------- Tarjeta ----------------
/** Lee un bloque y lo devuelve como texto. Devuelve false si falla. */
bool leerBloque(byte bloque, String &texto) {
  byte buffer[18];             // 16 datos + 2 de CRC que exige la librería
  byte tam = sizeof(buffer);

  MFRC522::StatusCode estado = rfid.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, bloque, &clave, &(rfid.uid));
  if (estado != MFRC522::STATUS_OK) {
    Serial.print(F("  Error de autenticación en bloque "));
    Serial.println(bloque);
    return false;
  }
  estado = rfid.MIFARE_Read(bloque, buffer, &tam);
  if (estado != MFRC522::STATUS_OK) {
    Serial.print(F("  Error leyendo bloque "));
    Serial.println(bloque);
    return false;
  }

  texto = "";
  for (byte i = 0; i < 16; i++) {      // igual que el ejemplo del profesor
    if (buffer[i] == 0) break;
    texto += (char)buffer[i];
  }
  texto.trim();
  return true;
}

void setup() {
  Serial.begin(9600);
  while (!Serial) {}
  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) clave.keyByte[i] = 0xFF;

  pinMode(PIN_ROJO, OUTPUT);
  pinMode(PIN_VERDE, OUTPUT);
  pinMode(PIN_AZUL, OUTPUT);
  colorLed(false, false, true);

  // __TIME__ = "HH:MM:SS" del momento de compilación
  ajustarReloj(horaAMinutos(String(__TIME__).substring(0, 5)));

  Serial.println(F("=== LECTOR - CONTROL DE ACCESO ==="));
  Serial.println("Hora inicial (de compilación): " + minutosAHora(minutosActuales()));
  Serial.println(F("Escriba HH:MM para ajustar la hora o 'hora' para consultarla."));
  Serial.println(F("Acerque una tarjeta..."));
}

void loop() {
  revisarSerial();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  Serial.println(F("\n--------------------------------"));
  Serial.print(F("UID:"));
  for (byte i = 0; i < rfid.uid.size; i++) {
    Serial.print(rfid.uid.uidByte[i] < 0x10 ? " 0" : " ");
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();

  String nombre, apellido, cedula, rol, horario;
  bool ok = leerBloque(BLOQUE_NOMBRE, nombre) &&
            leerBloque(BLOQUE_APELLIDO, apellido) &&
            leerBloque(BLOQUE_CEDULA, cedula) &&
            leerBloque(BLOQUE_ROL, rol) &&
            leerBloque(BLOQUE_HORARIO, horario);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  int ahora = minutosActuales();
  int inicio = -1, fin = -1;
  if (ok && horario.length() == 11 && horario[5] == '-') {
    inicio = horaAMinutos(horario.substring(0, 5));
    fin    = horaAMinutos(horario.substring(6));
  }

  if (!ok || inicio < 0 || fin < 0) {
    Serial.println(F("Tarjeta no válida o sin datos. ACCESO DENEGADO"));
    colorLed(true, false, false);
  } else {
    rol.toUpperCase();
    Serial.println("Nombre:   " + nombre + " " + apellido);
    Serial.println("Cedula:   " + cedula);
    Serial.println("Rol:      " + rol);
    Serial.println("Horario:  " + horario);
    Serial.println("Hora act: " + minutosAHora(ahora));

    bool enHorario = (ahora >= inicio && ahora < fin);
    bool reglaProfesor = (rol != "PROFESOR") ||
                         (ahora >= PROFESOR_INICIO && ahora < PROFESOR_FIN);

    if (enHorario && reglaProfesor) {
      Serial.println(F(">> ACCESO PERMITIDO"));
      colorLed(false, true, false);
    } else {
      Serial.print(F(">> ACCESO DENEGADO: "));
      Serial.println(!reglaProfesor ? F("profesores solo de 06:00 a 19:00")
                                    : F("fuera de su horario"));
      colorLed(true, false, false);
    }
  }

  // Muestra el resultado un momento sin dejar de atender el Monitor Serie
  unsigned long t0 = millis();
  while (millis() - t0 < TIEMPO_RESULTADO_MS) revisarSerial();
  colorLed(false, false, true);
  Serial.println(F("Acerque una tarjeta..."));
}
