#define BLYNK_TEMPLATE_ID "TMPL6GfrTodx4"
#define BLYNK_TEMPLATE_NAME "Smart Door"
#define BLYNK_AUTH_TOKEN "PggxEz80qdXQZYEQZouzJK8G4efXlfCp"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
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

// ======================= LCD =======================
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
#define CHANGE_PASSWORD_TIMEOUT 15
#define ADD_FINGERPRINT_TIMEOUT 10
#define WAIT_TIMEOUT 15

unsigned long expirationTime = 0;
bool waitFingerRelease = false;

// ======================= PASSWORD =======================
String password = "0000";
String inputPassword = "";
String inputChangePassword = "";
const String code = "****";

byte fingerprintAttempt = 0;
byte passwordAttempt = 0;

#define MAX_ATTEMPT_PASSWORD 5
#define MAX_ATTEMPT_FINGER 3

// ======================================================

bool isCloudReady() {
  return WiFi.status() == WL_CONNECTED && Blynk.connected();
}

void updateFingerReleaseGuard() {
  if (waitFingerRelease && fingerprint.isFingerReleased()) {
    waitFingerRelease = false;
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
  WiFi.begin(ssid, pass);
  Serial.print("Dang ket noi WiFi");

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi OK");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

    Blynk.config(BLYNK_AUTH_TOKEN);
    Blynk.connect(3000);

    if (Blynk.connected()) {
      Serial.println("Blynk OK");
      resetBlynkButtons();
      sendStateToBlynk("Device online");
    } else {
      Serial.println("Blynk fail");
    }
  } else {
    Serial.println("WiFi fail");
  }
}

void reconnectBlynkIfNeeded() {
  static unsigned long lastTry = 0;

  if (WiFi.status() == WL_CONNECTED && !Blynk.connected()) {
    if (millis() - lastTry > 5000) {
      lastTry = millis();
      Serial.println("Dang reconnect Blynk...");
      Blynk.connect(1000);
    }
  }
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

BLYNK_WRITE(VPIN_CLEAR_FINGERPRINT) {
  int value = param.asInt();

  if (value == 1) {
    Serial.println("Xoa database van tay");
    fingerprint.emptyDatabase();
    buzzer.success();
    sendEventToBlynk("notification", "Cleared fingerprint database");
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
    Serial.println("Them van tay tu app");
    state = ADD_FINGERPRINT_STATE;
  }

  if (value == 1) {
    Blynk.virtualWrite(VPIN_ADD_FINGERPRINT, 0);
  }
}

void setup() {
  Serial.begin(115200);

  lcd.begin();
  door.begin();
  ultrasonic.begin();
  buzzer.begin();
  fingerprint.begin();

  while (!fingerprint.verifyPassword()) {
    buzzer.failure();
    lcd.display("Can't connect", "fingerprint", 1);
  }

  connectWiFiAndBlynk();

  state = LOCK_STATE;
  oldState = 0;
}

void loop() {
  reconnectBlynkIfNeeded();
  updateFingerReleaseGuard();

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
  door.lock();
  expirationTime = 0;
  inputPassword = "";
  displayPassword();
  sendStateToBlynk("Locked");
}

void unlockState() {
  door.unlock();
  setTimeOut(UNLOCK_TIMEOUT);
  passwordAttempt = 0;
  fingerprintAttempt = 0;
  lcd.display("Welcome back", 1);
  sendStateToBlynk("Unlocked");
}

void addFingerprintState() {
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
  inputChangePassword = "";
  setTimeOut(CHANGE_PASSWORD_TIMEOUT);
  displayPassword();
  sendStateToBlynk("Change password");
}

void SOS_State() {
  lcd.display("Door is locked", "SOS mode");
  sendStateToBlynk("SOS!!!");
  sendEventToBlynk("sos", "SOS triggered");

  while (state == SOS_STATE) {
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
  if (state == UNLOCK_STATE && ultrasonic.checkObstacle()) {
    setTimeOut(UNLOCK_TIMEOUT);
  }
}

BLYNK_CONNECTED() {
  resetBlynkButtons();
  sendStateToBlynk("Device online");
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
  if (state == LOCK_STATE) {
    if (!waitFingerRelease) {
      checkFingerprint();
    }
  } else if (state == ADD_FINGERPRINT_STATE) {
    addFingerprint();
  }

  char c = keypad.getKey();
  if (!c) return;

  buzzer.beep();

  switch (state) {
    case LOCK_STATE:
      keypadInputPassword(c);
      break;

    case UNLOCK_STATE:
      if (c == '1') {
        state = CHANGE_PASSWORD_STATE;
      } else if (c == '2') {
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
      password = inputChangePassword;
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
    if (fingerprintAttempt < MAX_ATTEMPT_FINGER) {
      lcd.display("Pass / Finger", code.substring(0, inputPassword.length()));
    } else {
      lcd.display("Input password", code.substring(0, inputPassword.length()));
    }
  } else if (state == CHANGE_PASSWORD_STATE) {
    lcd.display("New password", code.substring(0, inputChangePassword.length()));
  } else if (state == UNLOCK_STATE) {
    lcd.display("1:Change pass", "2:Add finger");
  }
}
