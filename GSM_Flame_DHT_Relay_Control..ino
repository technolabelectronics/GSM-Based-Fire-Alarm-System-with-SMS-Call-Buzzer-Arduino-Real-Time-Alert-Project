#include <SoftwareSerial.h>
#include <DHT.h>

#define DHTPIN 2
#define DHTTYPE DHT22  // Using DHT22

// SIM800L pins
const int SIM800_TX = 9;
const int SIM800_RX = 10;
#define RELAY_PIN 7
#define FLAME_SENSOR 3  // Digital pin
#define BUZZER_PIN 12   // Buzzer pin

// SoftwareSerial instance
SoftwareSerial sim800(SIM800_TX, SIM800_RX);
DHT dht(DHTPIN, DHTTYPE);

String phoneNumber = "+918543053029";
String incomingSMS = "";
bool relayState = false;
unsigned long timerStart = 0;
unsigned long timerDuration = 0;  // in milliseconds
bool timerRunning = false;

void setup() {
  Serial.begin(9600);
  sim800.begin(9600);
  dht.begin();

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  pinMode(FLAME_SENSOR, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);  // Buzzer off initially

  delay(2000);
  Serial.println("Sending basic AT command to GSM module...");
  sendCommand("AT");

  sendCommand("AT+CMGF=1");         // Set SMS to Text Mode
  sendCommand("AT+CNMI=1,2,0,0,0"); // Show SMS on serial immediately
  Serial.println("Setup completed.");
}

void loop() {
  checkFlameSensor();
  checkRelayTimer();
  receiveSMS();
}

void checkFlameSensor() {
  if (digitalRead(FLAME_SENSOR) == LOW) {
    Serial.println("Flame detected! Sending SMS, activating buzzer and giving missed call.");

    // Turn ON buzzer
    digitalWrite(BUZZER_PIN, HIGH);

    // Send SMS alert
    sendSMS(phoneNumber, "Someone opens the door...please check.");

    delay(3000);  // Short delay before missed call

    // Give missed call
    giveMissedCall(phoneNumber);

    // Turn OFF buzzer after alert
    digitalWrite(BUZZER_PIN, LOW);

    delay(3000);  // Short pause before rechecking
  }
}

void checkRelayTimer() {
  if (timerRunning && (millis() - timerStart >= timerDuration)) {
    digitalWrite(RELAY_PIN, LOW);
    relayState = false;
    timerRunning = false;
    Serial.println("Timer ended. Relay turned OFF.");
    sendSMS(phoneNumber, "Timer completed. Relay turned OFF.");
  }
}

void receiveSMS() {
  if (sim800.available()) {
    char c = sim800.read();
    incomingSMS += c;

    if (c == '\n') {
      incomingSMS.trim();
      Serial.print("Received SMS: ");
      Serial.println(incomingSMS);

      if (incomingSMS.indexOf("RELAY ON") != -1) {
        digitalWrite(RELAY_PIN, HIGH);
        relayState = true;
        timerRunning = false;  // Cancel any running timer
        Serial.println("Relay turned ON.");
        sendSMS(phoneNumber, "Relay turned ON.");
      } else if (incomingSMS.indexOf("RELAY OFF") != -1) {
        digitalWrite(RELAY_PIN, LOW);
        relayState = false;
        timerRunning = false;
        Serial.println("Relay turned OFF.");
        sendSMS(phoneNumber, "Relay turned OFF.");
      } else if (incomingSMS.indexOf("TIMER") != -1) {
        int index = incomingSMS.indexOf("TIMER");
        String durationStr = incomingSMS.substring(index + 6);
        timerDuration = durationStr.toInt() * 1000UL;
        timerStart = millis();
        timerRunning = true;

        digitalWrite(RELAY_PIN, HIGH);
        relayState = true;
        Serial.print("Timer set for ");
        Serial.print(timerDuration / 1000);
        Serial.println(" seconds. Relay turned ON.");
       // sendSMS(phoneNumber, "Relay ON for " + String(timerDuration / 1000) + " seconds.");
      } else if (incomingSMS.indexOf("STATUS") != -1) {
        float temp = dht.readTemperature();
        float hum = dht.readHumidity();
        bool flameDetected = (digitalRead(FLAME_SENSOR) == LOW);
        Serial.print("Status request: Temp=");
        Serial.print(temp);
        Serial.print(" C, Humidity=");
        Serial.print(hum);
        Serial.print(" %, Flame=");
        Serial.println(flameDetected ? "Detected" : "Not Detected");

        String msg = "Temperature: " + String(temp) + " C\n" +
                     "Humidity: " + String(hum) + " %\n" +
                     "Fire: " + String(flameDetected ? "Fire Detected Alert" : "Not Fire Detected Chill");
        sendSMS(phoneNumber, msg);
      }

      incomingSMS = "";
    }
  }
}

void sendCommand(String cmd) {
  sim800.println(cmd);
  delay(300);
  Serial.print("GSM Command Sent: ");
  Serial.println(cmd);
  while (sim800.available()) {
    Serial.write(sim800.read());
  }
}

void sendSMS(String number, String message) {
  Serial.print("Sending SMS to ");
  Serial.print(number);
  Serial.print(": ");
  Serial.println(message);

  sim800.println("AT+CMGF=1");
  delay(100);
  sim800.print("AT+CMGS=\"");
  sim800.print(number);
  sim800.println("\"");
  delay(100);
  sim800.print(message);
  delay(100);
  sim800.write(26); // Ctrl+Z to send
  delay(500);
}

void giveMissedCall(String number) {
  Serial.print("Giving missed call to: ");
  Serial.println(number);
  sim800.print("ATD");
  sim800.print(number);
  sim800.println(";");
  delay(7000);  // Call duration
  sim800.println("ATH"); // Hang up
}
