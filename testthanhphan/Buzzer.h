//dùng PWM (Pulse Width Modulation) để tạo tần số
class Buzzer {
private:
  //chân nối với buzzer
  byte buzzerPin;
  //kênh pwm (esp32 có nhiều kênh)
  const int buzzerChannel = 3;
  //độ phân giải pwm(8 bit)(giá trị từ 0-255)
  const int buzzerResolution = 8;

  void playTone(int frequency, int duration) {
    //tạo sóng pwm với tần số hz
    ledcWriteTone(buzzerPin, frequency);
    //bật âm lượng tối đa
    ledcWrite(buzzerPin, 255);
    delay(duration);
    //tắt
    stopTone();
  }

  //tắt âm thanh
  void stopTone() {
    ledcWrite(buzzerPin, 0);
  }

public:
  Buzzer(byte buzzerPin)
    : buzzerPin(buzzerPin) {}

  void begin() {
    //gắn pwm vào chân, tần số mặc định là 2000, độ phân giải là 8 bit
    ledcAttach(buzzerPin, 2000, buzzerResolution);
  }

  void beep() {
    //kêu 1 tiếng ngắn 1500 hz trong 100ms
    playTone(1500, 100);
  }

  void success() {
    playTone(1200, 100);
    delay(120);
    playTone(1500, 100);
    delay(120);
    playTone(1800, 100);
    delay(120);
    stopTone();
  }

  void failure() {
    playTone(900, 150);
    delay(200);
    playTone(400, 300);
    delay(350);
    stopTone();
  }

  void sos() {
    for (int i = 500; i < 1800; i += 10) {
      playTone(i, 10);
    }
    stopTone();
  }
};