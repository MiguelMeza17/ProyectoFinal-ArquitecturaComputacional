/**
 * Prueba 7: pantalla LCD + sensor DHT11 + relé del ventilador.
 * Mismos pines que ControlAcceso:
 *   LCD: RS=22, E=23, D4..D7 = 24..27
 *   DHT11: DATA=4 - Relé: IN=12
 * Cada 2 segundos lee temperatura y humedad. Si la humedad pasa de 70 %
 * (como en el proyecto) o la temperatura de 32 C, prende el ventilador.
 * Para probarlo basta con soplar sobre el sensor.
 */
#include <LiquidCrystal.h>
#include <DHT.h>

#define PIN_DHT  4
#define PIN_RELE 12

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);
DHT dht(PIN_DHT, DHT11);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  pinMode(PIN_RELE, OUTPUT);
  dht.begin();
  lcd.print("Prueba DHT + FAN");
}

void loop() {
  delay(2000);   // el DHT11 necesita unos 2 segundos entre lecturas
  float temperatura = dht.readTemperature();
  float humedad = dht.readHumidity();

  if (isnan(temperatura) || isnan(humedad)) {
    lcd.clear();
    lcd.print("Error DHT11");
    Serial.println("Error leyendo el DHT11");
    digitalWrite(PIN_RELE, LOW);
    return;
  }

  bool ventilador = (humedad > 70 || temperatura > 32);
  digitalWrite(PIN_RELE, ventilador ? HIGH : LOW);

  lcd.clear();
  lcd.print("T:");
  lcd.print(temperatura, 1);
  lcd.print("C H:");
  lcd.print(humedad, 0);
  lcd.print("%");
  lcd.setCursor(0, 1);
  lcd.print(ventilador ? "FAN: ON" : "FAN: OFF");

  Serial.print("T=");
  Serial.print(temperatura, 1);
  Serial.print(" C  H=");
  Serial.print(humedad, 0);
  Serial.print(" %  FAN ");
  Serial.println(ventilador ? "ON" : "OFF");
}
