/**
 * Zigbee Mailbox Contact Sensor for XIAO ESP32-C6
 *
 * This creates a Zigbee End Device contact sensor that reports
 * open/close state to your Zigbee coordinator (Home Assistant, etc.)
 *
 * Hardware:
 *   - Reed switch connected between SENSOR_PIN and GND
 *   - Internal pullup is enabled, so switch closure = LOW = closed
 *   - Boot button (GPIO9) used for factory reset (hold 3+ seconds)
 *
 * Pairing:
 *   1. Put your coordinator in pairing mode
 *   2. Power on the sensor (or factory reset if already paired elsewhere)
 *   3. The device should appear as a contact sensor / IAS Zone device
 */

#ifndef ZIGBEE_MODE_ED
#error "Zigbee end device mode is not selected. Add -D ZIGBEE_MODE_ED to build_flags"
#endif

#include <Arduino.h>
#include "Zigbee.h"
#include <Preferences.h>

// Pin configuration for XIAO ESP32-C6
#define SENSOR_PIN 1  // Reed switch input (GPIO2)
#define BUTTON_PIN 9  // Boot button for factory reset (GPIO9)
#define LED_PIN 15    // Built-in LED on XIAO ESP32-C6 (optional feedback)
#define BATTERY_PIN 2 // Battery voltage divider
// Battery configuration
#define VOLTAGE_DIVIDER_RATIO 2.0
#define BATTERY_FULL_VOLTAGE 4.2
#define BATTERY_EMPTY_VOLTAGE 3.0
#define ADC_REFERENCE_VOLTAGE 2.5
#define ADC_RESOLUTION 4095.0
#define BATTERY_REPORT_INTERVAL 300000 // 5 minutes

// Zigbee configuration
#define CONTACT_SWITCH_ENDPOINT 1
#define MANUFACTURER_NAME "DIY"
#define MODEL_NAME "MailboxSensor"

// Create Zigbee contact switch endpoint
ZigbeeContactSwitch zbContactSwitch = ZigbeeContactSwitch(CONTACT_SWITCH_ENDPOINT);

// Preferences for storing enrollment state
Preferences preferences;

// Track contact state
bool lastContactState = false;
bool enrolled = false;

unsigned long lastBatteryReport = 0;

float readBatteryVoltage()
{
    uint32_t adcSum = 0;
    for (int i = 0; i < 10; i++)
    {
        adcSum += analogRead(BATTERY_PIN);
        delay(1);
    }
    float adcAvg = adcSum / 10.0;
    float adcVoltage = (adcAvg / ADC_RESOLUTION) * ADC_REFERENCE_VOLTAGE;
    return adcVoltage * VOLTAGE_DIVIDER_RATIO;
}

uint8_t batteryVoltageToPercentage(float voltage)
{
    if (voltage >= BATTERY_FULL_VOLTAGE)
        return 200;
    if (voltage <= BATTERY_EMPTY_VOLTAGE)
        return 0;
    float percentage = (voltage - BATTERY_EMPTY_VOLTAGE) /
                       (BATTERY_FULL_VOLTAGE - BATTERY_EMPTY_VOLTAGE);
    return (uint8_t)(percentage * 200);
}

void reportBattery()
{
    float voltage = readBatteryVoltage();
    uint8_t percentage = batteryVoltageToPercentage(voltage);
    Serial.printf("Battery: %.2fV (%d%%)\n", voltage, percentage / 2);
    zbContactSwitch.setBatteryPercentage(percentage);
    zbContactSwitch.reportBatteryPercentage();
}

void setup()
{
    Serial.begin(115200);
    delay(1000); // Give serial time to connect

    Serial.println();
    Serial.println("=================================");
    Serial.println("Zigbee Mailbox Contact Sensor");
    Serial.println("=================================");

    // Load enrollment state from flash
    preferences.begin("Zigbee", false);
    enrolled = preferences.getBool("ENROLLED", false);
    preferences.end();
    Serial.printf("Previous enrollment state: %s\n", enrolled ? "enrolled" : "not enrolled");

    // Initialize pins
    pinMode(SENSOR_PIN, INPUT_PULLUP);
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    // Read initial sensor state
    lastContactState = (digitalRead(SENSOR_PIN) == LOW); // LOW = closed (magnet present)
    Serial.printf("Initial sensor state: %s\n", lastContactState ? "CLOSED" : "OPEN");

    // Configure Zigbee device
    zbContactSwitch.setManufacturerAndModel(MANUFACTURER_NAME, MODEL_NAME);

    // Add endpoint to Zigbee core
    Serial.println("Adding contact switch endpoint to Zigbee...");
    Zigbee.addEndpoint(&zbContactSwitch);

    // Start Zigbee stack
    Serial.println("Starting Zigbee stack...");
    if (!Zigbee.begin())
    {
        Serial.println("ERROR: Zigbee failed to start!");
        Serial.println("Rebooting in 5 seconds...");
        delay(5000);
        ESP.restart();
    }
    Serial.println("Zigbee started successfully!");

    // Wait for network connection
    Serial.println("Connecting to Zigbee network...");
    digitalWrite(LED_PIN, HIGH); // LED on while connecting

    int connectAttempts = 0;
    while (!Zigbee.connected())
    {
        Serial.print(".");
        delay(500);
        connectAttempts++;

        // Blink LED while connecting
        digitalWrite(LED_PIN, (connectAttempts % 2) ? HIGH : LOW);

        if (connectAttempts > 120)
        { // 60 second timeout
            Serial.println("\nConnection timeout! Rebooting...");
            delay(1000);
            ESP.restart();
        }
    }
    Serial.println("\nConnected to Zigbee network!");
    digitalWrite(LED_PIN, LOW);

    // Handle IAS Zone enrollment
    if (enrolled)
    {
        Serial.println("Restoring previous IAS Zone enrollment...");
        if (!zbContactSwitch.restoreIASZoneEnroll())
        {
            Serial.println("Failed to restore enrollment, requesting new...");
            enrolled = false;
        }
    }

    if (!enrolled)
    {
        Serial.println("Requesting new IAS Zone enrollment...");
        zbContactSwitch.requestIASZoneEnroll();
    }

    // Wait for enrollment
    Serial.println("Waiting for IAS Zone enrollment...");
    int enrollAttempts = 0;
    while (!zbContactSwitch.enrolled())
    {
        Serial.print(".");
        delay(500);
        enrollAttempts++;

        if (enrollAttempts > 60)
        { // 30 second timeout
            Serial.println("\nEnrollment timeout! Device may still work...");
            break;
        }
    }

    if (zbContactSwitch.enrolled())
    {
        Serial.println("\nIAS Zone enrolled successfully!");

        // Save enrollment state
        if (!enrolled)
        {
            preferences.begin("Zigbee", false);
            preferences.putBool("ENROLLED", true);
            preferences.end();
            Serial.println("Enrollment state saved to flash");
        }

        // Set initial state
        if (lastContactState)
        {
            zbContactSwitch.setClosed();
        }
        else
        {
            zbContactSwitch.setOpen();
        }
        Serial.printf("Reported initial state: %s\n", lastContactState ? "CLOSED" : "OPEN");
    }
    analogReadResolution(12);
    // Report initial battery
    reportBattery();
    lastBatteryReport = millis();
    Serial.println();
    Serial.println("=================================");
    Serial.println("Sensor ready! Monitoring mailbox...");
    Serial.println("Hold BOOT button 3+ seconds to factory reset");
    Serial.println("=================================");
}

void loop()
{
    // Read current sensor state
    bool currentContactState = (digitalRead(SENSOR_PIN) == LOW); // LOW = closed

    // Check for state change
    if (currentContactState != lastContactState)
    {
        lastContactState = currentContactState;

        // Brief LED flash on state change
        digitalWrite(LED_PIN, HIGH);

        if (currentContactState)
        {
            Serial.println(">>> MAILBOX CLOSED");
            zbContactSwitch.setClosed();
        }
        else
        {
            Serial.println(">>> MAILBOX OPENED!");
            zbContactSwitch.setOpen();
        }

        delay(50);
        digitalWrite(LED_PIN, LOW);
    }

    // Check factory reset button
    if (digitalRead(BUTTON_PIN) == LOW)
    {
        delay(100); // Debounce

        if (digitalRead(BUTTON_PIN) == LOW)
        {
            unsigned long pressStart = millis();
            Serial.println("Button pressed - hold 3 seconds for factory reset...");

            while (digitalRead(BUTTON_PIN) == LOW)
            {
                delay(50);

                // Blink LED while holding
                digitalWrite(LED_PIN, ((millis() - pressStart) / 200) % 2);

                if ((millis() - pressStart) > 3000)
                {
                    Serial.println();
                    Serial.println("!!! FACTORY RESET !!!");

                    // Clear enrollment flag
                    preferences.begin("Zigbee", false);
                    preferences.putBool("ENROLLED", false);
                    preferences.end();

                    // LED solid on during reset
                    digitalWrite(LED_PIN, HIGH);

                    delay(500);
                    Zigbee.factoryReset(); // This will reboot
                }
            }

            digitalWrite(LED_PIN, LOW);
            Serial.println("Button released before reset");
        }
    }
    // Periodic battery reporting
    if (millis() - lastBatteryReport >= BATTERY_REPORT_INTERVAL)
    {
        reportBattery();
        lastBatteryReport = millis();
    }
    delay(50); // Small delay to prevent CPU hogging
}
