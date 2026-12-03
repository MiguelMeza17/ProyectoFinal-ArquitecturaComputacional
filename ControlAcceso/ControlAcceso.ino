/**
 * @file ControlAcceso.ino
 * @brief Proyecto final de Arquitectura Computacional: control de acceso y confort térmico.
 *
 * Sistema de control de acceso para una empresa con Arduino Mega 2560:
 * - Cada usuario tiene su tarjeta RFID (con su nombre y rol grabados) y su clave.
 *   Primero se acerca la tarjeta y después se escribe la clave en el teclado.
 * - Son 3 usuarios con perfiles distintos: GERENTE, COORDINADOR y OPERARIO.
 *   Sus datos y claves se guardan en la EEPROM.
 * - Si el acceso es correcto se enciende el LED verde y suena el buzzer.
 * - Con 3 claves erradas: LED rojo, sonido y espera (bloqueo temporal).
 * - Cada perfil tiene una franja horaria (la hora se lleva con millis()).
 * - La clave se debe cambiar después de 4 usos y no se puede repetir.
 * - El sensor de efecto Hall vigila la puerta: si se abre sin permiso hay alarma.
 * - Se mide temperatura y humedad (DHT11) y luz (KY-018), se calcula el PMV
 *   (método de Fanger) y se enciende el ventilador con el relé cuando hace falta.
 * - Todo se muestra en el LCD 16x2 (con LiquidMenu en la pantalla de inicio).
 *
 * Programación: tareas con AsyncTaskLib y máquina de estados con StateMachineLib
 * (las dos de Luis Llamas).
 *
 * @author Miguel Meza y Brayan Juspian
 * @date Noviembre de 2026
 */

#include <SPI.h>
#include <MFRC522.h>
#include <Keypad.h>
#include <LiquidCrystal.h>
#include <LiquidMenu.h>
#include <EEPROM.h>
#include <DHT.h>
#include <Average.h>
#include <AsyncTaskLib.h>
#include <StateMachineLib.h>

// =====================================================================
// CONFIGURACIÓN
// =====================================================================

/** Poner en true para probar en el simulador Wokwi (usa DHT22 y tarjetas sin datos). */
#define SIMULACION_WOKWI false

// LCD 16x2
#define PIN_LCD_RS 22
#define PIN_LCD_EN 23
#define PIN_LCD_D4 24
#define PIN_LCD_D5 25
#define PIN_LCD_D6 26
#define PIN_LCD_D7 27

// Lector RFID RC522 (SCK=52, MOSI=51, MISO=50 en la Mega). Alimentar con 3.3V.
#define PIN_RFID_SS  53
#define PIN_RFID_RST 9

// LED RGB (cátodo común). El LED verde indica que se permite el ingreso.
#define PIN_LED_ROJO  6
#define PIN_LED_VERDE 7
#define PIN_LED_AZUL  8

#define PIN_BUZZER       10   // Buzzer pasivo
#define PIN_RELE         12   // Relé del ventilador
#define PIN_BOTON_SALIDA 2    // Botón de salida (con interrupción)
#define PIN_DHT          4    // Sensor DHT11
#define PIN_LUZ          A1   // Sensor de luz KY-018
#define PIN_HALL         A3   // Sensor de efecto Hall KY-035 (imán en la puerta)

#if SIMULACION_WOKWI
  #define TIPO_DHT DHT22       // Wokwi no tiene DHT11
  #define LUZ_INVERTIDA true   // En Wokwi la lectura baja con más luz
  #define HALL_REPOSO 512      // En Wokwi: potenciómetro en la mitad = sin imán
#else
  #define TIPO_DHT DHT11
  #define LUZ_INVERTIDA true   // Nuestro KY-018 marca más en la oscuridad
  #define HALL_REPOSO 590      // Lectura de nuestro KY-035 sin imán
#endif

// Sensor de la puerta: con el imán pegado (cualquier polo) la lectura se aleja más
// de HALL_UMBRAL = cerrada. Sin imán queda cerca de HALL_REPOSO = abierta.
#define HALL_UMBRAL 25
#define USAR_SENSOR_PUERTA true  // false si todavía no está montado

// Bloques de la tarjeta (los graba EscribirTarjeta.ino)
#define BLOQUE_NOMBRE 4
#define BLOQUE_ROL    8

// Reglas
#define CLAVE_MIN      4
#define CLAVE_MAX      8
#define MAX_INTENTOS   3
#define USOS_POR_CLAVE 4

// Tiempos en milisegundos
#define T_ABIERTO   5000UL   // Tiempo con el LED verde (acceso habilitado)
#define T_ERROR     2000UL   // Tiempo mostrando un error
#define T_CLAVE    15000UL   // Tiempo máximo para escribir la clave
#define T_BLOQUEO  30000UL   // Espera después de 3 intentos fallidos
#define T_ALARMA   20000UL   // Duración mínima de la alarma de intrusión
#define T_PUERTA   20000UL   // Tiempo máximo con la puerta abierta

// Confort térmico
#define PMV_UMBRAL     0.5   // PMV a partir del cual se enciende el ventilador
#define PMV_PERSONA    0.05  // El umbral baja un poco por cada persona dentro
#define PMV_UMBRAL_MIN 0.2
#define HUMEDAD_MAX    70.0

// =====================================================================
// OBJETOS DE LOS MÓDULOS
// =====================================================================

LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_EN, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);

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

MFRC522 rfid(PIN_RFID_SS, PIN_RFID_RST);
MFRC522::MIFARE_Key claveTarjeta;

DHT dht(PIN_DHT, TIPO_DHT);

// Librería matemática Average: guarda las últimas 10 lecturas y saca el promedio
Average<float> serieTemperatura(10);
Average<float> serieHumedad(10);
Average<float> serieLuz(10);

// =====================================================================
// USUARIOS (se guardan en la EEPROM)
// =====================================================================

/** Datos de un usuario. */
struct Usuario {
  char rol[13];            ///< GERENTE, COORDINADOR u OPERARIO
  char nombre[17];         ///< Nombre leído de su tarjeta
  byte uid[4];             ///< Número de su tarjeta
  bool tieneTarjeta;       ///< false hasta que se acerca su tarjeta por primera vez
  char clave[CLAVE_MAX + 1];
  char claveAnterior[CLAVE_MAX + 1];
  byte usos;               ///< Veces que se ha usado la clave actual
  int horaInicio;          ///< Inicio de su franja (minutos desde las 00:00)
  int horaFin;             ///< Fin de su franja
  float met;               ///< Actividad física del perfil (para el PMV)
  float clo;               ///< Ropa del perfil (para el PMV)
};

const byte NUM_USUARIOS = 3;
const byte MARCA_EEPROM = 77;   // Si la dirección 0 no tiene esta marca, la EEPROM está vacía
Usuario usuarios[NUM_USUARIOS];
int usuarioActual = -1;          // Usuario que acercó la tarjeta (-1 = ninguno)

// =====================================================================
// MÁQUINA DE ESTADOS
// =====================================================================

/** Estados del sistema (los que se muestran en el LCD). */
enum Estado {
  EST_IDLE,    // Esperando tarjeta
  EST_CLAVE,   // Escribiendo la clave
  EST_OPEN,    // Acceso permitido (LED verde)
  EST_ERR,     // Error
  EST_ALR,     // Alarma o bloqueo
  EST_CAMBIO   // Cambio obligatorio de clave
};

/** Entradas que hacen cambiar de estado. */
enum Entrada {
  SIN_ENTRADA,
  TARJETA_OK,
  TARJETA_MAL,
  CLAVE_OK,
  CLAVE_MAL,
  CAMBIAR_CLAVE,
  SALIDA,
  ALARMA
};

StateMachine maquina(6, 17);
Entrada input = SIN_ENTRADA;
bool tiempoVencido = false;      // Lo pone en true el temporizador del estado

// =====================================================================
// VARIABLES DEL PROGRAMA
// =====================================================================

char digitos[CLAVE_MAX + 1];     // Lo que se va escribiendo en el teclado
byte cantidadDigitos = 0;
char claveNueva[CLAVE_MAX + 1];  // Para el cambio de clave
bool confirmando = false;
byte intentos = 0;               // Claves erradas seguidas

const char *mensajeError = "";   // Motivo del error que se muestra en ERR
const char *causaAlarma = "";    // Motivo de la alarma que se muestra en ALR
bool esBloqueo = false;          // true si la alarma es por 3 intentos fallidos
bool esSalida = false;           // true si se abrió con el botón de salida

char aviso[17] = "";             // Mensaje corto que se muestra 2 segundos
unsigned long avisoHasta = 0;

bool puertaAbierta = false;
unsigned long inicioPuertaAbierta = 0;
volatile bool botonPresionado = false;

int personas = 0;                // Personas dentro de la empresa

float temperatura = 0;
float humedad = 0;
float luz = 0;
float pmv = 0;
bool ventiladorEncendido = false;
char textoVentilador[4] = "OFF";
float metActual = 1.2;           // Perfil térmico del último usuario que entró
float cloActual = 0.6;

long minutosBase = 0;            // Reloj con millis()
unsigned long msBase = 0;
char horaTexto[6] = "00:00";

int ultimoEstadoPantalla = -1;

// =====================================================================
// PANTALLAS DE INICIO CON LIQUIDMENU (A = siguiente, B = anterior,
// * = foco, C/D = funciones de la línea con foco)
// =====================================================================

LiquidLine lineaInicio1(0, 0, "IDLE   ", horaTexto);
LiquidLine lineaInicio2(0, 1, "Personas: ", personas, "  ");
LiquidScreen pantallaInicio(lineaInicio1, lineaInicio2);

LiquidLine lineaClima1(0, 0, "Temp: ", temperatura, " C  ");
LiquidLine lineaClima2(0, 1, "Humedad: ", humedad, " %  ");
LiquidScreen pantallaClima(lineaClima1, lineaClima2);

LiquidLine lineaConfort1(0, 0, "Luz: ", luz, " %  ");
LiquidLine lineaConfort2(0, 1, "PMV:", pmv, " FAN:", textoVentilador);
LiquidScreen pantallaConfort(lineaConfort1, lineaConfort2);

LiquidLine lineaHora1(0, 0, "Hora: ", horaTexto);
LiquidLine lineaHora2(0, 1, "*foco C:+h D:+m");
LiquidScreen pantallaHora(lineaHora1, lineaHora2);

LiquidMenu menu(lcd, pantallaInicio, pantallaClima, pantallaConfort, pantallaHora);

// =====================================================================
// TAREAS (AsyncTask)
// =====================================================================

void alTerminarTiempo();
void leerTeclado();
void leerTarjeta();
void revisarPuerta();
void medirAmbiente();
void actualizarPantalla();
void sonarAlarma();

AsyncTask temporizador(1000, false, alTerminarTiempo);   // Tiempo de cada estado
AsyncTask tareaTeclado(50, true, leerTeclado);
AsyncTask tareaTarjeta(200, true, leerTarjeta);
AsyncTask tareaPuerta(100, true, revisarPuerta);
AsyncTask tareaAmbiente(2000, true, medirAmbiente);
AsyncTask tareaPantalla(300, true, actualizarPantalla);
AsyncTask tareaAlarma(300, true, sonarAlarma);

// =====================================================================
// SETUP Y LOOP
// =====================================================================

void setup() {
  lcd.begin(16, 2);

  // Funciones de la línea de la hora (igual que el ejemplo del profe):
  // C llama la función 1 y D la función 2 de la línea con foco.
  lineaHora1.attach_function(1, sumarUnaHora);
  lineaHora1.attach_function(2, sumarUnMinuto);
  lcd.print("Control acceso");

  SPI.begin();
  rfid.PCD_Init();
  for (byte i = 0; i < 6; i++) claveTarjeta.keyByte[i] = 0xFF;

  dht.begin();

  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_RELE, OUTPUT);
  pinMode(PIN_BOTON_SALIDA, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BOTON_SALIDA), botonSalidaISR, FALLING);

  lineaClima1.set_decimalPlaces(1);
  lineaClima2.set_decimalPlaces(0);
  lineaConfort1.set_decimalPlaces(0);
  lineaConfort2.set_decimalPlaces(1);

  cargarUsuarios();
  horaDeCompilacion();
  configurarMaquina();
  maquina.SetState(EST_IDLE, false, true);

  tareaTeclado.Start();
  tareaTarjeta.Start();
  tareaPuerta.Start();
  tareaAmbiente.Start();
  tareaPantalla.Start();
}

void loop() {
  // Cada tarea se ejecuta cuando le toca
  tareaTeclado.Update();
  tareaTarjeta.Update();
  tareaPuerta.Update();
  tareaAmbiente.Update();
  tareaPantalla.Update();
  tareaAlarma.Update();
  temporizador.Update();

  // La máquina de estados revisa si con la entrada actual cambia de estado
  maquina.Update();
  input = SIN_ENTRADA;
}

// =====================================================================
// MÁQUINA DE ESTADOS: TRANSICIONES Y ACCIONES
// =====================================================================

/** @brief Define las transiciones y lo que se hace al entrar a cada estado. */
void configurarMaquina() {
  maquina.AddTransition(EST_IDLE, EST_CLAVE, []() { return input == TARJETA_OK; });
  maquina.AddTransition(EST_IDLE, EST_ERR,   []() { return input == TARJETA_MAL; });
  maquina.AddTransition(EST_IDLE, EST_OPEN,  []() { return input == SALIDA; });
  maquina.AddTransition(EST_IDLE, EST_ALR,   []() { return input == ALARMA; });

  maquina.AddTransition(EST_CLAVE, EST_OPEN,   []() { return input == CLAVE_OK; });
  maquina.AddTransition(EST_CLAVE, EST_CAMBIO, []() { return input == CAMBIAR_CLAVE; });
  maquina.AddTransition(EST_CLAVE, EST_ERR,    []() { return input == CLAVE_MAL; });
  maquina.AddTransition(EST_CLAVE, EST_ALR,    []() { return input == ALARMA; });
  maquina.AddTransition(EST_CLAVE, EST_IDLE,   []() { return tiempoVencido; });

  maquina.AddTransition(EST_CAMBIO, EST_OPEN, []() { return input == CLAVE_OK; });
  maquina.AddTransition(EST_CAMBIO, EST_ALR,  []() { return input == ALARMA; });
  maquina.AddTransition(EST_CAMBIO, EST_IDLE, []() { return tiempoVencido; });

  maquina.AddTransition(EST_OPEN, EST_IDLE, []() { return tiempoVencido && !puertaAbierta; });
  maquina.AddTransition(EST_OPEN, EST_ALR,  []() { return input == ALARMA; });

  maquina.AddTransition(EST_ERR, EST_IDLE, []() { return tiempoVencido; });
  maquina.AddTransition(EST_ERR, EST_ALR,  []() { return input == ALARMA; });

  maquina.AddTransition(EST_ALR, EST_IDLE, []() { return tiempoVencido && !puertaAbierta; });

  maquina.SetOnEntering(EST_IDLE, entrarIdle);
  maquina.SetOnEntering(EST_CLAVE, entrarClave);
  maquina.SetOnEntering(EST_OPEN, entrarOpen);
  maquina.SetOnEntering(EST_ERR, entrarErr);
  maquina.SetOnEntering(EST_ALR, entrarAlr);
  maquina.SetOnLeaving(EST_ALR, salirAlr);
  maquina.SetOnEntering(EST_CAMBIO, entrarCambio);
}

/** @brief Empieza a contar el tiempo del estado. */
void iniciarTiempo(unsigned long ms) {
  tiempoVencido = false;
  temporizador.SetIntervalMillis(ms);
  temporizador.Start();
}

/** @brief Se llama cuando se acaba el tiempo del estado. */
void alTerminarTiempo() {
  tiempoVencido = true;
}

void entrarIdle() {
  usuarioActual = -1;
  borrarDigitos();
  temporizador.Stop();
  tiempoVencido = false;
  ponerColor(false, false, false);
}

void entrarClave() {
  borrarDigitos();
  ponerColor(true, true, false);   // amarillo
  iniciarTiempo(T_CLAVE);
}

void entrarOpen() {
  ponerColor(false, true, false);  // verde: se permite el ingreso
  tone(PIN_BUZZER, 1000, 300);
  iniciarTiempo(T_ABIERTO);
  if (esSalida) {
    if (personas > 0) personas--;
  } else {
    personas++;
    metActual = usuarios[usuarioActual].met;   // el confort se ajusta a este usuario
    cloActual = usuarios[usuarioActual].clo;
  }
}

void entrarErr() {
  ponerColor(false, false, true);  // azul
  tone(PIN_BUZZER, 300, 500);
  iniciarTiempo(T_ERROR);
}

void entrarAlr() {
  if (esBloqueo) iniciarTiempo(T_BLOQUEO);
  else iniciarTiempo(T_ALARMA);
  tareaAlarma.Start();             // LED rojo titilando y sonido
}

void salirAlr() {
  tareaAlarma.Stop();
  noTone(PIN_BUZZER);
  intentos = 0;
}

void entrarCambio() {
  borrarDigitos();
  confirmando = false;
  ponerColor(true, false, true);   // magenta
  iniciarTiempo(T_CLAVE);
}

// =====================================================================
// TAREA: TECLADO
// =====================================================================

/** @brief Lee el teclado y hace lo que corresponde según el estado. */
void leerTeclado() {
  char tecla = teclado.getKey();
  if (!tecla) return;

  int estado = maquina.GetState();

  if (estado == EST_IDLE) {
    if (tecla == 'A') menu.next_screen();
    if (tecla == 'B') menu.previous_screen();
    if (tecla == 'C') menu.call_function(1);
    if (tecla == 'D') menu.call_function(2);
    if (tecla == '*') menu.switch_focus();
    return;
  }

  if (estado == EST_CLAVE || estado == EST_CAMBIO) {
    tone(PIN_BUZZER, 2000, 30);
    iniciarTiempo(T_CLAVE);        // cada tecla da más tiempo
    if (tecla == 'D') {
      tiempoVencido = true;        // cancelar
    } else if (tecla == '*') {
      borrarUltimoDigito();
    } else if (tecla == '#') {
      if (estado == EST_CLAVE) validarClave();
      else validarClaveNueva();
    } else if (tecla >= '0' && tecla <= '9') {
      agregarDigito(tecla);
    }
  }
}

void agregarDigito(char tecla) {
  if (cantidadDigitos < CLAVE_MAX) {
    digitos[cantidadDigitos] = tecla;
    cantidadDigitos++;
    digitos[cantidadDigitos] = '\0';
  }
}

void borrarUltimoDigito() {
  if (cantidadDigitos > 0) {
    cantidadDigitos--;
    digitos[cantidadDigitos] = '\0';
  }
}

void borrarDigitos() {
  cantidadDigitos = 0;
  digitos[0] = '\0';
}

/** @brief Revisa la clave escrita por el usuario que acercó la tarjeta. */
void validarClave() {
  if (cantidadDigitos < CLAVE_MIN) {
    mostrarAviso("Minimo 4 digitos");
    return;
  }

  if (strcmp(digitos, usuarios[usuarioActual].clave) != 0) {
    borrarDigitos();
    intentos++;
    if (intentos >= MAX_INTENTOS) {
      esBloqueo = true;
      causaAlarma = "Sist. bloqueado";
      input = ALARMA;
    } else {
      mensajeError = "Clave incorrecta";
      input = CLAVE_MAL;
    }
    return;
  }

  intentos = 0;
  if (!estaEnHorario(usuarioActual)) {
    mensajeError = "Fuera de horario";
    input = CLAVE_MAL;
  } else if (usuarios[usuarioActual].usos >= USOS_POR_CLAVE) {
    input = CAMBIAR_CLAVE;         // ya se usó 4 veces: hay que cambiarla
  } else {
    usuarios[usuarioActual].usos++;
    guardarUsuarios();
    esSalida = false;
    input = CLAVE_OK;
  }
}

/** @brief Cambio de clave: se escribe la nueva dos veces y no puede repetirse. */
void validarClaveNueva() {
  if (cantidadDigitos < CLAVE_MIN) {
    mostrarAviso("Minimo 4 digitos");
    return;
  }

  if (!confirmando) {
    if (strcmp(digitos, usuarios[usuarioActual].clave) == 0 ||
        strcmp(digitos, usuarios[usuarioActual].claveAnterior) == 0) {
      mostrarAviso("No repita claves");
    } else {
      strcpy(claveNueva, digitos);
      confirmando = true;
    }
    borrarDigitos();
    return;
  }

  if (strcmp(digitos, claveNueva) != 0) {
    mostrarAviso("No coinciden");
    confirmando = false;
    borrarDigitos();
    return;
  }

  strcpy(usuarios[usuarioActual].claveAnterior, usuarios[usuarioActual].clave);
  strcpy(usuarios[usuarioActual].clave, claveNueva);
  usuarios[usuarioActual].usos = 1;   // este ingreso ya cuenta como un uso
  guardarUsuarios();
  esSalida = false;
  input = CLAVE_OK;
}

// =====================================================================
// TAREA: TARJETA RFID
// =====================================================================

/** @brief Lee la tarjeta: nombre y rol grabados, y su número (UID). */
void leerTarjeta() {
  if (maquina.GetState() != EST_IDLE) return;
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  char nombre[17] = "";
  char rol[17] = "";
  bool leida = leerBloque(BLOQUE_NOMBRE, nombre) && leerBloque(BLOQUE_ROL, rol);
  if (!leida && SIMULACION_WOKWI) datosDeWokwi(nombre, rol);

  // Buscar el usuario que tiene ese rol
  usuarioActual = -1;
  for (int i = 0; i < NUM_USUARIOS; i++) {
    if (strcmp(rol, usuarios[i].rol) == 0) usuarioActual = i;
  }

  if (usuarioActual < 0) {
    mensajeError = "Tarjeta sin datos";
    input = TARJETA_MAL;
  } else if (!usuarios[usuarioActual].tieneTarjeta) {
    // Primera vez que se usa la tarjeta de este perfil: se registra su número
    for (byte i = 0; i < 4; i++) usuarios[usuarioActual].uid[i] = rfid.uid.uidByte[i];
    usuarios[usuarioActual].tieneTarjeta = true;
    strcpy(usuarios[usuarioActual].nombre, nombre);
    guardarUsuarios();
    input = TARJETA_OK;
  } else if (!mismaTarjeta(usuarios[usuarioActual].uid)) {
    mensajeError = "No autorizada";
    usuarioActual = -1;
    input = TARJETA_MAL;
  } else {
    strcpy(usuarios[usuarioActual].nombre, nombre);
    input = TARJETA_OK;
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

/** @brief Lee un bloque de 16 bytes de la tarjeta como texto. */
bool leerBloque(byte bloque, char *texto) {
  byte buffer[18];
  byte tam = sizeof(buffer);
  if (rfid.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, bloque, &claveTarjeta, &(rfid.uid)) != MFRC522::STATUS_OK) {
    return false;
  }
  if (rfid.MIFARE_Read(bloque, buffer, &tam) != MFRC522::STATUS_OK) {
    return false;
  }
  byte n = 0;
  while (n < 16 && buffer[n] != 0) {
    texto[n] = buffer[n];
    n++;
  }
  while (n > 0 && texto[n - 1] == ' ') n--;   // quitar espacios del final
  texto[n] = '\0';
  return n > 0;
}

/** @brief Compara la tarjeta que está en el lector con un número guardado. */
bool mismaTarjeta(byte uid[4]) {
  for (byte i = 0; i < 4; i++) {
    if (rfid.uid.uidByte[i] != uid[i]) return false;
  }
  return true;
}

/** @brief En Wokwi las tarjetas vienen vacías: se usan datos de ejemplo según la tarjeta. */
void datosDeWokwi(char *nombre, char *rol) {
  byte primero = rfid.uid.uidByte[0];
  if (primero == 0x01) { strcpy(nombre, "Ana");   strcpy(rol, "GERENTE"); }      // Blue Card
  if (primero == 0x11) { strcpy(nombre, "Luis");  strcpy(rol, "COORDINADOR"); }  // Green Card
  if (primero == 0x55) { strcpy(nombre, "Sofia"); strcpy(rol, "OPERARIO"); }     // Yellow Card
}

// =====================================================================
// TAREA: PUERTA Y BOTÓN DE SALIDA
// =====================================================================

/** @brief Interrupción del botón de salida: solo avisa que se presionó. */
void botonSalidaISR() {
  botonPresionado = true;
}

/** @brief Lee el sensor Hall: imán pegado = cerrada, imán lejos = abierta. */
bool leerSensorPuerta() {
  if (!USAR_SENSOR_PUERTA) return false;
  int desvio = abs(analogRead(PIN_HALL) - HALL_REPOSO);
  return desvio <= HALL_UMBRAL;   // true = abierta (no hay imán cerca)
}

/** @brief Vigila la puerta y el botón de salida. */
void revisarPuerta() {
  int estado = maquina.GetState();
  bool abierta = leerSensorPuerta();

  if (abierta && !puertaAbierta) {
    inicioPuertaAbierta = millis();
    if (estado != EST_OPEN && estado != EST_ALR) {
      esBloqueo = false;
      causaAlarma = "Intrusion!";
      input = ALARMA;              // se abrió sin permiso
    }
  }
  puertaAbierta = abierta;

  if (estado == EST_OPEN && puertaAbierta && millis() - inicioPuertaAbierta > T_PUERTA) {
    esBloqueo = false;
    causaAlarma = "Cierre la puerta";
    input = ALARMA;
  }

  static unsigned long ultimoBoton = 0;
  if (botonPresionado) {
    botonPresionado = false;
    if (estado == EST_IDLE && millis() - ultimoBoton > 300) {
      esSalida = true;
      input = SALIDA;
    }
    ultimoBoton = millis();
  }
}

// =====================================================================
// TAREA: AMBIENTE Y CONFORT TÉRMICO
// =====================================================================

/** @brief Lee los sensores, calcula el PMV y prende o apaga el ventilador. */
void medirAmbiente() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t) && !isnan(h)) {
    serieTemperatura.push(t);
    serieHumedad.push(h);
  }

  float porcentajeLuz = analogRead(PIN_LUZ) * 100.0 / 1023.0;
  if (LUZ_INVERTIDA) porcentajeLuz = 100.0 - porcentajeLuz;
  serieLuz.push(porcentajeLuz);

  temperatura = serieTemperatura.mean();
  humedad = serieHumedad.mean();
  luz = serieLuz.mean();
  if (serieTemperatura.getCount() == 0) return;   // todavía no hay lecturas del DHT11

  // Con más gente adentro el ventilador se prende antes
  float umbral = PMV_UMBRAL - PMV_PERSONA * personas;
  if (umbral < PMV_UMBRAL_MIN) umbral = PMV_UMBRAL_MIN;

  // Se decide con el aire quieto (0.1 m/s) para no depender del propio ventilador
  float pmvSinVentilador = calcularPMV(temperatura, humedad, 0.1, metActual, cloActual);
  if (pmvSinVentilador > umbral || humedad > HUMEDAD_MAX) {
    ventiladorEncendido = true;
  } else if (pmvSinVentilador < umbral - 0.3 && humedad < HUMEDAD_MAX - 5) {
    ventiladorEncendido = false;
  }
  digitalWrite(PIN_RELE, ventiladorEncendido ? HIGH : LOW);
  strcpy(textoVentilador, ventiladorEncendido ? "ON " : "OFF");

  // PMV con el aire que hay ahora (con ventilador el aire corre a 0.8 m/s)
  pmv = calcularPMV(temperatura, humedad, ventiladorEncendido ? 0.8 : 0.1, metActual, cloActual);
}

/**
 * @brief Calcula el PMV con el método de Fanger (fórmula de la norma ISO 7730).
 * @param ta  temperatura del aire en °C (también se usa como temperatura radiante)
 * @param rh  humedad relativa en %
 * @param vel velocidad del aire en m/s
 * @param met actividad física (met)
 * @param clo ropa (clo)
 * @return PMV: -3 frío, 0 neutro, +3 calor
 */
float calcularPMV(float ta, float rh, float vel, float met, float clo) {
  float tr = ta;
  float pa = rh * 10 * exp(16.6536 - 4030.183 / (ta + 235));   // presión de vapor de agua
  float icl = 0.155 * clo;                                      // aislamiento de la ropa
  float m = met * 58.15;                                        // metabolismo en W/m2
  float fcl;
  if (icl <= 0.078) fcl = 1 + 1.29 * icl;
  else fcl = 1.05 + 0.645 * icl;
  float hcf = 12.1 * sqrt(vel);
  float taa = ta + 273;
  float tra = tr + 273;

  // Se busca la temperatura de la ropa repitiendo el cálculo hasta que no cambie
  float tcla = taa + (35.5 - ta) / (3.5 * icl + 0.1);
  float p1 = icl * fcl;
  float p2 = p1 * 3.96;
  float p3 = p1 * 100;
  float p4 = p1 * taa;
  float p5 = 308.7 - 0.028 * m + p2 * pow(tra / 100, 4);
  float xn = tcla / 100;
  float xf = tcla / 50;
  float hc = hcf;
  int vueltas = 0;
  while (abs(xn - xf) > 0.00015 && vueltas < 150) {
    xf = (xf + xn) / 2;
    float hcn = 2.38 * pow(abs(100.0 * xf - taa), 0.25);
    if (hcf > hcn) hc = hcf;
    else hc = hcn;
    xn = (p5 + p4 * hc - p2 * pow(xf, 4)) / (100 + p3 * hc);
    vueltas++;
  }
  float tcl = 100 * xn - 273;

  // Pérdidas de calor del cuerpo
  float hl1 = 3.05 * 0.001 * (5733 - 6.99 * m - pa);   // por la piel
  float hl2 = 0;                                         // por sudor
  if (m > 58.15) hl2 = 0.42 * (m - 58.15);
  float hl3 = 1.7 * 0.00001 * m * (5867 - pa);           // al respirar (humedad)
  float hl4 = 0.0014 * m * (34 - ta);                    // al respirar (calor)
  float hl5 = 3.96 * fcl * (pow(xn, 4) - pow(tra / 100, 4));   // por radiación
  float hl6 = fcl * hc * (tcl - ta);                     // por convección

  float ts = 0.303 * exp(-0.036 * m) + 0.028;
  return ts * (m - hl1 - hl2 - hl3 - hl4 - hl5 - hl6);
}

// =====================================================================
// TAREA: PANTALLA LCD
// =====================================================================

/** @brief Muestra en el LCD la información del estado actual. */
void actualizarPantalla() {
  int estado = maquina.GetState();
  formatearHora(minutosActuales(), horaTexto);

  if (estado != ultimoEstadoPantalla) {
    lcd.clear();
    if (estado == EST_IDLE) menu.update();
    ultimoEstadoPantalla = estado;
  }

  char linea1[17];
  char linea2[17];
  char asteriscos[CLAVE_MAX + 1];
  for (byte i = 0; i < cantidadDigitos; i++) asteriscos[i] = '*';   // clave enmascarada
  asteriscos[cantidadDigitos] = '\0';
  int segundos = segundosRestantes();

  switch (estado) {
    case EST_IDLE:
      menu.softUpdate();
      return;

    case EST_CLAVE:
      snprintf(linea1, 17, "%-12.12s%3ds", usuarios[usuarioActual].nombre, segundos);
      snprintf(linea2, 17, "Clave: %s", asteriscos);
      break;

    case EST_CAMBIO:
      if (confirmando) snprintf(linea1, 17, "Repita clave%3ds", segundos);
      else snprintf(linea1, 17, "Clave nueva %3ds", segundos);
      snprintf(linea2, 17, "> %s", asteriscos);
      break;

    case EST_OPEN:
      if (tiempoVencido) {
        strcpy(linea1, "OPEN");
        strcpy(linea2, "Cierre la puerta");
      } else {
        snprintf(linea1, 17, "OPEN  Quedan %2ds", segundos);
        if (esSalida) strcpy(linea2, "Hasta luego");
        else snprintf(linea2, 17, "Hola %s", usuarios[usuarioActual].nombre);
      }
      break;

    case EST_ERR:
      if (mensajeError[0] == 'C') snprintf(linea1, 17, "ERR Intento %d/%d", intentos, MAX_INTENTOS);
      else strcpy(linea1, "ERR");
      strcpy(linea2, mensajeError);
      break;

    case EST_ALR:
      snprintf(linea1, 17, "ALR  Espere %3ds", segundos);
      strcpy(linea2, causaAlarma);
      break;
  }

  if (millis() < avisoHasta) strcpy(linea2, aviso);
  escribirLinea(0, linea1);
  escribirLinea(1, linea2);
}

/** @brief Escribe una línea completa del LCD (rellena con espacios). */
void escribirLinea(byte fila, const char *texto) {
  char linea[17];
  snprintf(linea, 17, "%-16s", texto);
  lcd.setCursor(0, fila);
  lcd.print(linea);
}

/** @brief Muestra un mensaje corto en la segunda línea durante 2 segundos. */
void mostrarAviso(const char *texto) {
  strncpy(aviso, texto, 16);
  aviso[16] = '\0';
  avisoHasta = millis() + 2000;
}

/** @brief Segundos que le quedan al estado actual. */
int segundosRestantes() {
  if (!temporizador.IsActive()) return 0;
  unsigned long pasado = temporizador.GetElapsedTime();   // en microsegundos
  if (pasado >= temporizador.Interval) return 0;
  return (temporizador.Interval - pasado) / 1000000UL + 1;
}

// =====================================================================
// TAREA: ALARMA (LED rojo titilando y sonido)
// =====================================================================

void sonarAlarma() {
  static bool encendido = false;
  encendido = !encendido;
  ponerColor(encendido, false, false);
  if (encendido) tone(PIN_BUZZER, 880, 250);
  else tone(PIN_BUZZER, 440, 250);
}

/** @brief Enciende el LED RGB con el color indicado. */
void ponerColor(bool rojo, bool verde, bool azul) {
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AZUL, azul);
}

// =====================================================================
// RELOJ CON MILLIS()
// =====================================================================

/** @brief Minutos desde las 00:00. */
int minutosActuales() {
  return (minutosBase + (millis() - msBase) / 60000UL) % 1440;
}

/** @brief Función 1 de la línea de la hora (tecla C). */
void sumarUnaHora() {
  ajustarHora(60);
}

/** @brief Función 2 de la línea de la hora (tecla D). */
void sumarUnMinuto() {
  ajustarHora(1);
}

/** @brief Suma minutos a la hora actual (desde la pantalla "Hora"). */
void ajustarHora(int minutosASumar) {
  minutosBase = (minutosActuales() + minutosASumar) % 1440;
  msBase = millis();
}

/** @brief Arranca el reloj con la hora en que se compiló el programa. */
void horaDeCompilacion() {
  int h = (__TIME__[0] - '0') * 10 + (__TIME__[1] - '0');
  int m = (__TIME__[3] - '0') * 10 + (__TIME__[4] - '0');
  minutosBase = h * 60 + m;
  msBase = millis();
}

/** @brief Escribe la hora como "HH:MM". */
void formatearHora(int minutos, char *texto) {
  sprintf(texto, "%02d:%02d", minutos / 60, minutos % 60);
}

/** @brief Indica si el usuario está dentro de su franja horaria. */
bool estaEnHorario(int u) {
  int ahora = minutosActuales();
  return ahora >= usuarios[u].horaInicio && ahora < usuarios[u].horaFin;
}

// =====================================================================
// EEPROM
// =====================================================================

/** @brief Carga los usuarios de la EEPROM (o crea los de fábrica si está vacía). */
void cargarUsuarios() {
  if (EEPROM.read(0) != MARCA_EEPROM) {
    crearUsuario(0, "GERENTE",     "1234", 6 * 60, 22 * 60, 1.0, 1.0);
    crearUsuario(1, "COORDINADOR", "2345", 7 * 60, 19 * 60, 1.2, 0.6);
    crearUsuario(2, "OPERARIO",    "3456", 6 * 60, 18 * 60, 1.6, 0.5);
    guardarUsuarios();
  } else {
    EEPROM.get(1, usuarios);
  }
}

void crearUsuario(int i, const char *rol, const char *clave, int inicio, int fin, float met, float clo) {
  strcpy(usuarios[i].rol, rol);
  strcpy(usuarios[i].nombre, rol);
  strcpy(usuarios[i].clave, clave);
  usuarios[i].claveAnterior[0] = '\0';
  usuarios[i].tieneTarjeta = false;
  usuarios[i].usos = 0;
  usuarios[i].horaInicio = inicio;
  usuarios[i].horaFin = fin;
  usuarios[i].met = met;
  usuarios[i].clo = clo;
}

void guardarUsuarios() {
  EEPROM.write(0, MARCA_EEPROM);
  EEPROM.put(1, usuarios);
}
