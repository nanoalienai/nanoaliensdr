#include <SPI.h>
#include <RF24.h>

// Companion receiver for the NEXUS nRF24 packet test.
// Verify CE/CSN and SPI pins for your board before wiring.
RF24 radio(4, 5);
const uint8_t address[6] = "NXST1";

void setup() {
  Serial.begin(115200);
  if (!radio.begin() || !radio.isChipConnected()) {
    Serial.println("nRF24 not detected");
    while (true) delay(1000);
  }
  radio.setAutoAck(true);
  radio.setRetries(5, 10);
  radio.setDataRate(RF24_250KBPS);
  radio.setPALevel(RF24_PA_MIN);
  radio.setChannel(76);
  radio.enableDynamicPayloads();
  radio.openReadingPipe(1, address);
  radio.startListening();
  Serial.println("NEXUS peer receiver ready on channel 76");
}

void loop() {
  if (!radio.available()) return;
  uint8_t size = radio.getDynamicPayloadSize();
  if (size == 0 || size > 32) {
    radio.flush_rx();
    return;
  }
  uint8_t payload[32] = {};
  radio.read(payload, size);
  Serial.print("RX ");
  for (uint8_t i = 0; i < size; ++i) Serial.write(payload[i]);
  Serial.println();
}