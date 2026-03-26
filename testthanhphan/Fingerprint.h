#include <Adafruit_Fingerprint.h>
#include <HardwareSerial.h>
//kết nối cảm biến vân tay qua uart
class Fingerprint {
private:
  //dùng uart số 2 của esp32
  HardwareSerial mySerial;
  //object của thư viện adafruit để điều khiển sensor
  Adafruit_Fingerprint finger;
  //đánh dấu đã chụp ảnh vân tay lần 1
  boolean firstImageSet = false;

public:
  //dùng UART2(ESP32 có 3 uart), truyền serial vào thư viện fingerprint
  Fingerprint()
    : mySerial(2), finger(&mySerial) {}

  //rx = gpio16, tx = gpio17??
  void begin() {
    mySerial.begin(57600, SERIAL_8N1, 16, 17);
    finger.begin(57600);
  }

  uint8_t getFingerprintIDez() {
    //chụp ảnh vân tay
    uint8_t p = finger.getImage();
    if (p != FINGERPRINT_OK)
      return p;
    //convert ảnh thành dữ liệu số
    p = finger.image2Tz();
    if (p != FINGERPRINT_OK)
      return p;
    //tìm trong database
    p = finger.fingerFastSearch();
    return p;
  }

  //lấy ảnh đầu tiên
  uint8_t getFirstImage() {
    uint8_t p = finger.getImage();

    if (p != FINGERPRINT_OK) {
      return p;
    }

    //lưu vào buffer 1
    p = finger.image2Tz(1);
    if (p != FINGERPRINT_OK) {
      return p;
    }

    firstImageSet = true;
    
    return p;
  }

  //lấy ảnh thứ 2
  uint8_t addFinger() {

    uint8_t p;

    p = finger.getImage();
    if (p != FINGERPRINT_OK) {
      return p;
    }
    // lưu vào buffer 2
    p = finger.image2Tz(2);
    if (p != FINGERPRINT_OK) {
      return p;
    }
    //so sánh 2 ảnh, nếu giống -> tạo model
    p = finger.createModel();
    if (p != FINGERPRINT_OK) {
      return p;
    }

    //lưu vào bộ nhớ id = số lượng hiện tại + 1
    finger.getTemplateCount();
    p = finger.storeModel(finger.templateCount + 1);
    if (p != FINGERPRINT_OK) {
      return p;
    }
    
    return p;
  }

//kiểm tra sensor có kết nối ok không
  boolean verifyPassword() {
    return finger.verifyPassword();
  }

  //kiểm tra trạng thái ngón tay true: nhấc tay ra, false: vẫn đang đặt tay
  boolean isFingerReleased() {
    return finger.getImage() == FINGERPRINT_NOFINGER;
  }

//đã chụp ảnh lần 1 chưa
  boolean hadFirstImage() {
    return firstImageSet;
  }
//reset trạng thái
  void resetHadFirstImage(){
    firstImageSet = false;
  }
//bộ nhớ tối đa 127 vân tay
  boolean isFullData() {
    finger.getTemplateCount();
    return finger.templateCount == 127;
  }
//xóa toàn bộ vân tay
  void emptyDatabase() {
    finger.emptyDatabase();
  }
};
