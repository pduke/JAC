#include <Arduino.h>
#include "JACClient.h"
#include <string>
#include <cassert>
#include <iostream>
Mock Serial; static std::string tx,rx; static size_t pos; static unsigned long now; static int led;
size_t Mock::write(uint8_t c){tx+=char(c);return 1;}
int Mock::available(){return pos<rx.size();}
int Mock::read(){return pos<rx.size()?static_cast<unsigned char>(rx[pos++]):-1;}
unsigned long millis(){return now;} void pinMode(int,int){} void digitalWrite(int,int v){led=v;}
void setup(); void loop();
int main(){setup();loop();assert(tx=="{\"REQ\":\"DATETIME\"}\n"); tx.clear();rx="{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"4\",\"HOUR\":\"7\",\"MINUTE\":\"0\",\"SECOND\":\"0\",\"WEEKDAY\":\"5\"}\n";loop();assert(tx.find("\"REQ\":\"BLANK\"")!=std::string::npos);assert(tx.find("\"REQ\":\"ADDSWITCH\"")!=std::string::npos);assert(tx.find("\"REQ\":\"ADDLINE\"")!=std::string::npos);assert(tx.find("\"GRAVITY\":\"CENTER\"")!=std::string::npos);assert(tx.find("\"REQ\":\"ADDSPACE\",\"WEIGHT\":\"1\"")!=std::string::npos);assert(tx.find("\"ID\":\"1\",\"TEXT\":\"0\",\"SIZE\":\"LARGE\"")!=std::string::npos);tx.clear();rx+="{\"REP\":\"DISCONNECT\"}\n{\"REP\":\"CONNECT\"}\n";loop();assert(tx=="{\"REQ\":\"DATETIME\"}\n");tx.clear();rx+="{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"4\",\"HOUR\":\"7\",\"MINUTE\":\"0\",\"SECOND\":\"0\",\"WEEKDAY\":\"5\"}\n";loop();assert(tx.find("\"REQ\":\"BLANK\"")!=std::string::npos);tx.clear();now=1000;loop();assert(tx.find("\"TEXT\":\"1\"")!=std::string::npos);tx.clear();rx+="{\"REP\":\"ACTION\",\"ID\":\"2\"}\n{\"REP\":\"ACTION\",\"ID\":\"3\",\"STATE\":\"ON\"}\n";loop();assert(tx.find("\"TEXT\":\"0\"")!=std::string::npos);assert(led==1);tx.clear();assert(!jac_setstyle(5));assert(!jac_fgcolor(F("FFFFFF")));assert(!jac_bgcolor(JAC_DEFAULT));assert(!jac_send());assert(tx=="{\"REQ\":\"SETSTYLE\",\"ID\":\"5\",\"FGCOLOR\":\"FFFFFF\",\"BGCOLOR\":\"DEFAULT\"}\n");tx.clear();
#ifdef __AVR__
assert(!jac_setmode_P(NULL)); assert(!jac_title(F("BM328")));
#else
assert(!jac_setmode(static_cast<const char *>(NULL))); assert(!jac_title("BM328"));
#endif
assert(!jac_send()); assert(tx=="{\"REQ\":\"SETMODE\",\"TITLE\":\"BM328\"}\n"); std::cout<<"Mock Arduino smoke test passed\n";}
