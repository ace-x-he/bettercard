#include <bluefruit.h>
#include <ctype.h>

const uint8_t PINS[11] = {D0, D1, D2, D3, D4, D5, D6, D10, D9, D8, D7};

BLEUart bleuart;

char text[65] = "WRITE TEXT HERE";
char incoming[65];
uint8_t inLen = 0;
uint32_t lastByte = 0, lastScroll = 0;
int pos = 0;
bool frame[7][15];

// the above is defining the pins, 7-10 are reversed for real routing.
// bleuart is the Nordic uart service to receive text from the bluefruit app.
// text stores the scrolling message, incoming is buffer, pos is the scroll offset

const uint8_t FONT[59][5] = {
  {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},
 {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0,5,3,0,0},
 {0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{8,0x2A,0x1C,0x2A,8},{8,8,0x3E,8,8},
 {0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},
 {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
 {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},
 {0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},{0,0x56,0x36,0,0},
 {0,8,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x41,0x22,0x14,8,0},{2,1,0x51,9,6},
 {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
 {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,1,1},{0x3E,0x41,0x41,0x51,0x32},
 {0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},
 {0x7F,0x40,0x40,0x40,0x40},{0x7F,2,4,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
 {0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
 {1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x7F,0x20,0x18,0x20,0x7F},
 {0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x51,0x49,0x45,0x43}
};

// a bitmap table for ascii character

void show(int n) {
  int cathode = n /10, anode = n % 10;
  if (anode >= cathode) anode++;
  digitalWrite(PINS[anode], HIGH);
  pinMode(PINS[anode], OUTPUT);
  digitalWrite(PINS[cathode], LOW);
  pinMode(PINS[cathode], OUTPUT);
  delayMicroseconds(100);
  pinMode(PINS[anode], INPUT);
  pinMode(PINS[cathode], INPUT);
}

// cathode picks the ground pin and anode picks the power pin, it also skips pairs where a pin would connect to itself. 
// Charlieplexing sets the anode high and cathode low while the others are high impedance to only let current flow through that led

void render() {
  int width = strlen(text) * 6;
  for (int x = 0; x < 15; x++) {
    int col = pos + x - 15;
    uint8_t bits = 0;
    if (col >= 0 && col < width && col % 6 < 5) {
      char ch = toupper((unsigned char)text[col / 6]);
      if (ch >= ' ' && ch <= 'Z') bits = FONT[ch - ' '][col % 6 ];
    }
    for (int y = 0; y < 7; y++) frame[y][x] = bits & (1 << y);
  }
}

// allocates 6 columns per character. maps the window to each display column to the scrolling text. finds the character, converts to uppercase, fetches its column from the bitmap table, and unpacks it.

void readPhone() {
  while (bleuart.available()) {
    char ch = bleuart.read();
    if (ch != '\r' && ch != '\n' && inLen < sizeof(incoming) - 1) incoming[inLen++] = ch;
    lastByte = millis();
  }
  if (inLen && millis() - lastByte > 150) {
    incoming[inLen] = '\0';
    strcpy(text, incoming);
    inLen = 0;
    pos = 0;
  }
}

// reads incoming data without pausing the screen. after 150ms silence it terminates the buffer and resets the pos and copies it into text

void setup() {
  for (int i = 0; i < 11; i++) pinMode(PINS[i], INPUT);

  Bluefruit.begin();
  Bluefruit.setName("LED CARD");
  bleuart.begin();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addService(bleuart);
  Bluefruit.ScanResponse.addName();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(800, 800);
  Bluefruit.Advertising.start(0);
}

void loop() {
  readPhone();

  if (millis() - lastScroll >= 100) {
    lastScroll = millis();
    render();
    pos = (pos + 1) % (strlen(text) * 6 + 15);
  }

  for (int n = 0; n < 105; n++)
    if (frame[n/15][n % 15]) show(n);
  delayMicroseconds(100);
}

// setup starts all pins as input, configures ble and uart, sets a advertising intervala.
// loop polls for new text. every 100ms it calls rendere and advances the pos by 1 column, wrapping the entire message.
// scans all 105 leds, flashing the pixels in frame so you cant tell. almost like pwm dimming.