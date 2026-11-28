constexpr uint8_t buzzerPin = 22;
constexpr unsigned long phaseMs = 500;

void setup() {
  pinMode(buzzerPin, OUTPUT);
}

void loop() {
  digitalWrite(buzzerPin, HIGH);
  delay(phaseMs);
  digitalWrite(buzzerPin, LOW);
  delay(phaseMs);
}
