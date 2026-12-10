#include <WiFi.h>
#include <WiFiUdp.h>
#include "secrets.h"
#include <stdlib.h>
// SSID of your network
char ssid[] = USERNAME;
// Password of your WPA Network
char pass[] = PASSWORD;
const int SLOTS = 8;
struct Slot {
  bool used;
  uint8_t idHi, idLo;
  IPAddress ip;
  uint16_t port;
  unsigned long startMs;
};

Slot room[SLOTS];

const char* blocked[] = {
  "youtube.com",
  "reddit.com", 
};

char buffer[512];
IPAddress upstream(1, 1, 1, 1);
const int PORT = 53;
WiFiUDP udp;

const uint8_t blocked_answer[16] = {
  0xC0, 0x0C,
  0x00, 0x01,
  0x00, 0x01,
  0x00, 0x00, 0x00, 0x3C,
  0x00, 0x04,
  0x00, 0x00, 0x00, 0x00
};



const uint8_t blocked_answer_QA[28] = {
  0xC0, 0x0C,
  0x00, 0x1C,
  0x00, 0x01,
  0x00, 0x00, 0x00, 0x3C,
  0x00, 0x10,
  0x00, 0x00, 0x00, 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

int Free_slot()
{
  for(int i=0;i<SLOTS;++i)
  {
    if(room[i].used==false)
    {
      return i;
    }
  }
  return -1;
}

bool verify_domain(char* query) {
  int blocked_size = sizeof(blocked) / sizeof(blocked[0]);
  int query_len = strlen(query);
  for (int i = 0; i < blocked_size; ++i) {
    int blocked_len = strlen(blocked[i]);
    if (query_len - blocked_len >= 0) {
      char* tail = query + (query_len - blocked_len);
      if (strcmp(tail, blocked[i]) == 0) {
        if (query_len == blocked_len || *(tail - 1) == '.') {
          return true;
        }
      }
    }
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, pass);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.println(".");
    delay(1000);
  }

  Serial.println("Connected to " + WiFi.localIP().toString());
  udp.begin(PORT);
  Serial.println("Listening on Port: " + String(PORT));
}

void loop() {
  char nam[256];
  int n = 0;
  int pack = udp.parsePacket();

  for(int i=0;i<SLOTS;++i)
  {
    if(room[i].used && millis() - room[i].startMs>2000)
    {
      room[i].used=false;
    }
  }
  if (pack > 0) {
    int length = udp.read(buffer, 480);
    buffer[length] = '\0';
    Serial.println("Connection to: " + String(udp.remoteIP()));
    Serial.println(" On Port:  " + String(udp.remotePort()));
    if(udp.remoteIP()==upstream)
    {
      Serial.println(" From 1.1.1.1");
      uint8_t slot=static_cast <uint8_t>(buffer[1]);
      if(buffer[0]==0x00 && slot< SLOTS && room[slot].used)
      {
          buffer[0]=room[slot].idHi;
          buffer[1]=room[slot].idLo;
          room[slot].used=false;
          udp.beginPacket(room[slot].ip,room[slot].port);
          udp.write((const uint8_t*)buffer, length);
          udp.endPacket();

      }


      return;
    }
    Serial.print("Message: ");

    int i = 12;
    while (i < length && buffer[i] != 0) {
      int step = (uint8_t)buffer[i];
      i++;

      while (step > 0 && i < length) {
        Serial.print(buffer[i]);
        if (n < 250) {
          nam[n++] = tolower((unsigned char)buffer[i]);
        }
        i++;
        step--;
      }

      if (buffer[i] != 0 && n < 250) {
        nam[n++] = '.';
        Serial.print(".");
      }
    }
    nam[n++] = '\0';

    int qEnd = i + 5;
    int outLen = length;
    bool found = verify_domain(nam);


  if(found)
  {
      buffer[2] = buffer[2] | 0x80;
      buffer[3] = buffer[3] | 0x80;
       buffer[10] = 0x00;
      buffer[11] = 0x00;
       buffer[6] = 0x00;
      buffer[7] = 0x01;
     if (buffer[i + 1] == 0x00 && buffer[i + 2] == 0x01 && qEnd <= length) {
    
     
      memcpy(buffer + qEnd, blocked_answer, sizeof(blocked_answer));
      outLen = qEnd + (int)sizeof(blocked_answer);
      udp.beginPacket(udp.remoteIP(), udp.remotePort());
      udp.write((const uint8_t*)buffer, outLen);
      udp.endPacket();
    } 
    else if (buffer[i + 1] == 0x00 && buffer[i + 2] == 0x1C && qEnd <= length) {
      memcpy(buffer + qEnd, blocked_answer_QA, sizeof(blocked_answer_QA));
      outLen = qEnd + (int)sizeof(blocked_answer_QA);
      udp.beginPacket(udp.remoteIP(), udp.remotePort());
      udp.write((const uint8_t*)buffer, outLen);
      udp.endPacket();
    }
    else if (qEnd <= length) {
      buffer[7] = 0x00;
      udp.beginPacket(udp.remoteIP(), udp.remotePort());
      udp.write((const uint8_t*)buffer, qEnd);
      udp.endPacket();
}
  }
  else
  {
      int index=Free_slot();
      if(index==-1)
      {
        return;
      }
      room[index].port=udp.remotePort();
      room[index].ip=udp.remoteIP();
      room[index].used=true;
      room[index].startMs=millis();
      room[index].idHi=buffer[0];
      room[index].idLo=buffer[1];
      buffer[0]=0x00;
      buffer[1]=index;
       udp.beginPacket(upstream, 53);
      udp.write((const uint8_t*)buffer, length);
      udp.endPacket();
  }
   
   

    Serial.println();
  }
}