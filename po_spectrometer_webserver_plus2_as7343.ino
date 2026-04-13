
// M5StickC Plus 2 — AS7343 Version (12 spectral channels, 405–855nm)
// Requires: Adafruit_AS7343 library + Adafruit_BusIO (install via Library Manager)
#include "html_content.h"
#include <Adafruit_AS7343.h>
#include <M5Unified.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>

// Access Point Configuration
const char *ap_ssid     = "PocketSpectro";
const char *ap_password = "spectro123";
IPAddress local_ip(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

WebServer server(80);

Adafruit_AS7343 sensor;

// ---------- Gain settings (AS7343 has 13 levels: 0.5x – 2048x) ----------
const uint8_t NUM_GAIN_LEVELS = 13;
as7343_gain_t gainCodes[] = {
  AS7343_GAIN_0_5X, AS7343_GAIN_1X,   AS7343_GAIN_2X,   AS7343_GAIN_4X,
  AS7343_GAIN_8X,   AS7343_GAIN_16X,  AS7343_GAIN_32X,  AS7343_GAIN_64X,
  AS7343_GAIN_128X, AS7343_GAIN_256X, AS7343_GAIN_512X, AS7343_GAIN_1024X,
  AS7343_GAIN_2048X
};
float gainFactors[] = {0.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048};
int gainIndex = 4; // Start at 8x

// ---------- Integration time (ATIME) ----------
uint8_t atimeSettings[] = {9, 19, 29, 39, 49, 59};
int atimeIndex = 2; // Start at ATIME=29 → ~50ms with ASTEP=599

// ---------- Channel layout (12 spectral bands, wavelength order) ----------
// readAllChannels() fills an 18-element buffer; indices per as7343_channel_t enum:
//   FZ=0(450), FY=1(555), FXL=2(600), NIR=3(855),
//   VIS_TL_0=4, VIS_BR_0=5 (clear – skipped),
//   F2=6(425), F3=7(475), F4=8(515), F6=9(640),
//   VIS_TL_1=10, VIS_BR_1=11 (clear – skipped),
//   F1=12(405), F7=13(690), F8=14(745), F5=15(550),
//   VIS_TL_2=16, VIS_BR_2=17 (clear – skipped)
#define NUM_CHANNELS 12

// Mapping: spectralData[i] ← rawData[rawIndex[i]], sorted by wavelength
const uint8_t rawIndex[NUM_CHANNELS] = {12, 6, 0, 7, 8, 15, 1, 2, 9, 13, 14, 3};

const int wavelengthValues[NUM_CHANNELS] = {
  405, 425, 450, 475, 515, 550, 555, 600, 640, 690, 745, 855
};
const char *wavelengthNames[NUM_CHANNELS] = {
  "F1/405", "F2/425", "FZ/450", "F3/475", "F4/515",
  "F5/550", "FY/555", "FXL/600","F6/640", "F7/690",
  "F8/745", "NIR/855"
};

int wavelengthIndex = 2; // Default highlight: FZ 450nm

// RGB565 bar colors ordered by wavelength
#define COLOR_DEEP_VIOLET 0x780F
#define COLOR_VIOLET      0x9010
#define COLOR_BLUE        0x001F
#define COLOR_BLUE_CYAN   0x03FF
#define COLOR_CYAN_GREEN  0x07CF
#define COLOR_GREEN       0x07E0
#define COLOR_YEL_GREEN   0x87E0
#define COLOR_ORANGE      0xFD20
#define COLOR_ORG_RED     0xF880
#define COLOR_DEEP_RED    0xC800
#define COLOR_DARK_RED    0x7800
#define COLOR_GREY        0x8410
#define COLOR_WHITE       0xFFFF
#define COLOR_BLACK       0x0000
#define COLOR_YELLOW      0xFFE0
#define COLOR_CYAN        0x07FF
#define COLOR_RED         0xF800

uint16_t wavelengthColors[NUM_CHANNELS] = {
  COLOR_DEEP_VIOLET, COLOR_VIOLET,    COLOR_BLUE,     COLOR_BLUE_CYAN,
  COLOR_CYAN_GREEN,  COLOR_GREEN,     COLOR_YEL_GREEN, COLOR_ORANGE,
  COLOR_ORG_RED,     COLOR_DEEP_RED,  COLOR_DARK_RED,  COLOR_GREY
};

// ---------- Spectral data & UI state ----------
uint16_t spectralData[NUM_CHANNELS];
bool newMeasurementTaken = false;

int displayMode = 0; // 0: spectrum, 1: wavelength, 2: gain, 3: integration
unsigned long lastUIUpdate = 0;
const int uiUpdateInterval = 100;

// -----------------------------------------------------------------------
// Sensor helpers
// -----------------------------------------------------------------------

void updateSettings() {
  sensor.setATIME(atimeSettings[atimeIndex]);
  sensor.setGain(gainCodes[gainIndex]);

  float itMs = sensor.getIntegrationTime();
  Serial.printf("Settings → Gain: x%.1f, Integration: %.1fms\n",
                gainFactors[gainIndex], itMs);
}

void takeMeasurement() {
  updateSettings();

  sensor.enableLED(true);
  sensor.setLEDCurrent(25);

  Serial.println("Starting AS7343 measurement (18-ch auto-SMUX)...");

  // Trigger a fresh single measurement
  sensor.startMeasurement();
  unsigned long t0 = millis();
  while (!sensor.dataReady()) {
    if (millis() - t0 > 2000) {
      Serial.println("Measurement timeout!");
      break;
    }
    delay(2);
  }

  uint16_t rawData[18] = {0};
  sensor.readAllChannels(rawData);

  sensor.enableLED(false);

  // Map to wavelength-ordered array
  for (int i = 0; i < NUM_CHANNELS; i++) {
    spectralData[i] = rawData[rawIndex[i]];
  }

  Serial.println("Spectral data:");
  for (int i = 0; i < NUM_CHANNELS; i++) {
    Serial.printf("  %snm: %u\n", wavelengthNames[i], spectralData[i]);
  }

  newMeasurementTaken = true;
}

// -----------------------------------------------------------------------
// Display functions (portrait mode)
// -----------------------------------------------------------------------

void displaySpectrum() {
  M5.Display.fillScreen(COLOR_BLACK);

  // Header
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(wavelengthColors[wavelengthIndex]);
  M5.Display.setCursor(5, 5);
  M5.Display.print(wavelengthNames[wavelengthIndex]);

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 28);
  M5.Display.print("Val:");
  M5.Display.print(spectralData[wavelengthIndex]);

  M5.Display.drawLine(0, 42, M5.Display.width(), 42, COLOR_WHITE);

  // Chart layout
  const int topMargin    = 46;
  const int bottomMargin = 14;
  const int leftMargin   = 24;
  const int rightMargin  = 3;

  int chartHeight = M5.Display.height() - topMargin - bottomMargin;
  int chartWidth  = M5.Display.width() - leftMargin - rightMargin;

  uint16_t maxVal = 1;
  for (int i = 0; i < NUM_CHANNELS; i++)
    if (spectralData[i] > maxVal) maxVal = spectralData[i];

  int barHeight = max(4, (chartHeight - (NUM_CHANNELS + 1) * 2) / NUM_CHANNELS);
  int spacing   = max(1, (chartHeight - barHeight * NUM_CHANNELS) / (NUM_CHANNELS + 1));

  for (int i = 0; i < NUM_CHANNELS; i++) {
    int barWidth = max(1, (int)((long)spectralData[i] * chartWidth / maxVal));
    int barY     = topMargin + spacing + i * (barHeight + spacing);

    // Wavelength label (nm only, right-aligned)
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(wavelengthColors[i]);
    String lbl = String(wavelengthValues[i]);
    int txtW = lbl.length() * 6;
    M5.Display.setCursor(leftMargin - txtW - 2, barY + (barHeight - 8) / 2);
    M5.Display.print(lbl);

    if (i == wavelengthIndex)
      M5.Display.drawRect(leftMargin - 1, barY - 1, barWidth + 2, barHeight + 2, COLOR_WHITE);

    M5.Display.fillRect(leftMargin, barY, barWidth, barHeight, wavelengthColors[i]);
  }

  // Footer: gain & integration time
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_GREEN);
  M5.Display.setCursor(5, M5.Display.height() - 12);
  M5.Display.printf("G:%.0fx", gainFactors[gainIndex]);

  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(M5.Display.width() / 2, M5.Display.height() - 12);
  M5.Display.printf("I:%.1fms", sensor.getIntegrationTime());
}

void displayWavelengthSelection() {
  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_YELLOW);
  M5.Display.setCursor(5, 5);
  M5.Display.print("WAVELENGTH");
  M5.Display.drawLine(5, 30, M5.Display.width() - 5, 30, COLOR_YELLOW);

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(wavelengthColors[wavelengthIndex]);
  M5.Display.setCursor(5, 36);
  M5.Display.print(wavelengthNames[wavelengthIndex]);
  M5.Display.setCursor(5, 50);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.printf("%dnm", wavelengthValues[wavelengthIndex]);

  int barW   = M5.Display.width() - 20;
  int barH   = 6;
  int sp     = 2;
  int startY = 68;
  for (int i = 0; i < NUM_CHANNELS; i++) {
    int x = (i == wavelengthIndex) ? 10 : 18;
    int w = (i == wavelengthIndex) ? barW : barW - 16;
    M5.Display.fillRect(x, startY + i * (barH + sp), w, barH, wavelengthColors[i]);
  }

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(5, M5.Display.height() - 30);
  M5.Display.print("A: Change");
  M5.Display.setCursor(5, M5.Display.height() - 15);
  M5.Display.print("B: Gain");
}

void displayGainSettings() {
  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_YELLOW);
  M5.Display.setCursor(5, 5);
  M5.Display.print("GAIN");
  M5.Display.drawLine(5, 25, M5.Display.width() - 5, 25, COLOR_YELLOW);

  M5.Display.setTextSize(3);
  M5.Display.setTextColor(COLOR_GREEN);
  String gainText = "x" + String(gainFactors[gainIndex], gainFactors[gainIndex] < 1 ? 1 : 0);
  int textWidth = gainText.length() * 18;
  M5.Display.setCursor((M5.Display.width() - textWidth) / 2, 40);
  M5.Display.print(gainText);

  int barY = 82, barH = 14, maxBarW = M5.Display.width() - 20;
  float logG = log10(gainFactors[gainIndex]);
  float maxLogG = log10(2048.0f);
  int barW = max(1, (int)(logG / maxLogG * maxBarW));
  uint16_t barColor = (gainFactors[gainIndex] <= 16)  ? COLOR_BLUE  :
                      (gainFactors[gainIndex] <= 64)   ? COLOR_GREEN :
                      (gainFactors[gainIndex] <= 256)  ? COLOR_YELLOW: COLOR_RED;
  M5.Display.fillRect(10, barY, barW, barH, barColor);
  M5.Display.drawRect(10, barY, maxBarW, barH, COLOR_WHITE);
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(10, barY + barH + 4);
  M5.Display.print("0.5");
  M5.Display.setCursor(M5.Display.width() - 30, barY + barH + 4);
  M5.Display.print("2048");

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(5, M5.Display.height() - 30);
  M5.Display.print("A: Change");
  M5.Display.setCursor(5, M5.Display.height() - 15);
  M5.Display.print("B: Integration");
}

void displayIntegrationSettings() {
  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_YELLOW);
  M5.Display.setCursor(5, 5);
  M5.Display.print("INTEGRATION");
  M5.Display.setCursor(5, 25);
  M5.Display.print("TIME");
  M5.Display.drawLine(5, 45, M5.Display.width() - 5, 45, COLOR_YELLOW);

  float itMs = sensor.getIntegrationTime();
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_CYAN);
  char buf[16];
  sprintf(buf, "%.1fms", itMs);
  int textWidth = strlen(buf) * 12;
  M5.Display.setCursor((int)max(0, (int)(M5.Display.width() - textWidth) / 2), 52);
  M5.Display.print(buf);

  int sliderY = 82, sliderH = 10, sliderW = M5.Display.width() - 20;
  float minTime = (atimeSettings[0] + 1) * 600 * 2.78e-3f;
  float maxTime = (atimeSettings[5] + 1) * 600 * 2.78e-3f;
  int markerPos = (int)((itMs - minTime) / (maxTime - minTime) * sliderW);
  markerPos = max(0, min(markerPos, sliderW));
  M5.Display.drawRect(10, sliderY, sliderW, sliderH, COLOR_WHITE);
  M5.Display.fillRect(10, sliderY, markerPos, sliderH, COLOR_CYAN);
  M5.Display.fillRect(10 + markerPos - 2, sliderY - 5, 4, sliderH + 10, COLOR_WHITE);

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_WHITE);
  char minBuf[10], maxBuf[10];
  sprintf(minBuf, "%.1f", minTime);
  sprintf(maxBuf, "%.1f", maxTime);
  M5.Display.setCursor(10, sliderY + sliderH + 4);
  M5.Display.print(minBuf);
  M5.Display.setCursor(M5.Display.width() - strlen(maxBuf) * 6 - 10, sliderY + sliderH + 4);
  M5.Display.print(maxBuf);

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(5, M5.Display.height() - 30);
  M5.Display.print("A: Change");
  M5.Display.setCursor(5, M5.Display.height() - 15);
  M5.Display.print("B: Spectrum");
}

void performMeasurement() {
  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_WHITE);
  int cx = (M5.Display.width() - 9 * 12) / 2;
  M5.Display.setCursor(cx, M5.Display.height() / 2 - 20);
  M5.Display.print("MEASURING");
  for (int i = 0; i < 3; i++) { M5.Display.print("."); delay(200); }
  takeMeasurement();
  displaySpectrum();
}

// -----------------------------------------------------------------------
// Web server handlers
// -----------------------------------------------------------------------

void handleDNS() {
  server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString(), true);
  server.send(302, "text/plain", "");
}

void handleRoot() { server.send(200, "text/html", index_html); }

void handleData() {
  String json = "{";
  json += "\"wavelengths\":[";
  for (int i = 0; i < NUM_CHANNELS; i++) {
    json += String(wavelengthValues[i]);
    if (i < NUM_CHANNELS - 1) json += ",";
  }
  json += "],\"names\":[";
  for (int i = 0; i < NUM_CHANNELS; i++) {
    json += "\"" + String(wavelengthNames[i]) + "\"";
    if (i < NUM_CHANNELS - 1) json += ",";
  }
  json += "],\"values\":[";
  for (int i = 0; i < NUM_CHANNELS; i++) {
    json += String(spectralData[i]);
    if (i < NUM_CHANNELS - 1) json += ",";
  }
  json += "],";
  json += "\"gain\":" + String(gainFactors[gainIndex]) + ",";
  json += "\"integration_time\":" + String(sensor.getIntegrationTime()) + ",";
  json += "\"selected_index\":" + String(wavelengthIndex);
  json += "}";

  Serial.println("JSON → client: " + json);
  server.send(200, "application/json", json);
}

void handleMeasure() {
  Serial.println("Web client requested measurement");
  takeMeasurement();
  handleData();
}

void handleChangeWavelength() {
  wavelengthIndex = (wavelengthIndex + 1) % NUM_CHANNELS;
  newMeasurementTaken = true;
  server.send(200, "application/json",
              "{\"selected_index\":" + String(wavelengthIndex) + "}");
}

void handleAdjustGain() {
  gainIndex = (gainIndex + 1) % NUM_GAIN_LEVELS;
  updateSettings();
  newMeasurementTaken = true;
  server.send(200, "application/json",
              "{\"gain\":" + String(gainFactors[gainIndex]) + "}");
}

void handleAdjustIntegrationTime() {
  atimeIndex = (atimeIndex + 1) % 6;
  updateSettings();
  newMeasurementTaken = true;
  float itMs = sensor.getIntegrationTime();
  server.send(200, "application/json",
              "{\"integration_time\":" + String(itMs) + "}");
}

// -----------------------------------------------------------------------
// setup / loop
// -----------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n\n==============================================");
  Serial.println("  Pocket Spectrometer — AS7343 Edition");
  Serial.println("  12 spectral channels  |  405 – 855 nm");
  Serial.printf( "  Build: %s  %s\n", __DATE__, __TIME__);
  Serial.println("==============================================");
  Serial.printf( "  Chip   : %s  rev %d\n", ESP.getChipModel(), ESP.getChipRevision());
  Serial.printf( "  CPU    : %d MHz\n", ESP.getCpuFreqMHz());
  Serial.printf( "  Flash  : %d KB\n", ESP.getFlashChipSize() / 1024);
  Serial.printf( "  Heap   : %d bytes free\n", ESP.getFreeHeap());
  Serial.println("==============================================\n");
  Serial.println("[INIT] Starting setup...");

  M5.begin();
  M5.Display.setRotation(0);
  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(5, 10);
  M5.Display.println("Pocket");
  M5.Display.setCursor(5, 30);
  M5.Display.println("Spectrometer");
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 55);
  M5.Display.println("AS7343 | 12ch");
  M5.Display.setCursor(5, 68);
  M5.Display.println("Initializing...");

  // I2C: Grove PORT A on M5StickC Plus2 = GPIO32(SDA), GPIO33(SCL)
  // Wire.end() clears state left by M5.begin(); 100kHz for Grove cable stability
  Wire.end();
  Wire.begin(32, 33, 100000);
  Serial.println("I2C: SDA=32, SCL=33, 100kHz");

  // Init AS7343
  if (!sensor.begin(AS7343_I2CADDR_DEFAULT, &Wire)) {
    Serial.println("AS7343 not found!");
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(COLOR_RED);
    M5.Display.setCursor(5, 85);
    M5.Display.println("AS7343");
    M5.Display.setCursor(5, 105);
    M5.Display.println("NOT FOUND!");
    while (1) delay(100);
  }

  // Configure sensor
  sensor.setSMUXMode(AS7343_SMUX_18CH);
  sensor.setASTEP(599);
  sensor.setATIME(atimeSettings[atimeIndex]);
  sensor.setGain(gainCodes[gainIndex]);
  // Fix 1: AZ_CONFIG=0x01 — auto-zero before every measurement cycle.
  // Default after reset is 0xFF (AZ once only), causing thermal drift to accumulate
  // uncorrected indefinitely. All reviewed AS7343 libraries leave this at 0xFF.
  // See: ams OSRAM AN001052 s3, AS7343_Stability_Report.
  sensor.setAutoZeroFrequency(1);
  Serial.println("AS7343 initialized — AZ_CONFIG=0x01 (auto-zero every cycle)");

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_GREEN);
  M5.Display.setCursor(5, 82);
  M5.Display.println("Sensor OK!");

  // WiFi AP
  Serial.println("Setting up WiFi AP...");
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 96);
  M5.Display.print("Starting AP ");
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(local_ip, gateway, subnet);
  M5.Display.print(".");
  delay(300);
  WiFi.softAP(ap_ssid, ap_password);
  M5.Display.print(".");
  delay(300);

  M5.Display.fillScreen(COLOR_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_YELLOW);
  M5.Display.setCursor(5, 5);
  M5.Display.println("WiFi Created!");
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 35);
  M5.Display.print("SSID: ");
  M5.Display.setTextColor(COLOR_GREEN);
  M5.Display.println(ap_ssid);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 50);
  M5.Display.print("Pass: ");
  M5.Display.setTextColor(COLOR_GREEN);
  M5.Display.println(ap_password);
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 65);
  M5.Display.print("IP: ");
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(5, 78);
  M5.Display.println(WiFi.softAPIP().toString());

  // Web routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/measure", HTTP_GET, handleMeasure);
  server.on("/change_wavelength", HTTP_GET, handleChangeWavelength);
  server.on("/adjust_gain", HTTP_GET, handleAdjustGain);
  server.on("/adjust_integration", HTTP_GET, handleAdjustIntegrationTime);
  server.onNotFound(handleDNS);
  server.begin();

  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_GREEN);
  M5.Display.setCursor(5, 110);
  M5.Display.println("HTTP server started");
  M5.Display.setTextColor(COLOR_WHITE);
  M5.Display.setCursor(5, 124);
  M5.Display.println("Connect & open IP");

  delay(4000);
  // Fix 2: Discard 5 warm-up cycles — interference filter spectral response has a
  // temperature coefficient; early readings are higher variability than steady-state.
  // See: ams OSRAM AN001052 s4.1, AS7343_Stability_Report.
  Serial.println("[WARMUP] Discarding 5 cycles for filter temperature stabilisation...");
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(COLOR_CYAN);
  M5.Display.setCursor(5, 140);
  M5.Display.print("Warming up...");
  for (int i = 0; i < 5; i++) {
    takeMeasurement();
    Serial.printf("[WARMUP] Cycle %d/5 discarded\n", i + 1);
  }
  Serial.println("[WARMUP] Complete — taking first real measurement.");
  takeMeasurement();
  displaySpectrum();
}

void loop() {
  server.handleClient();
  M5.update();

  if (M5.BtnA.wasPressed()) {
    switch (displayMode) {
      case 0: performMeasurement(); break;
      case 1:
        wavelengthIndex = (wavelengthIndex + 1) % NUM_CHANNELS;
        displayWavelengthSelection();
        break;
      case 2:
        gainIndex = (gainIndex + 1) % NUM_GAIN_LEVELS;
        updateSettings();
        displayGainSettings();
        break;
      case 3:
        atimeIndex = (atimeIndex + 1) % 6;
        updateSettings();
        displayIntegrationSettings();
        break;
    }
  }

  if (M5.BtnB.wasPressed()) {
    displayMode = (displayMode + 1) % 4;
    M5.Display.fillScreen(COLOR_BLACK);
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(COLOR_CYAN);
    const char *modeText[] = {"SPECTRUM", "WAVELENGTH", "GAIN", "INTEGRATION"};
    String mt = modeText[displayMode];
    int tw = mt.length() * 12;
    M5.Display.setCursor((M5.Display.width() - tw) / 2, (M5.Display.height() - 16) / 2);
    M5.Display.print(mt);
    delay(300);
    switch (displayMode) {
      case 0: displaySpectrum(); break;
      case 1: displayWavelengthSelection(); break;
      case 2: displayGainSettings(); break;
      case 3: displayIntegrationSettings(); break;
    }
  }

  if (displayMode == 0 && millis() - lastUIUpdate > uiUpdateInterval) {
    lastUIUpdate = millis();
    if (newMeasurementTaken) {
      displaySpectrum();
      newMeasurementTaken = false;
    }
  }

  if (displayMode != 0 && newMeasurementTaken) {
    switch (displayMode) {
      case 1: displayWavelengthSelection(); break;
      case 2: displayGainSettings(); break;
      case 3: displayIntegrationSettings(); break;
    }
    newMeasurementTaken = false;
  }

  delay(10);
}
