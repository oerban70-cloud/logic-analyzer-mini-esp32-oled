/*
 * Video YouTube (Short): https://youtube.com/shorts/N3Q92LZHH5E
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

/*
 * Logic Analyzer Mini 4 Kanal — ESP32 + OLED SSD1306
 * ==================================================
 * Cara kerja singkat:
 *   ESP32 mencuplik 4 pin digital (CH1..CH4) sebanyak 128 sampel dengan
 *   jeda 100 mikrodetik antar sampel (laju cuplik sekitar 10 kHz).
 *   Sebelum mencuplik, program menunggu sisi naik di CH1 sebagai trigger
 *   (timeout 2 detik; kalau timeout, cuplik tetap jalan tanpa trigger).
 *   Hasil cuplikan digambar sebagai 4 jalur diagram waktu di OLED 128x64,
 *   dan frekuensi + duty cycle kanal 1 dihitung dari buffer lalu
 *   ditampilkan di baris bawah OLED serta dikirim ke Serial tiap 500 ms.
 *   Tombol (tekan singkat) membekukan / melanjutkan tampilan (HOLD).
 *
 * Wiring:
 *   CH1 = GPIO32, CH2 = GPIO33, CH3 = GPIO25, CH4 = GPIO26
 *         (semua input digital, sambungkan ke sinyal yang diukur)
 *   Tombol trigger/hold = GPIO13 (INPUT_PULLUP, aktif LOW, ke GND)
 *   OLED SSD1306: SDA = GPIO21, SCL = GPIO22, alamat I2C 0x3C, 128x64
 *   Catu: ESP32 3V3/GND ke OLED VCC/GND; sinyal yang diukur harus 3,3 V.
 *
 * Repo: https://github.com/oerban70-cloud/logic-analyzer-mini-esp32-oled
 * Video penjelasan (60 detik): link menyusul setelah upload
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- Pin ----------
const uint8_t PIN_CH1 = 32;
const uint8_t PIN_CH2 = 33;
const uint8_t PIN_CH3 = 25;
const uint8_t PIN_CH4 = 26;
const uint8_t PIN_TOMBOL = 13;
const uint8_t PIN_OLED_SDA = 21;
const uint8_t PIN_OLED_SCL = 22;

// ---------- OLED ----------
const uint8_t ALAMAT_OLED = 0x3C;
const uint8_t LEBAR_OLED = 128;
const uint8_t TINGGI_OLED = 64;

// ---------- Pencuplikan ----------
const uint8_t JUMLAH_SAMPEL = 128;
const uint16_t JEDA_SAMPEL_US = 100;        // jeda antar sampel (10 kHz)
const uint16_t TIMEOUT_TRIGGER_MS = 2000;   // tunggu trigger maks. 2 detik
const uint8_t BIT_CH1 = 0x01;
const uint8_t BIT_CH2 = 0x02;
const uint8_t BIT_CH3 = 0x04;
const uint8_t BIT_CH4 = 0x08;

// ---------- Tombol & Serial ----------
const uint16_t WAKTU_DEBOUNCE_MS = 50;
const uint16_t INTERVAL_SERIAL_MS = 500;

// ---------- Tata letak diagram waktu di OLED ----------
const uint8_t AREA_GAMBAR_X_AWAL = 20;      // kolom awal area gambar
const uint8_t AREA_GAMBAR_X_AKHIR = 127;    // kolom akhir area gambar
const uint8_t Y_JALUR_PERTAMA = 4;          // baris atas jalur kanal 1
const uint8_t JARAK_ANTAR_JALUR = 14;       // jarak vertikal antar jalur
const uint8_t TINGGI_JALUR = 6;             // tinggi ayunan sinyal (HIGH ke LOW)
const uint8_t Y_BARIS_INFO = 56;            // baris teks frekuensi + duty cycle
const uint8_t JUMLAH_KANAL = 4;

// ---------- Objek & state ----------
Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);

uint8_t bufferSampel[JUMLAH_SAMPEL];  // tiap sampel: bit 0..3 = CH1..CH4
bool modeHold = false;
unsigned long waktuKirimSerialTerakhir = 0;
int statusTombolTerakhir = HIGH;
int statusTombolStabil = HIGH;
unsigned long waktuPerubahanTombolTerakhir = 0;

// ---------- Prototipe fungsi ----------
void bacaSampel();
bool tungguTrigger();
float hitungFrekuensiHz();
uint8_t hitungDutyCyclePersen();
void gambarDiagramWaktu();
void tampilkanInfo();
bool tombolDitekan();

void setup() {
  Serial.begin(115200);

  pinMode(PIN_CH1, INPUT);
  pinMode(PIN_CH2, INPUT);
  pinMode(PIN_CH3, INPUT);
  pinMode(PIN_CH4, INPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan, periksa wiring I2C!");
    while (true) {
      delay(1000);
    }
  }

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("Logic Analyzer");
  oled.println("Mini 4 Kanal");
  oled.println();
  oled.println("CH1..CH4: 32 33 25 26");
  oled.println("Tombol: GPIO13");
  oled.display();
  delay(1000);
}

void loop() {
  // Tekan singkat tombol = toggle HOLD (bekukan / lanjutkan tampilan).
  if (tombolDitekan()) {
    modeHold = !modeHold;
  }

  if (!modeHold) {
    tungguTrigger();
    bacaSampel();
    gambarDiagramWaktu();
    tampilkanInfo();
    oled.display();
  }

  // Kirim frekuensi + duty cycle kanal 1 ke Serial tiap 500 ms.
  if (millis() - waktuKirimSerialTerakhir >= INTERVAL_SERIAL_MS) {
    waktuKirimSerialTerakhir = millis();
    Serial.print("F=");
    Serial.print(hitungFrekuensiHz(), 1);
    Serial.print(" Hz, D=");
    Serial.print(hitungDutyCyclePersen());
    Serial.println(" %");
  }
}

// Mencuplik keempat pin digital ke bufferSampel: 128 sampel dengan
// jeda 100 mikrodetik antar sampel. Tiap sampel = 1 byte,
// bit 0..3 = CH1..CH4 (1 = HIGH, 0 = LOW).
void bacaSampel() {
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    uint8_t sampel = 0;
    if (digitalRead(PIN_CH1) == HIGH) {
      sampel |= BIT_CH1;
    }
    if (digitalRead(PIN_CH2) == HIGH) {
      sampel |= BIT_CH2;
    }
    if (digitalRead(PIN_CH3) == HIGH) {
      sampel |= BIT_CH3;
    }
    if (digitalRead(PIN_CH4) == HIGH) {
      sampel |= BIT_CH4;
    }
    bufferSampel[i] = sampel;
    if (i < JUMLAH_SAMPEL - 1) {
      delayMicroseconds(JEDA_SAMPEL_US);
    }
  }
}

// Menunggu sisi naik (LOW ke HIGH) di CH1 sebelum mencuplik.
// Mengembalikan true bila trigger tertangkap, false bila timeout 2 detik
// (cuplikan tetap jalan tanpa trigger).
bool tungguTrigger() {
  const uint8_t JEDA_POLLING_MS = 1;
  int statusSebelumnya = digitalRead(PIN_CH1);
  unsigned long waktuMulai = millis();
  while (millis() - waktuMulai < TIMEOUT_TRIGGER_MS) {
    int statusSekarang = digitalRead(PIN_CH1);
    if (statusSebelumnya == LOW && statusSekarang == HIGH) {
      return true;
    }
    statusSebelumnya = statusSekarang;
    delay(JEDA_POLLING_MS);
  }
  return false;
}

// Menghitung frekuensi kanal 1 dari jumlah sisi naik di dalam buffer.
// Jendela ukur = 128 sampel x 100 us = 12,8 ms.
float hitungFrekuensiHz() {
  uint8_t jumlahSisiNaik = 0;
  bool statusSebelumnya = (bufferSampel[0] & BIT_CH1) != 0;
  for (uint8_t i = 1; i < JUMLAH_SAMPEL; i++) {
    bool statusSekarang = (bufferSampel[i] & BIT_CH1) != 0;
    if (!statusSebelumnya && statusSekarang) {
      jumlahSisiNaik++;
    }
    statusSebelumnya = statusSekarang;
  }
  const float JENDELA_UKUR_DETIK =
      (float)JUMLAH_SAMPEL * (float)JEDA_SAMPEL_US / 1000000.0f;
  return (float)jumlahSisiNaik / JENDELA_UKUR_DETIK;
}

// Menghitung duty cycle kanal 1: persen sampel CH1 yang bernilai HIGH.
uint8_t hitungDutyCyclePersen() {
  uint8_t jumlahHigh = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    if ((bufferSampel[i] & BIT_CH1) != 0) {
      jumlahHigh++;
    }
  }
  return (uint8_t)((uint16_t)jumlahHigh * 100 / JUMLAH_SAMPEL);
}

// Menggambar 4 jalur diagram waktu: label "1".."4" di kiri,
// area gambar x = 20..127, tiap jalur 1 baris.
void gambarDiagramWaktu() {
  oled.clearDisplay();
  const uint8_t BIT_KANAL[JUMLAH_KANAL] = {BIT_CH1, BIT_CH2, BIT_CH3, BIT_CH4};
  for (uint8_t kanal = 0; kanal < JUMLAH_KANAL; kanal++) {
    uint8_t yJalur = Y_JALUR_PERTAMA + kanal * JARAK_ANTAR_JALUR;
    uint8_t yHigh = yJalur;
    uint8_t yLow = yJalur + TINGGI_JALUR;
    oled.setCursor(0, yJalur);
    oled.print(kanal + 1);
    // Gambar garis dari sampel ke sampel (garis miring = transisi).
    for (uint8_t i = 1; i < JUMLAH_SAMPEL; i++) {
      uint8_t xSebelumnya = map(i - 1, 0, JUMLAH_SAMPEL - 1,
                                AREA_GAMBAR_X_AWAL, AREA_GAMBAR_X_AKHIR);
      uint8_t xSekarang = map(i, 0, JUMLAH_SAMPEL - 1,
                              AREA_GAMBAR_X_AWAL, AREA_GAMBAR_X_AKHIR);
      uint8_t ySebelumnya =
          ((bufferSampel[i - 1] & BIT_KANAL[kanal]) != 0) ? yHigh : yLow;
      uint8_t ySekarang =
          ((bufferSampel[i] & BIT_KANAL[kanal]) != 0) ? yHigh : yLow;
      oled.drawLine(xSebelumnya, ySebelumnya, xSekarang, ySekarang,
                    SSD1306_WHITE);
    }
  }
}

// Menampilkan frekuensi + duty cycle kanal 1 di baris bawah OLED,
// plus indikator "HOLD" bila tampilan sedang dibekukan.
// Contoh: "F=1,0kHz D=50%" atau "F=125Hz D=50% HOLD".
void tampilkanInfo() {
  float frekuensiHz = hitungFrekuensiHz();
  uint8_t dutyPersen = hitungDutyCyclePersen();
  String teksFrekuensi;
  const float AMBANG_KILOHERTZ = 1000.0f;
  if (frekuensiHz >= AMBANG_KILOHERTZ) {
    String teksKilo = String(frekuensiHz / AMBANG_KILOHERTZ, 1);
    teksKilo.replace(".", ",");
    teksFrekuensi = teksKilo + "kHz";
  } else {
    teksFrekuensi = String((int)frekuensiHz) + "Hz";
  }
  oled.setCursor(0, Y_BARIS_INFO);
  oled.print("F=");
  oled.print(teksFrekuensi);
  oled.print(" D=");
  oled.print(dutyPersen);
  oled.print("%");
  if (modeHold) {
    oled.print(" HOLD");
  }
}

// Mendeteksi tekan tombol (transisi HIGH ke LOW) dengan debounce 50 ms.
// Mengembalikan true hanya sekali per penekanan.
bool tombolDitekan() {
  int statusTerbaca = digitalRead(PIN_TOMBOL);
  if (statusTerbaca != statusTombolTerakhir) {
    waktuPerubahanTombolTerakhir = millis();
  }
  statusTombolTerakhir = statusTerbaca;
  if (millis() - waktuPerubahanTombolTerakhir >= WAKTU_DEBOUNCE_MS) {
    if (statusTerbaca != statusTombolStabil) {
      statusTombolStabil = statusTerbaca;
      if (statusTombolStabil == LOW) {
        return true;
      }
    }
  }
  return false;
}
