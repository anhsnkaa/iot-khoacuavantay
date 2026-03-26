class Ultrasonic {
private:
  //chân phát sóng siêu âm
  byte trigPin;
  //chân nhận tín hiệu phản hồi
  byte echoPin;

public:
  //gán chân khi tạo object
  Ultrasonic(byte trigPin, byte echoPin)
    : trigPin(trigPin), echoPin(echoPin) {}

  void begin() {
    //trig phát sóng output
    pinMode(trigPin, OUTPUT);
    //echo input nhận tín hiệu
    pinMode(echoPin, INPUT);
  }

  bool checkObstacle() {
    //tạo xung 10 micro giây để kích hoạt cảm biến
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    //đọc tín hiệu phản hồi 
    unsigned long duration = pulseIn(echoPin, HIGH, 30000);
    //không nhận được tín hiệu
    if (duration == 0) {
      return false;
    }
    //công thức: vận tốc âm thanh: 343m/s - > 0,0343cm/muy giây(cả đi + về) -> chia 2 = 0.01723
    long distance = 0.01723 * duration;
    //nếu khoảng cách < 15 => có vật cản
    return distance < 15;
  }
};
