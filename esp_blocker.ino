#include <WiFi.h>
#include <WiFiUdp.h>

// SSID of your network
char ssid[] = "xxxxx";
// Password of your WPA Network
char pass[] = "xxxxx";

char buffer[255];
const int PORT = 53;
WiFiUDP udp;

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
  int pack = udp.parsePacket();
  if (pack > 0) {
    int length = udp.read(buffer, 254);
    buffer[length] = '\0';
    Serial.print("Message: ");
    for (int i = 0; i < length; i++) {
      Serial.printf("%02X ", (uint8_t)buffer[i]);
    }
    Serial.println();
  }
}
