class Ultrasonic {
private:
  byte trigPin;
  byte echoPin;

public:
  Ultrasonic(byte trigPin, byte echoPin)
    : trigPin(trigPin), echoPin(echoPin) {}

  void begin() {
    pinMode(trigPin, OUTPUT);
    pinMode(echoPin, INPUT);
  }

  bool checkObstacle() {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    unsigned long duration = pulseIn(echoPin, HIGH, 30000);
    if (duration == 0) {
      return false;
    }

    long distance = 0.01723 * duration;
    return distance < 15;
  }
};
