#include <Wire.h>//for communication 12c
#include <LiquidCrystal_I2C.h> //dispay lcd
#include <SoftwareSerial.h>// for bluetooth connection

// ------------------- LCD CONFIG -------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);  // I2C address 0x27, 16x2 LCD

// ------------------- BLUETOOTH CONFIG -------------------
#define BT_RX 10  // HC-05 TX → Arduino D10
#define BT_TX 11  // HC-05 RX ← Arduino D11 (use voltage divider!)
SoftwareSerial BTSerial(BT_RX, BT_TX);  // RX, TX

// ------------------- SENSOR PINS 
#define ACS_MCB1 A0
#define ZMPT_MCB1 A1
#define ACS_MCB2 A2
#define ZMPT_MCB2 A3

// ------------------- CALIBRATION CONSTANTS ----------------
float sensitivityACS = 0.066;        // ACS712-30A (V per A)
float voltageCalibration = 0.00205;  // ZMPT101B calibration for ~230 V

// ------------------- SMOOTHING & SAMPLE SETTINGS ----------------
const int SAMPLES = 800;
const float EMA_ALPHA = 0.12;
const float CURRENT_DEADBAND = 0.15;
const float VOLTAGE_DEADBAND = 10.0;

// ------------------- GLOBALS --------------------
unsigned long previousMillis = 0;
const unsigned long displayInterval = 2000;
int displayState = 0;
float energy1 = 0, energy2 = 0;
float emaCurrent1 = 0.0;
float emaCurrent2 = 0.0;

// ------------------- FUNCTION DECLARATIONS ----------------
float getCurrentRawRMS(int pin);
float getVoltageRawRMS(int pin);
float getCurrentSmoothed(int pin, float &emaVar);
float getVoltage(int pin);
void displayMCBData(int mcb, float voltage, float current, float power, float energy);
void printDashboard(float voltage1, float current1, float power1, float energy1,
                    float voltage2, float current2, float power2, float energy2);

// ----------------------------------------------------------
// SETUP
// ----------------------------------------------------------
void setup() {
  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Smart Energy Sys");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  delay(2000);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("MCB1: 0.0V 0.00A");
  lcd.setCursor(0, 1);
  lcd.print("P:0.0W E:0.00Wh");
  delay(1500);

  Serial.begin(9600);
  BTSerial.begin(9600);  // HC-05 default baud rate

  Serial.println("Smart Energy System Initialized");
  BTSerial.println("Bluetooth Ready");
}

// ----------------------------------------------------------
// MAIN LOOP
// ----------------------------------------------------------
void loop() {
  float current1 = getCurrentSmoothed(ACS_MCB1, emaCurrent1);
  float voltage1 = getVoltage(ZMPT_MCB1);
  float current2 = getCurrentSmoothed(ACS_MCB2, emaCurrent2);
  float voltage2 = getVoltage(ZMPT_MCB2);

  if (current1 < CURRENT_DEADBAND) current1 = 0.0;
  if (current2 < CURRENT_DEADBAND) current2 = 0.0;
  if (voltage1 < VOLTAGE_DEADBAND) voltage1 = 0.0;
  if (voltage2 < VOLTAGE_DEADBAND) voltage2 = 0.0;

  float power1 = voltage1 * current1;
  float power2 = voltage2 * current2;
  energy1 += power1 * (displayInterval / 3600000.0);
  energy2 += power2 * (displayInterval / 3600000.0);

  printDashboard(voltage1, current1, power1, energy1, voltage2, current2, power2, energy2);

  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= displayInterval) {
    previousMillis = currentMillis;
    if (displayState == 0) {
      displayMCBData(1, voltage1, current1, power1, energy1);
      displayState = 1;
    } else {
      displayMCBData(2, voltage2, current2, power2, energy2);
      displayState = 0;
    }
  }
}

// ----------------------------------------------------------
float getCurrentRawRMS(int pin) {
  double sumSq = 0;
  for (int i = 0; i < SAMPLES; i++) {
    int raw = analogRead(pin) - 512;
    float v = (raw * 5.0) / 1023.0;
    sumSq += (double)v * (double)v;
  }
  float meanSq = sumSq / SAMPLES;
  float rmsV = sqrt(meanSq);
  return rmsV / sensitivityACS;
}
float getCurrentSmoothed(int pin, float &emaVar) {
  float rawRms = getCurrentRawRMS(pin);
  if (emaVar <= 0.000001 && rawRms > 0.0) {
    emaVar = rawRms;
  }
  emaVar = (EMA_ALPHA * rawRms) + ((1.0 - EMA_ALPHA) * emaVar);
  return emaVar;
}

float getVoltage(int pin) {
  double sumSq = 0;
  for (int i = 0; i < SAMPLES; i++) {
    int raw = analogRead(pin) - 512;
    float sv = (raw * 5.0) / 1023.0;
    sumSq += (double)sv * (double)sv;
  }
  float meanSq = sumSq / SAMPLES;
  float rmsSensor = sqrt(meanSq);
  return rmsSensor / voltageCalibration;
}

void displayMCBData(int mcb, float voltage, float current, float power, float energy) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("MCB");
  lcd.print(mcb);
  lcd.print(": ");
  lcd.print(voltage, 1);
  lcd.print("V ");
  lcd.print(current, 2);
  lcd.print("A");

  lcd.setCursor(0, 1);
  lcd.print("P:");
  lcd.print(power, 1);
  lcd.print("W E:");
  lcd.print(energy, 2);
  lcd.print("Wh");
}

void printDashboard(float voltage1, float current1, float power1, float energy1,
                    float voltage2, float current2, float power2, float energy2) {
  Serial.print("\033[H\033[J");
  Serial.println("=========== Smart Energy System ===========");
  Serial.println("               MCB1         MCB2");
  Serial.println("-------------------------------------------");
  Serial.print("Voltage (V):   ");
  Serial.print(voltage1, 1);
  Serial.print("       ");
  Serial.println(voltage2, 1);

  Serial.print("Current (A):   ");
  Serial.print(current1, 2);
  Serial.print("       ");
  Serial.println(current2, 2);

  Serial.print("Power (W):     ");
  Serial.print(power1, 1);
  Serial.print("       ");
  Serial.println(power2, 1);

  Serial.print("Energy (Wh):   ");
  Serial.print(energy1, 2);
  Serial.print("       ");
  Serial.println(energy2, 2);
  Serial.println("-------------------------------------------");

  // Send same data to Bluetooth
  BTSerial.println("=========== Smart Energy System ===========");
  BTSerial.println("               MCB1         MCB2");
  BTSerial.println("-------------------------------------------");
  BTSerial.print("Voltage (V):   ");
  BTSerial.print(voltage1, 1);
  BTSerial.print("       ");
  BTSerial.println(voltage2, 1);

  BTSerial.print("Current (A):   ");
  BTSerial.print(current1, 2);
  BTSerial.print("       ");
  BTSerial.println(current2, 2);

  BTSerial.print("Power (W):     ");
  BTSerial.print(power1, 1);
  BTSerial.print("       ");
  BTSerial.println(power2, 1);

  BTSerial.print("Energy (Wh):   ");
  BTSerial.print(energy1, 2);
  BTSerial.print("       ");
  BTSerial.println(energy2, 2);
  BTSerial.println("-------------------------------------------");
}
