#define BLYNK_TEMPLATE_ID "TMPL6GfrTodx4"
#define BLYNK_TEMPLATE_NAME "Smart Door"
#define BLYNK_AUTH_TOKEN "PggxEz80qdXQZYEQZouzJK8G4efXlfCp"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Preferences.h>
#include "LCD.h"
#include "Ultrasonic.h"
#include "Buzzer.h"
#include "Fingerprint.h"
#include "Door.h"
#include <Keypad.h>

char ssid[] = "Holi";
char pass[] = "holi58206";

#define VPIN_OPEN_DOOR          V0
#define VPIN_CLEAR_FINGERPRINT  V1
#define VPIN_STOP_SOS           V2
#define VPIN_SHOW_PASSWORD      V3
#define VPIN_CHANGE_PASSWORD    V4
#define VPIN_ADD_FINGERPRINT    V5
#define VPIN_STATE              V6
#define BLYNK_EVENT_SOS         "sos"

// ======================= LCD =======================
//lcd 1602
//SCL connect to pin 22 in ESP32 (SCL pin)
//SDA connect to pin 21 in ESP32 (SDA pin)
LCD lcd;

// ======================= KEYPAD =======================
char keys[4][3] = {
  { '1', '2', '3' },
  { '4', '5', '6' },
  { '7', '8', '9' },
  { '*', '0', '#' }
};

#define KEYPAD_R1_PIN 13
#define KEYPAD_R2_PIN 12
#define KEYPAD_R3_PIN 14
#define KEYPAD_R4_PIN 27
#define KEYPAD_C1_PIN 26
#define KEYPAD_C2_PIN 25
#define KEYPAD_C3_PIN 33

byte rowPins[4] = { KEYPAD_R1_PIN, KEYPAD_R2_PIN, KEYPAD_R3_PIN, KEYPAD_R4_PIN };
byte colPins[3] = { KEYPAD_C1_PIN, KEYPAD_C2_PIN, KEYPAD_C3_PIN };
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, 4, 3);

// ======================= DOOR =======================
#define DOOR_PIN 32
Door door(DOOR_PIN);

// ======================= ULTRASONIC =======================
#define TRIG_PIN 18
#define ECHO_PIN 19
Ultrasonic ultrasonic(TRIG_PIN, ECHO_PIN);

// ======================= BUZZER =======================
#define BUZZER_PIN 5
Buzzer buzzer(BUZZER_PIN);

// ======================= FINGERPRINT =======================
Fingerprint fingerprint;
Preferences preferences;

// ======================= STATES =======================
#define LOCK_STATE 1
#define UNLOCK_STATE 2
#define ADD_FINGERPRINT_STATE 3
#define CHANGE_PASSWORD_STATE 4
#define SOS_STATE 5

byte state = LOCK_STATE;
byte oldState = 0;

// ======================= TIMEOUT =======================
#define UNLOCK_TIMEOUT 5
#define CHANGE_PASSWORD_TIMEOUT 10
#define ADD_FINGERPRINT_TIMEOUT 10
#define WAIT_TIMEOUT 15
#define SOS_TIMEOUT 30
#define LCD_IDLE_TIMEOUT 15
#define FINGERPRINT_LOCK_COOLDOWN 1500

unsigned long expirationTime = 0;
bool waitFingerRelease = false;
bool unlockedByFingerprint = false;
bool fingerprintAvailable = false;
unsigned long fingerprintCooldownUntil = 0;
unsigned long lastPresenceTime = 0;
unsigned long lastUltrasonicReadAt = 0;
bool obstacleDetected = false;
bool lcdSleeping = false;

// ======================= PASSWORD =======================
String password = "0000";
String inputPassword = "";
String inputChangePassword = "";
const String code = "****";
const char *PASSWORD_NAMESPACE = "doorlock";
const char *PASSWORD_KEY = "password";

byte fingerprintAttempt = 0;
byte passwordAttempt = 0;

#define MAX_ATTEMPT_PASSWORD 5
#define MAX_ATTEMPT_FINGER 3

// ======================================================

bool isCloudReady() {
  return WiFi.status() == WL_CONNECTED && Blynk.connected();
}

void updateFingerReleaseGuard() {
  if (!fingerprintAvailable) {
    waitFingerRelease = false;
    return;
  }

  if (waitFingerRelease && fingerprint.isFingerReleased()) {
    waitFingerRelease = false;
  }
}

void refreshObstacleStatus() {
  if (millis() - lastUltrasonicReadAt < 150) return;

  lastUltrasonicReadAt = millis();
  obstacleDetected = ultrasonic.checkObstacle();

  if (obstacleDetected) {
    lastPresenceTime = millis();
  }
}

void wakeLCD() {
  if (!lcdSleeping) return;

  lcd.turnOn();
  lcdSleeping = false;
}

void keepLCDAwake() {
  wakeLCD();
  lastPresenceTime = millis();
}

void sleepLCD() {
  if (lcdSleeping) return;

  lcd.turnOff();
  lcdSleeping = true;
}

void syncLCDWithPresence() {
  if (state != LOCK_STATE) {
    keepLCDAwake();
    return;
  }

  if (obstacleDetected) {
    bool wasSleeping = lcdSleeping;
    wakeLCD();
    if (wasSleeping) {
      displayPassword();
    }
    return;
  }

  if (millis() - lastPresenceTime >= LCD_IDLE_TIMEOUT * 1000UL) {
    sleepLCD();
  }
}

void sendStateToBlynk(String msg) {
  if (isCloudReady()) {
    Blynk.virtualWrite(VPIN_STATE, msg);
  }
}

void sendEventToBlynk(String eventName, String msg) {
  if (isCloudReady()) {
    Blynk.logEvent(eventName, msg);
  }
}

void loadPassword() {
  preferences.begin(PASSWORD_NAMESPACE, false);
  password = preferences.getString(PASSWORD_KEY, "0000");
}

void savePassword(const String &newPassword) {
  password = newPassword;
  preferences.putString(PASSWORD_KEY, password);
}

void resetBlynkButtons() {
  if (!isCloudReady()) return;

  Blynk.virtualWrite(VPIN_OPEN_DOOR, 0);
  Blynk.virtualWrite(VPIN_CLEAR_FINGERPRINT, 0);
  Blynk.virtualWrite(VPIN_STOP_SOS, 0);
  Blynk.virtualWrite(VPIN_SHOW_PASSWORD, 0);
  Blynk.virtualWrite(VPIN_CHANGE_PASSWORD, 0);
  Blynk.virtualWrite(VPIN_ADD_FINGERPRINT, 0);
}

void connectWiFiAndBlynk() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Blynk.config(BLYNK_AUTH_TOKEN);
  Serial.println("Khoi dong offline-first");
  Serial.println("Keypad san sang, WiFi/Blynk se tu reconnect");
}

void reconnectBlynkIfNeeded() {
  static unsigned long lastWiFiTry = 0;
  static unsigned long lastBlynkTry = 0;
  static wl_status_t lastWiFiStatus = WL_IDLE_STATUS;
  static bool wasBlynkConnected = false;

  wl_status_t wifiStatus = WiFi.status();

  if (wifiStatus != lastWiFiStatus) {
    if (wifiStatus == WL_CONNECTED) {
      Serial.println("WiFi OK");
      Serial.print("IP: ");
      Serial.println(WiFi.localIP());
    } else {
      Serial.println("WiFi offline, keypad van hoat dong");
    }

    lastWiFiStatus = wifiStatus;
  }

  if (wifiStatus != WL_CONNECTED) {
    if (millis() - lastWiFiTry > 5000) {
      lastWiFiTry = millis();
      Serial.println("Dang reconnect WiFi...");
      WiFi.disconnect();
      WiFi.begin(ssid, pass);
    }
    return;
  }

  if (!Blynk.connected()) {
    if (millis() - lastBlynkTry > 3000) {
      lastBlynkTry = millis();
      Serial.println("Dang reconnect Blynk...");
      Blynk.connect(500);
    }
  } else if (!wasBlynkConnected) {
    Serial.println("Blynk OK");
  }

  wasBlynkConnected = Blynk.connected();
}

void sendTimeoutBlynk() {
  if (!isCloudReady()) return;
  if (expirationTime == 0) return;

  unsigned long timeLeft = 0;
  if (millis() < expirationTime) {
    timeLeft = (expirationTime - millis()) / 1000;
  }

  String message;
  switch (state) {
    case UNLOCK_STATE:
      message = "Unlock " + String(timeLeft) + "s";
      break;
    case ADD_FINGERPRINT_STATE:
      message = "Add finger " + String(timeLeft) + "s";
      break;
    case CHANGE_PASSWORD_STATE:
      message = "Change pass " + String(timeLeft) + "s";
      break;
    default:
      return;
  }

  Blynk.virtualWrite(VPIN_STATE, message);
}

// ======================= BLYNK INPUT =======================

BLYNK_WRITE(VPIN_OPEN_DOOR) {
  int value = param.asInt();

  if (value == 1 && state == LOCK_STATE) {
    Serial.println("Mo cua tu app");
    buzzer.success();
    lcd.display("Blynk opened", "Welcome back", 1);
    state = UNLOCK_STATE;
  }

  if (value == 1) {
    Blynk.virtualWrite(VPIN_OPEN_DOOR, 0);
  }
}

void checkFingerprintAvailability() {
  const byte maxRetries = 3;
  fingerprintAvailable = false;

  for (byte attempt = 0; attempt < maxRetries; attempt++) {
    if (fingerprint.verifyPassword()) {
      fingerprintAvailable = true;
      return;
    }

    buzzer.failure();
    lcd.display("Finger error", "Retry...", 1);
  }

  lcd.display("Finger error", "Password only", 1);
  sendStateToBlynk("Fingerprint offline");
}

BLYNK_WRITE(VPIN_CLEAR_FINGERPRINT) {
  int value = param.asInt();

  if (value == 1) {
    if (fingerprintAvailable) {
      Serial.println("Xoa database van tay");
      fingerprint.emptyDatabase();
      buzzer.success();
      sendEventToBlynk("notification", "Cleared fingerprint database");
    } else {
      buzzer.failure();
      sendEventToBlynk("notification", "Fingerprint sensor unavailable");
    }

    Blynk.virtualWrite(VPIN_CLEAR_FINGERPRINT, 0);
  }
}

BLYNK_WRITE(VPIN_STOP_SOS) {
  int value = param.asInt();

  if (value == 1 && state == SOS_STATE) {
    Serial.println("Tat SOS tu app");
    state = LOCK_STATE;
    sendEventToBlynk("notification", "SOS stopped");
  }

  if (value == 1) {
    Blynk.virtualWrite(VPIN_STOP_SOS, 0);
  }
}

BLYNK_WRITE(VPIN_SHOW_PASSWORD) {
  int value = param.asInt();

  if (value == 1) {
    Serial.println("Gui password len Blynk");
    sendEventToBlynk("notification", "Your password is " + password);
    Blynk.virtualWrite(VPIN_SHOW_PASSWORD, 0);
  }
}

BLYNK_WRITE(VPIN_CHANGE_PASSWORD) {
  int value = param.asInt();

  if (value == 1 && state == UNLOCK_STATE) {
    Serial.println("Doi mat khau tu app");
    state = CHANGE_PASSWORD_STATE;
  }

  if (value == 1) {
    Blynk.virtualWrite(VPIN_CHANGE_PASSWORD, 0);
  }
}

BLYNK_WRITE(VPIN_ADD_FINGERPRINT) {
  int value = param.asInt();

  if (value == 1 && state == UNLOCK_STATE) {
    if (fingerprintAvailable) {
      Serial.println("Them van tay tu app");
      state = ADD_FINGERPRINT_STATE;
    } else {
      buzzer.failure();
      sendEventToBlynk("notification", "Fingerprint sensor unavailable");
    }
  }

  if (value == 1) {
    Blynk.virtualWrite(VPIN_ADD_FINGERPRINT, 0);
  }
}

void setup() {
  //115200 là tốc độ truyền dữ liệu
  Serial.begin(115200);
  //khởi tạo màn hình lcd
  lcd.begin();
  //khởi tạo servo
  door.begin();
  //khởi tạo cảm biến siêu âm
  ultrasonic.begin();
  //khởi tạo để phát âm báo
  buzzer.begin();
  //khởi tạo cảm biến vân tay
  fingerprint.begin();
  //nạp mật khẩu đã lưu
  loadPassword();
  //kiểm tra cảm biến vân tay
  checkFingerprintAvailability();
  //kết nối wifi và blynk
  connectWiFiAndBlynk();
  //lưu thời điểm bắt đầu, millis là số mili giây từ lúc board khởi động
  lastPresenceTime = millis();
  //khởi tạo trạng thái ban đầu là khóa
  state = LOCK_STATE;
  //lưu trạng thái cũ, so sánh trạng thái có thay đổi không,
  //tránh cập nhật lcd blynk cửa quá nhiều lần,
  //nếu state!=oldstate thì mới xử lý đổi trạng thái 
  oldState = 0;
}

void loop() {
  reconnectBlynkIfNeeded();
  updateFingerReleaseGuard();
  refreshObstacleStatus();
  syncLCDWithPresence();

  if (isCloudReady()) {
    Blynk.run();
  }

  handleStateChange();
  sendTimeoutBlynk();
  updateTimeOutWhenObstacle();
  checkTimeOut();
  readUserInput();
}

// ======================= STATE HANDLER =======================

void handleStateChange() {
  if (oldState == state) return;

  switch (state) {
    case LOCK_STATE:
      lockState();
      break;

    case UNLOCK_STATE:
      unlockState();
      break;

    case ADD_FINGERPRINT_STATE:
      addFingerprintState();
      break;

    case CHANGE_PASSWORD_STATE:
      changePasswordState();
      break;

    case SOS_STATE:
      SOS_State();
      break;
  }

  oldState = state;
}

void lockState() {
  keepLCDAwake();
  door.lock();
  fingerprintCooldownUntil = millis() + FINGERPRINT_LOCK_COOLDOWN;

  if (!fingerprintAvailable) {
    waitFingerRelease = false;
    unlockedByFingerprint = false;
  }

  if (unlockedByFingerprint) {
    waitFingerRelease = true;
    unlockedByFingerprint = false;
  } else {
    waitFingerRelease = false;
  }

  expirationTime = 0;
  inputPassword = "";
  displayPassword();
  sendStateToBlynk("Locked");
}

void unlockState() {
  keepLCDAwake();
  door.unlock();
  setTimeOut(UNLOCK_TIMEOUT);
  passwordAttempt = 0;
  fingerprintAttempt = 0;
  lcd.display("Welcome back", 1);
  sendStateToBlynk("Unlocked");
}

void addFingerprintState() {
  keepLCDAwake();
  if (!fingerprintAvailable) {
    buzzer.failure();
    lcd.display("Finger error", "Unavailable", 1);
    sendStateToBlynk("Fingerprint unavailable");
    state = UNLOCK_STATE;
    return;
  }

  if (fingerprint.isFullData()) {
    buzzer.failure();
    lcd.display("Fingerprint DB", "is full", 1);
    sendStateToBlynk("Fingerprint DB full");
    state = UNLOCK_STATE;
    return;
  }

  fingerprint.resetHadFirstImage();
  setTimeOut(ADD_FINGERPRINT_TIMEOUT);
  lcd.display("Put finger", "to add");
  sendStateToBlynk("Add fingerprint");
}

void changePasswordState() {
  keepLCDAwake();
  inputChangePassword = "";
  setTimeOut(CHANGE_PASSWORD_TIMEOUT);
  displayPassword();
  sendStateToBlynk("Change password");
}

void SOS_State() {
  keepLCDAwake();
  unsigned long sosStartedAt = millis();
  lcd.display("Door is locked", "SOS mode");
  sendStateToBlynk("SOS!!!");
  sendEventToBlynk(BLYNK_EVENT_SOS, "SOS triggered! Check the door now.");

  while (state == SOS_STATE) {
    if (millis() - sosStartedAt >= SOS_TIMEOUT * 1000UL) {
      state = LOCK_STATE;
      break;
    }

    buzzer.sos();

    if (isCloudReady()) {
      Blynk.run();
    }

    char c = keypad.getKey();
    if (c == '#') {
      buzzer.success();
      state = LOCK_STATE;
      break;
    }
  }
}

// ======================= TIMEOUT =======================

void setTimeOut(unsigned long second) {
  expirationTime = millis() + second * 1000;
}

void updateTimeOutWhenObstacle() {
  if (state == UNLOCK_STATE && obstacleDetected) {
    setTimeOut(UNLOCK_TIMEOUT);
  }
}

BLYNK_CONNECTED() {
  resetBlynkButtons();
  sendStateToBlynk("Device online");

  if (!fingerprintAvailable) {
    sendEventToBlynk("notification", "Fingerprint sensor unavailable");
  }
}

void checkTimeOut() {
  if (expirationTime == 0) return;
  if (millis() < expirationTime) return;

  if (state == UNLOCK_STATE) {
    Serial.println("Het timeout, khoa cua");
    buzzer.beep();
    state = LOCK_STATE;
  } else if (state == CHANGE_PASSWORD_STATE || state == ADD_FINGERPRINT_STATE) {
    buzzer.beep();
    state = UNLOCK_STATE;
  }

  expirationTime = 0;
}

// ======================= INPUT =======================

void readUserInput() {
  if (state != oldState) return;

  if (state == LOCK_STATE) {
    if (fingerprintAvailable && !waitFingerRelease && millis() >= fingerprintCooldownUntil) {
      checkFingerprint();
    }
  } else if (state == ADD_FINGERPRINT_STATE) {
    addFingerprint();
  }

  char c = keypad.getKey();
  if (!c) return;

  keepLCDAwake();
  buzzer.beep();

  switch (state) {
    case LOCK_STATE:
      keypadInputPassword(c);
      break;

    case UNLOCK_STATE:
      if (c == '1') {
        state = CHANGE_PASSWORD_STATE;
      } else if (c == '2' && fingerprintAvailable) {
        state = ADD_FINGERPRINT_STATE;
      } else if (c == '#') {
        state = LOCK_STATE;
      }
      break;

    case ADD_FINGERPRINT_STATE:
      if (c == '#') {
        state = UNLOCK_STATE;
      }
      break;

    case CHANGE_PASSWORD_STATE:
      keypadInputChangePassword(c);
      break;
  }
}

// ======================= FINGERPRINT =======================

void checkFingerprint() {
  uint8_t p = fingerprint.getFingerprintIDez();

   if (p != FINGERPRINT_NOFINGER) {
    keepLCDAwake();
  }

  if (p != FINGERPRINT_NOFINGER && fingerprintAttempt == MAX_ATTEMPT_FINGER) {
    buzzer.failure();
    lcd.display("Fingerprint", "locked", 1);
    displayPassword();
    return;
  }

  if (p == FINGERPRINT_OK) {
    buzzer.success();
    lcd.display("Valid finger", "Welcome back", 1);
    waitFingerRelease = true;
    unlockedByFingerprint = true;
    state = UNLOCK_STATE;
    return;
  } else if (p != FINGERPRINT_NOFINGER) {
    fingerprintAttempt++;
    buzzer.failure();

    if (fingerprintAttempt >= MAX_ATTEMPT_FINGER) {
      lcd.display("Wrong finger", "Locked", 1);
    } else {
      lcd.display("Wrong finger", 1);
    }

    displayPassword();
  }
}

void addFingerprint() {
  if (!fingerprintAvailable) {
    buzzer.failure();
    lcd.display("Finger error", "Unavailable", 1);
    state = UNLOCK_STATE;
    return;
  }

  if (!fingerprint.hadFirstImage()) {
    if (fingerprint.getFirstImage() == FINGERPRINT_OK) {
      buzzer.success();
      lcd.display("1st OK", "Remove finger", 1);
      lcd.display("Put finger", "again", 1);
      setTimeOut(ADD_FINGERPRINT_TIMEOUT);
    }
    return;
  }

  uint8_t result = fingerprint.addFinger();

  if (result == FINGERPRINT_OK) {
    buzzer.success();
    lcd.display("Add fingerprint", "success", 1);
    fingerprint.resetHadFirstImage();
    state = UNLOCK_STATE;
  } else if (result != FINGERPRINT_NOFINGER) {
    buzzer.failure();
    lcd.display("2nd not match", "Try again", 1);
  }
}

// ======================= PASSWORD =======================

void keypadInputPassword(char c) {
  if (c == '#') {
    if (inputPassword.length() > 0) {
      inputPassword.remove(inputPassword.length() - 1);
    }
  } else if (isDigit(c) && inputPassword.length() < 4) {
    inputPassword += c;
  }

  displayPassword();

  if (inputPassword.length() == 4) {
    checkPassword();
  }
}

void checkPassword() {
  if (inputPassword == password) {
    buzzer.success();
    lcd.display("Correct pass", "Welcome back", 1);
    state = UNLOCK_STATE;
  } else {
    buzzer.failure();
    passwordAttempt++;
    inputPassword = "";

    if (passwordAttempt == MAX_ATTEMPT_PASSWORD - 1) {
      waitBeforeRetry();
    } else if (passwordAttempt >= MAX_ATTEMPT_PASSWORD) {
      state = SOS_STATE;
    } else {
      lcd.display("Wrong password", 1);
      displayPassword();
    }
  }
}

void waitBeforeRetry() {
  lcd.display("Wrong password", "Wait...", 1);

  for (byte timer = WAIT_TIMEOUT; timer > 0; timer--) {
    lcd.clear();
    lcd.print("Try again in");
    lcd.setCursor(0, 1);
    lcd.print(timer);
    lcd.print(" seconds   ");

    if (isCloudReady()) {
      Blynk.run();
    }

    delay(1000);
  }

  displayPassword();
}

void keypadInputChangePassword(char c) {
  if (c == '*') {
    if (inputChangePassword.length() != 4) {
      buzzer.failure();
      lcd.display("Pass must have", "4 digits", 1);
    } else {
      savePassword(inputChangePassword);
      buzzer.success();
      lcd.display("Password", "changed", 1);
      state = UNLOCK_STATE;
    }
  } else if (c == '#') {
    if (inputChangePassword.length() > 0) {
      inputChangePassword.remove(inputChangePassword.length() - 1);
    }
  } else if (isDigit(c) && inputChangePassword.length() < 4) {
    inputChangePassword += c;
  }

  displayPassword();
}

void displayPassword() {
  if (state == LOCK_STATE) {
    if (fingerprintAvailable && fingerprintAttempt < MAX_ATTEMPT_FINGER) {
      lcd.display("Pass / Finger", code.substring(0, inputPassword.length()));
    } else {
      lcd.display("Input password", code.substring(0, inputPassword.length()));
    }
  } else if (state == CHANGE_PASSWORD_STATE) {
    lcd.display("New password", code.substring(0, inputChangePassword.length()));
  } else if (state == UNLOCK_STATE) {
    if (fingerprintAvailable) {
      lcd.display("1:Change pass", "2:Add finger");
    } else {
      lcd.display("1:Change pass", "#:Lock door");
    }
  }
}
