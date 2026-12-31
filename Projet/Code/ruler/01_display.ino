static void sendByte(unsigned char b) {
  for (int i = 0; i < 8; i++) {
    digitalWrite(SI, (b & 0x80) ? HIGH : LOW);   // MSB first
    b <<= 1;
    digitalWrite(SCL, LOW);
    digitalWrite(SCL, HIGH);
    digitalWrite(SCL, LOW);
  }
}

void command(unsigned char c) {
  digitalWrite(RS, LOW);
  digitalWrite(CS, LOW);
  sendByte(c);
  digitalWrite(CS, HIGH);
  digitalWrite(RS, HIGH);
}

void data(unsigned char d) {
  digitalWrite(RS, HIGH);
  digitalWrite(CS, LOW);
  sendByte(d);
  digitalWrite(CS, HIGH);
}

bool cursorVisible = false;
bool cursorPhase = false;
bool cursorSolid = false; // the underline stays on and stops blinking
uint32_t lastBlink = 0;
constexpr uint32_t blinkDelay = 250;
uint8_t cursorRow = 0;
uint8_t cursorCol = 0;

void setCursor(uint8_t line, uint8_t col) {
  command(0x80 | (line * 0x40 + col));
}

void showCursor(){
    cursorVisible = true;

}

void hideCursor(){
    cursorVisible = false;
    if(cursorPhase){
      command(0x0C);
      cursorPhase = false;
    }
}

void updateCursorBlink(uint32_t now){
  if(!cursorVisible) return;
  if(cursorSolid){
    if(!cursorPhase){
      cursorPhase = true;
      command(0x0E);
    }
    return;
  }
  if(now - lastBlink >= blinkDelay){
    lastBlink = now;
    cursorPhase = !cursorPhase;
    command(cursorPhase ? 0x0E : 0x0C);   // underline on / off
  }
}

void restartBlink(){
  lastBlink = millis();
  cursorPhase = true;
  command(0x0E);
}

char lastScreenState[32];

void printLine(int8_t line, const char *s, uint8_t length, uint8_t start = 0) {
  if (start > length) start = length;
  int8_t next = -1;                       // column the address counter points at now
  for (uint8_t i = 0; i < 16; i++) {
    char newC = (start + i < length) ? s[start + i] : ' ';
    char &c = lastScreenState[i + 16 * line];
    if (c != newC) {
      if (next != i) command(0x80 | (line * 0x40 + i));   // jump after a skipped column
      data(newC);
      c = newC;
      next = i + 1;
    }
  }
}

void printText(int8_t line, const char *s){
  printLine(line, s, strlen(s));
}

void setBackLight(float level){
  level = constrain(level, 0.0f, 1.0f);
  uint32_t duty = (uint32_t)(powf(level,2.2f)*255.0f + 0.5f);
  ledcWrite(backLightPin, duty);
}

void initDisplay() {
  pinMode(SI, OUTPUT);
  pinMode(SCL, OUTPUT);
  pinMode(CS, OUTPUT);
  pinMode(RS, OUTPUT);
  digitalWrite(CS, HIGH);
  digitalWrite(RS, HIGH);
  digitalWrite(SCL, LOW);

  delay(50);          // wait after power-up / reset (RST is on EN)
  command(0x30);      // wake up
  delay(2);
  command(0x30);
  command(0x30);
  command(0x39);      // function set
  command(0x14);      // internal oscillator frequency
  command(0x56);      // power control (booster on)
  command(0x6D);      // follower control
  command(0x70);      // contrast
  command(0x0C);      // display on
  command(0x06);      // entry mode
  command(0x01);      // clear
  delay(10);
}
