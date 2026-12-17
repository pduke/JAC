/* JAC - Paul Duke - MIT. Host transport test of the Arduino calculator. */
#include <Arduino.h>
#include "JACClient.h"
#include "jac-client-keywords.h"
extern "C" {
#include "calculator.h"
}
#include <cassert>
#include <string>
#include <iostream>
#if defined(EXPECT_DEFAULT_COMPACT) && !JAC_CLIENT_COMPACT
#error The installed Arduino library must default to Compact
#endif
#if JAC_CLIENT_COMPACT
#define W(k) JAC_CODE_##k
#else
#define W(k) #k
#endif
#if defined(ARDUINO_AVR_NANO)
#define EXPECT_BOARD "Arduino Nano"
#elif defined(ARDUINO_AVR_UNO)
#define EXPECT_BOARD "Arduino Uno"
#elif defined(ARDUINO_RASPBERRY_PI_PICO_2W)
#define EXPECT_BOARD "Pico 2 W"
#elif defined(ARDUINO_ESP32_DEV) || (defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32))
#define EXPECT_BOARD "ESP32"
#else
#define EXPECT_BOARD "Arduino"
#endif
Mock Serial;
static std::string tx,rx;
static size_t pos;
static unsigned long now;
size_t Mock::write(uint8_t c){if(!attached)return 0;tx+=char(c);return 1;}
int Mock::available(){return pos<rx.size();}
int Mock::read(){return pos<rx.size()?static_cast<unsigned char>(rx[pos++]):-1;}
unsigned long micros(){return now+=4;}
unsigned long millis(){return now/1000;}
void setup(); void loop();
static void feed(const std::string &s){rx+=s;loop();}
static void expect(const std::string &s){assert(tx.find(s)!=std::string::npos);}
static void key(unsigned k){feed("{\"" W(REP) "\":\"" W(ACTION) "\",\"" W(ID) "\":\""+std::to_string(100+k)+"\"}\n");}
static void datetime(){feed("{\"" W(REP) "\":\"" W(DATETIME) "\",\"" W(YEAR) "\":\"2026\",\"" W(MONTH) "\":\"12\",\"" W(DAY) "\":\"15\",\"" W(HOUR) "\":\"12\",\"" W(MINUTE) "\":\"0\",\"" W(SECOND) "\":\"0\",\"" W(WEEKDAY) "\":\"2\"}\n");}
int main(){
#if defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    Serial.attached=false;
    setup();loop(); assert(tx.empty());
    Serial.attached=true;
#else
    setup();
#endif
    loop(); expect("{\"" W(REQ) "\":\"" W(DATETIME) "\"}\n"); tx.clear();
    datetime(); expect(EXPECT_BOARD " Scientific Calculator"); expect("\"" W(REQ) "\":\"" W(SETTITLE) "\"");
#if defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    expect(EXPECT_BOARD " | Hardware FP"); expect("150 MHz | USB CDC");
    tx.clear(); key(K_PI); expect("3.14159265358979"); key(K_CLEAR);
#elif defined(ARDUINO_ESP32_DEV) || (defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32))
    expect("ESP32 | Hardware FP32 | Software FP64"); expect("240 MHz | UART 921600 baud");
    tx.clear(); key(K_PI); expect("3.14159265358979"); key(K_CLEAR);
#else
    expect(EXPECT_BOARD " | Software FP");
#endif
    tx.clear();key(2);key(K_ADD);key(3);key(K_EQ); expect("\"" W(ID) "\":\"1\",\"" W(TEXT) "\":\"5\"");
    tx.clear();key(K_INFO);expect(EXPECT_BOARD " Hardware information");
#if defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    expect("RP2350 | Flash 4 MiB | SRAM 520 KiB"); expect("Native USB CDC serial"); expect("64 / 15"); expect("150 MHz");
    assert(tx.find("ATmega328P")==std::string::npos && tx.find("UART baud")==std::string::npos);
#elif defined(ARDUINO_ESP32_DEV) || (defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32))
    expect("ESP32 | Xtensa LX6 | SRAM 520 KiB"); expect("Hardware FP32 | Software FP64");
    expect("Transport: USB-UART"); expect("921600"); expect("64 / 15"); expect("240 MHz");
    assert(tx.find("ATmega328P")==std::string::npos && tx.find("Native USB CDC")==std::string::npos);
#else
    expect("115200");
#endif
    key(K_INFO);expect(EXPECT_BOARD " Scientific Calculator");
    tx.clear();key(K_INFO+1);expect("Easy as π");key(K_INFO+4);expect("3.14159265358979323846264338327950288419716939937510");key(K_INFO+1);expect(EXPECT_BOARD " Scientific Calculator");
    tx.clear();feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n");feed("{\"" W(REP) "\":\"" W(CONNECT) "\"}\n");expect("\"" W(REQ) "\":\"" W(DATETIME) "\""); tx.clear();datetime();expect(EXPECT_BOARD " Scientific Calculator");
#if defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    tx.clear(); Serial.attached=false; loop(); assert(tx.empty());
    Serial.attached=true; loop(); expect("\"" W(REQ) "\":\"" W(DATETIME) "\"");
    tx.clear(); datetime(); expect(EXPECT_BOARD " Scientific Calculator");
#endif
    std::cout<<"Arduino calculator handshake, arithmetic, info, pi and reconnect passed\n";
}
