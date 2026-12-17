#pragma once
#include <stdint.h>
#include <stddef.h>
class __FlashStringHelper;
#define F(x) reinterpret_cast<const __FlashStringHelper *>(x)
#define LED_BUILTIN 13
#define OUTPUT 1
#define LOW 0
#define HIGH 1
class Stream { public: virtual size_t write(uint8_t)=0; virtual int available()=0; virtual int read()=0; };
class Mock : public Stream {public: size_t write(uint8_t) override; int available() override; int read() override; void begin(unsigned long) {} bool attached=true; bool dtr() const {return attached;} operator bool() const {return attached;} };
extern Mock Serial;
unsigned long millis();
unsigned long micros();
void pinMode(int,int); void digitalWrite(int,int);
