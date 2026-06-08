// ============================================================
//  Dual Load Cell System with HX711 + Classic Bluetooth (ESP32)
//  Features: Calibration, Tare, Weight/Force output via
//            USB Serial and Classic Bluetooth Serial (COM port)
// ============================================================

#include "HX711.h"
#include <Preferences.h>
#include "BluetoothSerial.h"

// ------------------------------------------------------------
//  PIN DEFINITIONS
// ------------------------------------------------------------
// Load Cell 1
#define LC1_DOUT_PIN  16
#define LC1_SCK_PIN    4

// Load Cell 2  <-- assign your actual pins here
#define LC2_DOUT_PIN  17
#define LC2_SCK_PIN    5

// ------------------------------------------------------------
//  CALIBRATION WEIGHT (grams)
// ------------------------------------------------------------
#define CALIB_WEIGHT_G 300

// ------------------------------------------------------------
//  GLOBALS
// ------------------------------------------------------------
HX711           lc1, lc2;
Preferences     preferences;
BluetoothSerial SerialBT;

float  cf1 = 0, cf2 = 0;           // calibration factors
bool   weighing1 = false;
bool   weighing2 = false;

// Incoming command buffer (handles multi-char commands like "P1")
String cmdBuffer = "";

// ------------------------------------------------------------
//  HELPERS
// ------------------------------------------------------------
// Send a line to both USB Serial and Bluetooth Serial
void printBoth(const String& msg) {
  Serial.println(msg);
  SerialBT.println(msg);
}

// Load a sensor with its stored calibration factor; returns true if found
bool loadCalibration(HX711& lc, const char* key, float& factor,
                     bool& weighing, const char* label) {
  factor = preferences.getFloat(key, 0);
  if (factor != 0) {
    printBoth(String(label) + " saved factor: " + String(factor, 4));
    lc.set_scale(factor);
    delay(2000);
    lc.tare();
    weighing = true;
    printBoth(String(label) + " ready.");
    return true;
  }
  printBoth(String(label) + " not calibrated. Use P1 or P2.");
  return false;
}

// Generic calibration sequence
void runCalibration(HX711& lc, const char* key, float& factor,
                    bool& weighing, const char* label) {
  weighing = false;
  printBoth("\n[CALIBRATION: " + String(label) + "]");
  printBoth("1. Clear the scale. (5s)");

  for (int i = 5; i > 0; i--) {
    String s = String(i) + "...";
    printBoth(s);
    delay(1000);
  }
  lc.set_scale();
  lc.tare();

  printBoth("2. Place " + String(CALIB_WEIGHT_G) + "g on scale. (10s)");
  for (int i = 10; i > 0; i--) {
    String s = String(i) + "...";
    printBoth(s);
    delay(1000);
  }

  long raw = lc.get_units(10);
  factor   = (float)raw / CALIB_WEIGHT_G;
  preferences.putFloat(key, factor);
  lc.set_scale(factor);

  printBoth("Calibration saved! Factor: " + String(factor, 4));
  weighing = true;
}

// ------------------------------------------------------------
//  SETUP
// ------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(2000);
  printBoth("\n=== Dual Load Cell System ===");

  // Init preferences namespace
  preferences.begin("LC", false);

  // Init HX711 chips
  lc1.begin(LC1_DOUT_PIN, LC1_SCK_PIN);
  lc2.begin(LC2_DOUT_PIN, LC2_SCK_PIN);

  // Load stored calibration (if any)
  loadCalibration(lc1, "CF1", cf1, weighing1, "LC1");
  loadCalibration(lc2, "CF2", cf2, weighing2, "LC2");

  // Start Classic Bluetooth Serial — pairs as a COM port on any laptop/PC
  SerialBT.begin("ESP32_DualScale");
  Serial.println("Bluetooth ready. Pair as 'ESP32_DualScale'.");

  printBoth("\n--- Commands ---");
  printBoth("P1 = Calibrate LC1 | P2 = Calibrate LC2");
  printBoth("T1 = Tare LC1      | T2 = Tare LC2      | T = Tare both");
  printBoth("--------------------------------");
  printBoth("timestamp_ms,LC1_N,LC2_N");  // CSV header for graphing
}

// ------------------------------------------------------------
//  LOOP
// ------------------------------------------------------------
void loop() {
  // --- Accumulate incoming bytes (USB Serial + Bluetooth) ---
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c != '\n' && c != '\r') cmdBuffer += c;
  }
  while (SerialBT.available()) {
    char c = (char)SerialBT.read();
    if (c != '\n' && c != '\r') cmdBuffer += c;
  }

  // --- Process buffered command when complete ---
  // Commands are 1-2 chars; process once we've waited a tick
  if (cmdBuffer.length() > 0) {
    delay(10); // brief wait to catch second char (e.g. "P1")
    while (Serial.available())   cmdBuffer += (char)Serial.read();
    while (SerialBT.available()) cmdBuffer += (char)SerialBT.read();

    String cmd = cmdBuffer;
    cmd.trim();
    cmd.toUpperCase();
    cmdBuffer = "";

    if      (cmd == "P1") { runCalibration(lc1, "CF1", cf1, weighing1, "LC1"); }
    else if (cmd == "P2") { runCalibration(lc2, "CF2", cf2, weighing2, "LC2"); }
    else if (cmd == "T1") { lc1.tare(); printBoth("LC1 tared."); }
    else if (cmd == "T2") { lc2.tare(); printBoth("LC2 tared."); }
    else if (cmd == "T")  { lc1.tare(); lc2.tare(); printBoth("Both scales tared."); }
    else                  { printBoth("Unknown command: " + cmd); }
  }

  // --- Read and transmit measurements (one line, CSV format for graphing) ---
  // Format: timestamp_ms,LC1_force_N,LC2_force_N
  if (weighing1 && weighing2 && lc1.is_ready() && lc2.is_ready()) {
    float kg1 = lc1.get_units(5) / 1000.0;
    if (kg1 < 0) kg1 = 0;
    float N1 = kg1 * 9.80665;

    float kg2 = lc2.get_units(5) / 1000.0;
    if (kg2 < 0) kg2 = 0;
    float N2 = kg2 * 9.80665;

    unsigned long ts = millis();
    String msg = String(ts) + "," + String(N1, 2) + "," + String(N2, 2);
    printBoth(msg);
  }

  delay(500);
}
