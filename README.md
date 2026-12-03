# Control de acceso y confort térmico — Arduino Mega 2560

Proyecto final de **Arquitectura Computacional** (Parte 3: microcontroladores), Universidad del Cauca, 2026.

**Integrantes:** Miguel Meza · Brayan Juspian

Cerradura inteligente para una empresa: cada usuario se identifica con su **tarjeta RFID** (nombre y rol
grabados en la tarjeta) y luego con su **clave** en el teclado. Hay 3 perfiles (GERENTE, COORDINADOR y
OPERARIO) guardados en la **EEPROM**, cada uno con su franja horaria y sus condiciones térmicas (met/clo).
El sistema vigila la puerta con un sensor de **efecto Hall**, da alarma por intrusión o por 3 claves erradas,
mide temperatura, humedad (DHT11) y luz (KY-018), calcula el **PMV de Fanger** y enciende el ventilador
cuando hace falta. Está organizado en **tareas (AsyncTaskLib)** y una **máquina de estados (StateMachineLib)**.

Simulación en Wokwi: https://wokwi.com/projects/481044565388451841

## Carpetas

| Carpeta | Contenido |
|---|---|
| `ControlAcceso/` | Programa final (`ControlAcceso.ino`), su README con conexiones y uso, y el `Doxyfile` |
| `EscribirTarjeta/` | Graba nombre, apellido, cédula, rol y horario en una tarjeta MIFARE 1K |
| `LeerTarjeta/` | Lee la tarjeta y decide el acceso según la hora (actividad del 9 de noviembre) |
| `Pruebas/` | Programas cortos con los que se probó cada componente en el montaje real (P0 a P14) |
| `Wokwi/` | Los mismos archivos que usa el proyecto de Wokwi (sketch, diagram.json, librerías) |

## Compilar

```
arduino-cli compile --fqbn arduino:avr:mega ControlAcceso
```

Librerías: Keypad, LiquidCrystal, LiquidMenu, MFRC522, AsyncTaskLib, StateMachineLib,
DHT sensor library (+ Adafruit Unified Sensor) y Average.

## Documentación

```
cd ControlAcceso
doxygen Doxyfile
```
