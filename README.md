# Logic Analyzer Mini — ESP32 + OLED SSD1306

Sinyal digitalmu berantakan tapi tidak kelihatan salahnya di mana? Osiloskop
melihat bentuk tegangan analog — alat kecil ini melihat timing digital:
kapan sinyal HIGH, kapan LOW, dan seberapa lama. Empat kanal sekaligus
digambar sebagai diagram waktu di layar OLED mungil, lengkap dengan angka
frekuensi dan duty cycle kanal 1. Cocok untuk mengintip sinyal PWM, bus
I2C/SPI/UART, atau keluaran sensor digital tanpa membeli logic analyzer
benaran.

Video penjelasan (60 detik): https://youtube.com/shorts/N3Q92LZHH5E

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat, mencuplik 4 pin digital |
| OLED SSD1306 128x64 I2C (0x3C) | Layar diagram waktu |
| Header probe 4 kanal | Masuknya sinyal digital yang diukur (0–3,3 V) |
| Tombol push button | Trigger / hold tampilan (ke GND, aktif LOW) |
| Adaptor USB 5V 2A | Catu ESP32 via VIN |

## Wiring

| Dari | Ke |
|---|---|
| Probe CH1 | ESP32 GPIO32 |
| Probe CH2 | ESP32 GPIO33 |
| Probe CH3 | ESP32 GPIO25 |
| Probe CH4 | ESP32 GPIO26 |
| Tombol | ESP32 GPIO13 (sisi lain tombol ke GND) |
| OLED SDA | ESP32 GPIO21 |
| OLED SCL | ESP32 GPIO22 |
| OLED VCC | ESP32 3V3 |
| OLED GND | GND |
| Probe GND | GND |
| Adaptor 5V | ESP32 VIN 5V |
| Adaptor GND | GND |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

ESP32 mencuplik empat pin digital (CH1–CH4) sebanyak 128 sampel dengan
jeda 100 mikrodetik antar sampel — laju cuplik sekitar 10 kHz, jadi satu
layar penuh mewakili jendela ukur 12,8 milidetik. Sebelum mencuplik,
program menunggu trigger: sisi naik di kanal 1 (timeout 2 detik; kalau
tidak ada sisi naik, cuplik tetap jalan). Hasil cuplikan digambar sebagai
empat jalur diagram waktu di OLED 128x64 — tiap jalur naik saat sinyalnya
HIGH dan turun saat LOW — dan baris bawah menampilkan frekuensi serta
duty cycle kanal 1, misalnya `F=1,0kHz D=50%`.

Frekuensi dihitung dari jumlah sisi naik kanal 1 dalam jendela 12,8 ms.
Duty cycle dihitung dari persen sampel kanal 1 yang HIGH. Tombol ditekan
singkat untuk membekukan tampilan (HOLD) — tekan lagi untuk melanjutkan
cuplikan. Frekuensi dan duty cycle juga dikirim ke Serial 115200 tiap
500 ms, jadi bisa dipantau dari Serial Monitor.

## Konfigurasi

Semua angka penting ada di bagian atas sketch sebagai konstanta bernama
— tidak ada magic number di tengah kode:

- `PIN_CH1 = 32`, `PIN_CH2 = 33`, `PIN_CH3 = 25`, `PIN_CH4 = 26` — pin
  masukan digital (semua hanya input di sini, bukan pin strapping)
- `PIN_TOMBOL = 13` — tombol trigger/hold, INPUT_PULLUP, aktif LOW
- `JEDA_SAMPEL_US = 100` — jeda antar sampel (laju cuplik ~10 kHz)
- `JUMLAH_SAMPEL = 128` — satu layar penuh (128 piksel)
- `TIMEOUT_TRIGGER_MS = 2000` — tunggu trigger maks. 2 detik
- `ALAMAT_OLED = 0x3C` — alamat I2C OLED SSD1306

Mau mengukur sinyal lebih cepat? Kecilkan `JEDA_SAMPEL_US` (batas bawah
sekitar 10 mikrodetik untuk baca digital secepat ini). Mau jendela ukur
lebih panjang? Naikkan `JUMLAH_SAMPEL` — tapi ingat lebar layar OLED
hanya 128 piksel, jadi sampel di atas 128 tidak muat satu layar.

## Hasil compile terverifikasi

- Board: ESP32 DevKit (`esp32:esp32:esp32`), core 4.0.0
- Sketch: 331.005 byte (25%) dari program storage 1.310.720 byte
- RAM: 24.936 byte (7%) dari 327.680 byte
- Library: Adafruit SSD1306 2.5.18, Adafruit GFX 2.0.0, Adafruit BusIO
  (lihat folder `libraries/`)

## Batas alat ini

Ini logic analyzer mini untuk sinyal digital pelan (PWM, I2C, SPI, UART,
keluaran sensor digital) — bukan pengganti logic analyzer benaran. Laju
cuplik sekitar 10 kHz, jadi sinyal di atas kira-kira 1 kHz mulai kehilangan
detail timing di layar. Dan sinyal masukan HANYA logika 3,3 V — jangan
sambung 5 V, tegangan lebih, atau tegangan AC PLN ke pin CH1–CH4,
atau pin ESP32 bisa rusak.
