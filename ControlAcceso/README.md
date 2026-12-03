# Control de acceso y confort térmico (Arduino Mega 2560)

Proyecto final de Arquitectura Computacional (Parte 3 - Microcontroladores).
Todo el programa está en un solo archivo: `ControlAcceso.ino`.

Simulación en Wokwi: https://wokwi.com/projects/481044565388451841
(la carpeta `../Wokwi/` tiene los mismos archivos por si hay que volver a subirlo).

## Conexiones

| Elemento | Pin del módulo | Pin de la Mega |
|---|---|---|
| LCD 16x2 | RS, E, D4, D5, D6, D7 | 22, 23, 24, 25, 26, 27 (V0 al potenciómetro, RW a GND) |
| Teclado 4x4 | Filas 1-4 / Columnas 1-4 | 30, 32, 34, 36 / 38, 40, 42, 44 |
| RFID RC522 | SDA, SCK, MOSI, MISO, RST | 53, 52, 51, 50, 9 — **3.3V** |
| LED RGB (cátodo común) | R, G, B | 6, 7, 8 (220 Ω cada una) |
| Buzzer pasivo | + | 10 |
| Relé del ventilador | IN | 12 |
| Botón de salida | — | 2 y GND |
| DHT11 | DATA | 4 |
| KY-018 luz | S | A1 |
| KY-035 Hall (puerta) | S | A3, con un imán en la puerta |

## Librerías

Keypad, LiquidCrystal, LiquidMenu, MFRC522, AsyncTaskLib, StateMachineLib,
DHT sensor library (+ Adafruit Unified Sensor) y Average
(https://github.com/MajenkoLibraries/Average, se copia en `Documentos/Arduino/libraries`).

## Antes de usarlo

1. Grabar las 3 tarjetas con `EscribirTarjeta.ino`, una por perfil, con el rol
   **GERENTE**, **COORDINADOR** u **OPERARIO** (en mayúsculas).
2. Subir `ControlAcceso.ino`. La primera vez que se acerca cada tarjeta queda registrada
   para su perfil; otra tarjeta con el mismo rol ya no sirve.

## Uso

| Perfil | Clave inicial | Horario |
|---|---|---|
| GERENTE | 1234 | 06:00 - 22:00 |
| COORDINADOR | 2345 | 07:00 - 19:00 |
| OPERARIO | 3456 | 06:00 - 18:00 |

- **Entrar:** acercar la tarjeta y escribir la clave (`*` borra, `#` confirma, `D` cancela).
  Si es correcta: LED verde y sonido.
- **3 claves erradas:** LED rojo, sonido y 30 s de espera.
- **Después de 4 usos** se pide una clave nueva (dos veces); no puede ser la actual ni la anterior.
- **Salir:** botón de salida.
- **Pantalla de inicio (LiquidMenu):** `A` siguiente, `B` anterior: Inicio, Clima, Confort y Hora.
  En la pantalla Hora: `C` suma 1 hora y `D` suma 1 minuto.
- **Puerta:** si se abre sin permiso hay alarma de intrusión; si queda abierta más de 20 s, alarma.
- **Confort:** se calcula el PMV con la temperatura y la humedad (promedio de las últimas
  10 lecturas) y el perfil del último usuario que entró; si pasa el umbral se enciende el ventilador.

## Ajustes

Al inicio del `.ino`: `HALL_REPOSO` y `HALL_UMBRAL` (sensor de puerta: imán pegado = cerrada, imán lejos = abierta),
`USAR_SENSOR_PUERTA` (false si aún no está montado) y `LUZ_INVERTIDA`.
