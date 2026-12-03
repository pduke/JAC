/* JAC - JSON Automation Console
 * File: SerialSmokeTest.ino
 * Description: Initial physical serial test; no JAC library required.
 * Author: Paul Duke
 * Created: 2026-12-02
 * SPDX-License-Identifier: MIT
 */
#include <Arduino.h>
#include <string.h>
#include <stdio.h>
static char rx[192];
static unsigned used;
static bool discard, ready, enabled;
static unsigned long lastProbe, lastUpdate, count;
static void paint() {
  Serial.println(F("{\"REQ\":\"BLANK\"}"));
  Serial.println(F("{\"REQ\":\"ADDTEXT\",\"TEXT\":\"JAC serial smoke test\",\"SIZE\":\"LARGE\"}"));
  Serial.println(F("{\"REQ\":\"NEWLINE\"}"));
  Serial.println(F("{\"REQ\":\"ADDTEXT\",\"ID\":\"1\",\"TEXT\":\"Counter: 0\"}"));
  Serial.println(F("{\"REQ\":\"NEWLINE\"}"));
  Serial.println(F("{\"REQ\":\"ADDBUTTON\",\"ID\":\"2\",\"TEXT\":\"Reset counter\"}"));
  Serial.println(F("{\"REQ\":\"ADDSWITCH\",\"ID\":\"3\",\"TEXT\":\"Board LED\"}"));
}
static void update() {
  char wire[96];
  snprintf(wire,sizeof wire,"{\"REQ\":\"SETTEXT\",\"ID\":\"1\",\"TEXT\":\"Counter: %lu\"}",count);
  Serial.println(wire);
}
static void process() {
  // Smoke test recognizes the Linux console's compact replies; not a general JSON parser.
  if (!ready && strstr(rx,"\"REP\":\"DATETIME\"")) {ready=true;paint();lastUpdate=millis();}
  else if (ready && strstr(rx,"\"REP\":\"ACTION\"")) {
    if(strstr(rx,"\"ID\":\"2\"")){count=0;update();}
    if(strstr(rx,"\"ID\":\"3\"")){enabled=strstr(rx,"\"STATE\":\"ON\"")!=NULL;digitalWrite(LED_BUILTIN,enabled?HIGH:LOW);}
  }
}
void setup() {
  pinMode(LED_BUILTIN,OUTPUT);
  digitalWrite(LED_BUILTIN,LOW);
  Serial.begin(115200);
  lastProbe=millis()-1000UL;
}
void loop() {
  // Native USB boards should wait for the host to open Serial without blocking.
  if (!Serial) {ready=false;used=0;discard=false;return;}
  while(Serial.available()) {
    int c=Serial.read();
    if(c=='\n') {if(!discard){rx[used]=0;process();}used=0;discard=false;}
    else if(c!='\r'&&!discard) {if(used<sizeof rx-1)rx[used++]=(char)c;else discard=true;}
  }
  unsigned long now=millis();
  if(!ready && now-lastProbe>=1000UL){lastProbe=now;Serial.println(F("{\"REQ\":\"DATETIME\"}"));}
  if(ready && now-lastUpdate>=1000UL){lastUpdate=now;++count;update();}
}
