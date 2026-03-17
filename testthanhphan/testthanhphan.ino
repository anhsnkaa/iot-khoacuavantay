//test lcd
// #include "LCD.h"

// LCD lcd;

// void setup() {
//   Serial.begin(115200);

//   lcd.begin();
//   lcd.display("LCD test...");
//   delay(1000);

//   lcd.display("Hello ESP32", "LCD.h OK");
//   delay(2000);

//   lcd.clear();
//   lcd.setCursor(0, 0);
//   lcd.print("Line 1 OK");
//   lcd.setCursor(0, 1);
//   lcd.print("Line 2 OK");
// }

// void loop() {
// }


//test keypad + lcd
// #include <Keypad.h>
// #include "LCD.h"

// LCD lcd;

// char keys[4][3] = {
//   {'1', '2', '3'},
//   {'4', '5', '6'},
//   {'7', '8', '9'},
//   {'*', '0', '#'}
// };

// byte rowPins[4] = {13, 12, 14, 27};
// byte colPins[3] = {26, 25, 33};

// Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, 4, 3);

// void setup() {
//   Serial.begin(115200);
//   lcd.begin();
//   lcd.display("Keypad test", "Press a key");
// }

// void loop() {
//   char key = keypad.getKey();

//   if (key) {
//     Serial.print("Key: ");
//     Serial.println(key);

//     lcd.clear();
//     lcd.setCursor(0, 0);
//     lcd.print("You pressed:");
//     lcd.setCursor(0, 1);
//     lcd.print(String(key));
//   }
// }

//test door

// #include "Door.h"

// #define DOOR_PIN 32
// Door door(DOOR_PIN);

// void setup() {
//   Serial.begin(115200);
//   door.begin();
// }

// void loop() {
//   Serial.println("Lock");
//   door.lock();
//   delay(3000);

//   Serial.println("Unlock");
//   door.unlock();
//   delay(3000);
// }

//test buzzer
// #include "Buzzer.h"

// #define BUZZER_PIN 5
// Buzzer buzzer(BUZZER_PIN);

// void setup() {
//   buzzer.begin();
// }

// void loop() {
//   buzzer.beep();
//   delay(1000);

//   buzzer.success();
//   delay(1500);

//   buzzer.failure();
//   delay(2000);
// }

//test fingerprint
// #include "Fingerprint.h"

// Fingerprint fingerprint;

// void setup() {
//   Serial.begin(115200);
//   fingerprint.begin();

//   Serial.println("Testing fingerprint...");
//   if (fingerprint.verifyPassword()) {
//     Serial.println("Fingerprint sensor OK");
//   } else {
//     Serial.println("Fingerprint sensor FAIL");
//   }
// }

// void loop() {
//   setup();
// }

#include "Ultrasonic.h"

#define TRIG_PIN 2
#define ECHO_PIN 4

Ultrasonic ultrasonic(TRIG_PIN, ECHO_PIN);

void setup() {
  Serial.begin(115200);
  ultrasonic.begin();
}

void loop() {
  if (ultrasonic.checkObstacle()) {
    Serial.println("Obstacle detected");
  } else {
    Serial.println("No obstacle");
  }
  delay(500);
}