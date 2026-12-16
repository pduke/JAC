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
#else
#define EXPECT_BOARD "Arduino"
#endif
Mock Serial;
static std::string tx,rx;
static size_t pos;
static unsigned long now;
size_t Mock::write(uint8_t c){tx+=char(c);return 1;}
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
    setup();loop(); expect("{\"" W(REQ) "\":\"" W(DATETIME) "\"}\n"); tx.clear();
    datetime(); expect(EXPECT_BOARD " Scientific Calculator"); expect(EXPECT_BOARD " | Software FP"); expect("\"" W(REQ) "\":\"" W(SETTITLE) "\"");
    tx.clear();key(2);key(K_ADD);key(3);key(K_EQ); expect("\"" W(ID) "\":\"1\",\"" W(TEXT) "\":\"5\"");
    tx.clear();key(K_INFO);expect(EXPECT_BOARD " Hardware information");expect("115200");key(K_INFO);expect(EXPECT_BOARD " Scientific Calculator");
    tx.clear();key(K_INFO+1);expect("Easy as π");key(K_INFO+4);expect("3.14159265358979323846264338327950288419716939937510");key(K_INFO+1);expect(EXPECT_BOARD " Scientific Calculator");
    tx.clear();feed("{\"" W(REP) "\":\"" W(DISCONNECT) "\"}\n");feed("{\"" W(REP) "\":\"" W(CONNECT) "\"}\n");expect("\"" W(REQ) "\":\"" W(DATETIME) "\""); tx.clear();datetime();expect(EXPECT_BOARD " Scientific Calculator");
    std::cout<<"Arduino calculator handshake, arithmetic, info, pi and reconnect passed\n";
}
