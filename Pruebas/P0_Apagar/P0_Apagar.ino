/**
 * Deja todo apagado: ventilador (relé), LED RGB y buzzer.
 */
void setup() {
  pinMode(12, OUTPUT);   // relé
  digitalWrite(12, LOW);
  for (byte pin = 6; pin <= 8; pin++) {   // LED RGB
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  pinMode(10, OUTPUT);   // buzzer
  digitalWrite(10, LOW);
}

void loop() {
}
