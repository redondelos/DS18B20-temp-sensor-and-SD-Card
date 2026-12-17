#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <SPI.h>
#include <SD.h>
#include <RTClib.h>

// ESP32 I2C pins
#define SDA_PIN 21
#define SCL_PIN 22

void i2cScanner();

// ==============================================================
//                  RTC MODULE CONFIGURATION
// --------------------------------------------------------------
// Create RTC object
RTC_DS3231 rtc;
void initializeRTC();
void printDateTime();
String getDateTime();
bool rtcReady = false;

// ==============================================================
//                    SD CARD MODULE CONFIG
// --------------------------------------------------------------
// NOTE: SD Card must be in MS-DOS (FAT32) format
// --------------------------------------------------------------
// SPI pin configuration
#define SD_CS 13
#define SD_MOSI 23
#define SD_MISO 19
#define SD_SCK 18

void initializeSD();
void retrieveCardInfo();
bool sdReady = false;

// Define file path
const char *filePath = "/measurements_rtc_ds18b20.csv";
// Create CSV
void createCSV(const char *filePath);
// Append test data to CSV
void appendCSV(const char *filePath);
// Save sensor data to CSV
void saveToSd(float temperatureDS18B20_1, float temperatureBME280, float humidity, float pressure, const char *filePath);

// Check if card is inserted
bool isSdCardPresent();
// SD card monitoring interval
const unsigned long SD_CHECK_INTERVAL = 5000;
unsigned long lastSDCheck = 0;
// ==============================================================

// ==============================================================
//                          DS18B20 Sensor
// --------------------------------------------------------------
#define ONE_WIRE_BUS 4
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// Declare a struct to define the values that sensor reading function should return
struct DS18B20Readings
{
  float t;
  bool valid;
};

// Declare a function to return sensor reading values
DS18B20Readings readDS18B20();

// Declare function to print things in serial monitor
void printSerialDS18B20(float temperatureDS18B20_1);
// ==============================================================

// ==============================================================
//                          BME280 Sensor
// --------------------------------------------------------------
#define SEALEVELPRESSURE_HPA (1013.25) // hPa
Adafruit_BME280 bme;

// Declare a struct to define the values that sensor reading function should return
struct BME280Readings
{
  float t;
  float h;
  float p;
  bool valid;
};

// Declare a function to return sensor reading values
BME280Readings readBME280();

// Declare function to print things in serial monitor
void printSerialBME280(float t, float h, float p);
// ==============================================================

// ==============================================================
//                           OLED DISPLAY
// --------------------------------------------------------------
#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void printTitles();
void displayValues(float temperatureDS18B20, float temperatureBME280, float h, float p);
void displayDateTime();

// BITMAPS
// --------------------------------------------------------------
// 14x14
const unsigned char warning[] PROGMEM = {
    0x00, 0x00, 0x01, 0x00, 0x03, 0x80, 0x03, 0x80, 0x07, 0xc0, 0x0e, 0xe0, 0x0e, 0xe0, 0x1e, 0xf0,
    0x1e, 0xf0, 0x3f, 0xf8, 0x7f, 0xfc, 0x7e, 0xfc, 0x7f, 0xfc, 0x7f, 0xfc, 0x00, 0x00};
// ==============================================================

// Time interval for sensor reading
const unsigned long INTERVAL = 1000; // ms
unsigned long lastRun = 0;

// Time interval for data saving
const unsigned long INTERVAL_DATA = 10000; // ms
unsigned long lastRun_data = 0;
// ==============================================================

void setup()
{
  Serial.begin(115200);

  delay(2000);

  // Initialize SDA and SCL pins
  Wire.begin(SDA_PIN, SCL_PIN); // SDA, SCL

  // DS18B20 sensor
  sensors.begin();

  Serial.println("DS18B20 ready.");

  // BME 280 sensor
  Wire.begin(21, 22); // SDA, SCL
  if (!bme.begin(0x76))
  {
    Serial.println("BME280 not found. Check wiring/address.");
    while (1)
      ;
  }
  Serial.println("BME280 ready.");

  // Initialize SPI with our selected pins
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  Serial.println("SPI initialized.");

  // -------------------------------------------------
  // Initialize RTC Module
  // -------------------------------------------------
  initializeRTC();

  // -------------------------------------------------
  // Initialize SD Card
  // -------------------------------------------------
  initializeSD();
  retrieveCardInfo();
  // -------------------------------------------------

  // -------------------------------------------------
  //              Initialize CSV file
  // -------------------------------------------------
  // Create csv file and headers
  createCSV(filePath);
  // -------------------------------------------------

  // -------------------------------------------------
  // Append test data to SD card
  // -------------------------------------------------
  // appendCSV(filePath);
  // -------------------------------------------------

  // Scan I2C devices
  i2cScanner();

  // Initialize OLED Display
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
  { // Address 0x3D for 128x64
    Serial.println(F("SSD1306 allocation failed"));
    for (;;)
      ;
  }
  delay(2000);
  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  // Display static text
  display.print("STARTING...");
  display.display();
  delay(1000);
}

void loop()
{
  if (millis() - lastRun >= INTERVAL)
  {
    lastRun = millis();

    // Get values from DHT22 sensor
    DS18B20Readings readingsDS18B20_1 = readDS18B20();
    // Print DS18B20 values in serial monitor
    printSerialDS18B20(readingsDS18B20_1.t);

    // Get values from BME280 sensor
    BME280Readings readingsBME280 = readBME280();
    // Print BME280 values in serial monitor
    printSerialBME280(readingsBME280.t, readingsBME280.h, readingsBME280.p);

    printDateTime();

    // OLED display
    display.clearDisplay();
    printTitles();

    if (readingsDS18B20_1.valid && readingsBME280.valid)
    {
      displayValues(readingsDS18B20_1.t, readingsBME280.t, readingsBME280.h, readingsBME280.p);
      display.setCursor(86, 10);
      display.print("SENSORS");
      display.setCursor(96, 18);
      display.print("OK");
    }
    else
    {
      display.setCursor(86, 10);
      display.print("SENSORS");
      display.setCursor(86, 18);
      display.print("FAIL");
    };

    displayDateTime();

    // Check if SD card is inserted
    if (!isSdCardPresent())
    {
      display.setCursor(0, 10);
      display.print("NO CARD");
    }
    else
    {
      display.setCursor(0, 10);
      display.print("CARD IN");
      // display.print("CARD");
    }

    // Check if data is being read and saved
    // (Placed here because display prints inside this part of loop( ))
    if (sdReady && rtcReady && readingsDS18B20_1.valid)
    {
      display.setCursor(0, 18);
      display.print("DATA SAVING");
    }

    else
    {
      display.setCursor(0, 18);
      display.print("NO DATA");
      display.drawBitmap(56, 10, warning, 13, 13, WHITE);
    };
    // Display everything
    display.display();

    if (millis() - lastRun_data >= INTERVAL_DATA)
    {
      lastRun_data = millis();

      // Get values from DHT22 sensor
      // DS18B20Readings readings = readDS18B20();

      // Save data to SD Card
      if (sdReady && rtcReady && readingsDS18B20_1.valid && readingsBME280.valid)
      {
        saveToSd(readingsDS18B20_1.t, readingsBME280.t, readingsBME280.h, readingsBME280.p, filePath);
      }
      else
      {
        Serial.println("Measurement not saved: SD or RTC unavailable.");
      }
    };
  };
};

DS18B20Readings readDS18B20()
{
  // Request temperature conversion - non-blocking / async
  Serial.println("Before NON-blocking/async requestForConversion");
  unsigned long start = millis();
  sensors.setWaitForConversion(false); // makes it async

  sensors.requestTemperatures();

  sensors.setWaitForConversion(true);
  unsigned long stop = millis();
  Serial.println("After NON-blocking/async requestForConversion");
  Serial.print("Time used: ");
  Serial.println(stop - start);
  Serial.println();

  float tempC = sensors.getTempCByIndex(0);

  if (tempC == DEVICE_DISCONNECTED_C)
  {
    Serial.println("Error: sensor not found");
    return {NAN, false};
  };

  float t = tempC;

  return {t, true};
};

BME280Readings readBME280()
{
  // Read temperature as Celsius (the default)
  float t = bme.readTemperature();
  // Read humidity (%)
  float h = bme.readHumidity();
  // Read pressure (divided by 100 to get hPa)
  float p = bme.readPressure() / 100.0F;

  // Check if any reads failed and exit early (to try again).
  if (isnan(t) || isnan(h) || isnan(p))
  {
    Serial.println(F("Failed to read from DHT sensor!"));
    return {0, 0, 0, false};
  }

  return {t, h, p, true};
};

void printSerialDS18B20(float temperatureDS18B20_1)
{
  Serial.print(F("Temperature: "));
  Serial.println(temperatureDS18B20_1);
};

void printSerialBME280(float t, float h, float p)
{
  Serial.print(F("Temperature: "));
  Serial.println(t);
  Serial.print(F("Humidity: "));
  Serial.println(h);
  Serial.print(F("Pressure: "));
  Serial.println(p);
};

void initializeSD()
{
  // SD CARD MODULE CONFIG
  Serial.println("\n--- SD CARD DIAGNOSTICS ---");
  // Initialize SD card at a conservative SPI frequency (1 MHz)
  if (!SD.begin(SD_CS, SPI, 1000000))
  {

    Serial.println("ERROR: SD card initialization failed!");
    sdReady = false;

    // Check whether a card was detected
    if (SD.cardType() == CARD_NONE)
    {
      Serial.println("No SD card detected.");
    }

    return;
  }

  Serial.println("SUCCESS: SD card initialized!");
  sdReady = true;
}

void retrieveCardInfo()
{
  // Retrieve card information
  uint8_t cardType = SD.cardType();

  Serial.print("Card type: ");

  if (cardType == CARD_MMC)
  {
    Serial.println("MMC");
  }
  else if (cardType == CARD_SD)
  {
    Serial.println("SDSC");
  }
  else if (cardType == CARD_SDHC)
  {
    Serial.println("SDHC / SDXC");
  }
  else
  {
    Serial.println("Unknown");
  }

  uint64_t cardSize = SD.cardSize() / (1024 * 1024);

  Serial.print("Card capacity: ");
  Serial.print(cardSize);
  Serial.println(" MB");
}

void initializeRTC()
{
  if (!rtc.begin())
  {
    Serial.println("ERROR: RTC not detected!");
    rtcReady = false;
    return;
  }

  Serial.println("RTC detected successfully!");
  rtcReady = true;

  Serial.print("RTC lost power flag: ");
  Serial.println(rtc.lostPower());

  Serial.print("Compilation date: ");
  Serial.println(F(__DATE__));

  Serial.print("Firmware compilation time: ");
  Serial.println(F(__TIME__));

  // Check whether the RTC lost power
  if (rtc.lostPower())
  {
    Serial.println("RTC lost power. Setting compile time...");

    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)) + TimeSpan(0, 0, 0, 15));
  }
}

void printDateTime()
{
  // Read current date and time
  DateTime now = rtc.now();

  char dateBuffer[11];
  char timeBuffer[9];

  sprintf(dateBuffer, "%04d-%02d-%02d",
          now.year(), now.month(), now.day());

  sprintf(timeBuffer, "%02d:%02d:%02d",
          now.hour(), now.minute(), now.second());

  Serial.print("Date: ");
  Serial.print(dateBuffer);

  Serial.print(" | Time: ");
  Serial.println(timeBuffer);
}

void displayDateTime()
{
  // Read current date and time
  DateTime now = rtc.now();

  char dateBuffer[11];
  char timeBuffer[9];

  sprintf(dateBuffer, "%04d-%02d-%02d",
          now.year(), now.month(), now.day());

  sprintf(timeBuffer, "%02d:%02d:%02d",
          now.hour(), now.minute(), now.second());

  // ============================
  // Print on OLED Display
  // ============================
  display.setCursor(0, 0);
  display.print(dateBuffer);
  display.print("   ");
  display.print(timeBuffer);
}

String getDateTime()
{
  // Read current date and time
  DateTime now = rtc.now();

  char buff[21];

  snprintf(buff, sizeof(buff), "%04d-%02d-%02d,%02d:%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute(), now.second());
  return String(buff);
}

void createCSV(const char *filePath)
{
  if (sdReady)
  {
    // Create file and write headers if it doesn't exist
    if (!SD.exists(filePath))
    {
      File file = SD.open(filePath, FILE_WRITE);

      if (!file)
      {
        Serial.println("Error creating CSV file!");
        sdReady = false;
        return;
      }

      Serial.println("Creating CSV file...");

      file.println("Date,Time,Temperature_DS18B20,Temperature_BME280,Humidity,AtmPressure");

      file.close();

      Serial.println("CSV headers written successfully!");
    }
    Serial.println("CSV file already exists");
  }
}

void saveToSd(float temperatureDS18B20_1, float temperatureBME280, float humidity, float pressure, const char *filePath)
{
  // Open file to append test measurements
  File file = SD.open(filePath, FILE_APPEND);

  if (!file)
  {
    Serial.println("Error opening CSV file!");

    sdReady = false;
    SD.end();

    return;
  }

  file.print(getDateTime());
  file.print(",");
  file.print(temperatureDS18B20_1, 2);
  file.print(",");
  file.print(temperatureBME280, 2);
  file.print(",");
  file.print(humidity);
  file.print(",");
  file.println(pressure);

  file.close();

  Serial.println("Measurement saved to SD card.");
}

void i2cScanner()
{
  Serial.println();
  Serial.println("--- I2C SCANNER ---");
  Serial.println("Scanning I2C devices...");

  byte devicesFound = 0;

  // Scan all possible I2C addresses
  for (byte address = 1; address < 127; address++)
  {

    Wire.beginTransmission(address);

    byte error = Wire.endTransmission();

    if (error == 0)
    {
      Serial.print("Device found at address: 0x");

      if (address < 16)
      {
        Serial.print("0");
      }

      Serial.println(address, HEX);

      devicesFound++;
    }
  }

  Serial.println();

  if (devicesFound == 0)
  {
    Serial.println("No I2C devices found.");
  }
  else
  {
    Serial.print("Total devices found: ");
    Serial.println(devicesFound);
  }
}

void printTitles()
{
  display.drawLine(0, 8, 128, 8, WHITE);
  // display.setCursor(53, 56);
  // display.print("H: ");

  display.setCursor(0, 28);
  display.print(" Probe 1 ");

  display.setCursor(0, 47);
  display.print(" BME280 ");

  display.setCursor(53, 28);
  display.print("T:");
  display.setCursor(53, 38);
  display.print("T:");
  display.setCursor(53, 47);
  display.print("H:");
  display.setCursor(53, 57);
  display.print("P:");
  // display.write(247);
  // display.print("F");

  display.drawLine(0, 36, 128, 36, WHITE);

  display.drawLine(0, 26, 128, 26, WHITE);

  display.drawLine(50, 26, 50, 64, WHITE);

  // display.drawLine(0, 52, 128, 52, WHITE);
}

void displayValues(float temperatureDS18B20, float temperatureBME280, float h, float p)
{
  // display.setCursor(65, 56);
  // display.print(h);
  // display.print(" %");

  display.setTextSize(1);

  display.setCursor(67, 28);
  display.print(temperatureDS18B20);
  display.write(247);
  display.print("C");

  display.setCursor(67, 38);
  display.print(temperatureBME280);
  display.write(247);
  display.print("C");

  display.setCursor(67, 47);
  display.print(h);
  display.print("%");

  display.setCursor(67, 57);
  display.print(p);
  display.print("hPa");
}

bool isSdCardPresent()
{
  // Don't check the SD card on every loop iteration
  if (millis() - lastSDCheck < SD_CHECK_INTERVAL)
  {
    return sdReady;
  }

  lastSDCheck = millis();

  if (sdReady)
  {
    // 1. Try opening the root directory to see if the mounted card is still there
    File root = SD.open("/");
    if (root)
    {
      root.close();
      return true; // Card is still inserted; do NOT call SD.end()
    }

    Serial.println("SD card disconnected!");

    SD.end();
    sdReady = false;
  }

  // If the card was unavailable, attempt reconnection
  Serial.println("Attempting SD card reconnection...");

  if (SD.begin(SD_CS, SPI, 1000000))
  {
    Serial.println("SD card reconnected!");
    sdReady = true;
    return true;
  }

  Serial.println("SD card still unavailable.");

  return false;
}

// void appendCSV(const char *filePath)
// {
//   // Open file to append test measurements
//   File file = SD.open(filePath, FILE_APPEND);

//   if (!file)
//   {
//     Serial.println("Error opening CSV file!");
//     return;
//   }

//   Serial.println("Writing test measurements...");

//   // Test measurement 1
//   file.println("1000,24.5,55.2,1012.4");

//   // Test measurement 2
//   file.println("2000,24.6,55.1,1012.5");

//   // Test measurement 3
//   file.println("3000,24.7,55.3,1012.3");

//   // Close file
//   file.close();

//   Serial.println("Measurements saved successfully!");
//   // -------------------------------------------------
// }