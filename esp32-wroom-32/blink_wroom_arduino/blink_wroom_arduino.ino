// Blink de prueba para ESP-WROOM-32 (GPIO2 = LED integrado habitual).
// Compilado con Arduino IDE / arduino-cli, FQBN esp32:esp32:esp32.
void setup() {
  pinMode(2, OUTPUT);
}

void loop() {
  digitalWrite(2, HIGH);
  delay(1000);
  digitalWrite(2, LOW);
  delay(1000);
}
