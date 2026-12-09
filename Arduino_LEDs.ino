#include <Arduino.h>

constexpr int redSignal = 2;
constexpr int greenSignal = 3;
constexpr int redLed = 10;
constexpr int greenLed = 9;
constexpr unsigned long startupFlashMs = 500;

void setup() {
  pinMode(redSignal, INPUT);
  pinMode(greenSignal, INPUT);
  pinMode(redLed, OUTPUT);
  pinMode(greenLed, OUTPUT);
  digitalWrite(greenLed, LOW);

  // Power-on test of the two LEDs.
  digitalWrite(redLed, HIGH);
  delay(startupFlashMs);
  digitalWrite(redLed, LOW);
  digitalWrite(greenLed, HIGH);
  delay(startupFlashMs);
  digitalWrite(greenLed, LOW);
}

void loop() {
  const bool red = digitalRead(redSignal) == HIGH;
  const bool green = digitalRead(greenSignal) == HIGH;

  digitalWrite(redLed, red && !green ? HIGH : LOW);
  digitalWrite(greenLed, green && !red ? HIGH : LOW);
}
