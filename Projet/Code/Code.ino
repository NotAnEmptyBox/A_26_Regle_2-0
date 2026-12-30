

#define ledPin 12
#define buzzerPin 22
#define btnPin 1

#define encAPin 10
#define encBPin 11
#define encbtnPin 3

#define SI  5
#define SCL 4
#define CS  14
#define RS  13

#define backLightPin 0

#define MIDDLE_DOT ((char)0xA5)
#define BAR ((char)0xDB)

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
  if(now - lastBlink >= blinkDelay){
    lastBlink = now;
    cursorPhase = !cursorPhase;
    command(cursorPhase ? 0x0E : 0x0C);   // underline on / off
  }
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

const int8_t encTable[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
uint8_t prevAB;
int8_t acc = 0;
int8_t position = 0;
bool lastEncbtn = false;
unsigned long lastEncbtnTime = 0;
bool toggle = true;

bool encUpdate(){
  bool stepped = false;
  uint8_t ab = (digitalRead(encAPin) << 1) | digitalRead(encBPin);
  if (ab != prevAB) {
    acc += encTable[(prevAB << 2) | ab];
    prevAB = ab;
    if (acc >= 4) {
      position++; acc = 0; Serial.println(position);
      stepped = true;
    }
    else if (acc <= -4) {
      position--; acc = 0; Serial.println(position);
      stepped = true;
    }
    position = constrain(position, 0, 23);
  }

  bool btn = !digitalRead(encbtnPin);
  if (btn != lastEncbtn && millis() - lastEncbtnTime > 20) {
    lastEncbtnTime = millis();
    lastEncbtn = btn;
    if (btn){
      toggle = !toggle;
      stepped = true;
    }
  }

  return stepped;
}

bool btnHeld = false;


long now = 0;
long lastBtnTime = 0;
long timeUnit = 100; // ms
constexpr uint8_t dashGap = 3;
constexpr uint8_t sendGap = 10;
constexpr uint8_t clearGap = 20;
constexpr uint8_t menuGap = 30;
constexpr uint8_t cancelGap = 40;
constexpr uint8_t letterGap = 3;
constexpr uint8_t wordGap = 7;
bool letterEnd = false;
bool wordEnd = true;
constexpr uint8_t maxLen = 25;
char msg[maxLen];
char morseText[16];

uint8_t len = 0;

uint8_t morse = 1;


// Index: Morse pattern with leading 1 marker (0 = dot, 1 = dash).
// Value: your 6-bit code (0 = no character / invalid).
const uint8_t morseToCode[256] = {
   0,  0,  5, 20,  9,  1, 14, 13, 19, 21, 18, 23,  4, 11,  7, 15,  // 0-15
   8, 22,  6,  0, 12,  0, 16, 10,  2, 24,  3, 25, 26, 17,  0,  0,  // 16-31
  32, 31,  0, 30,  0,  0,  0, 29,  0,  0, 43,  0,  0,  0,  0, 28,  // 32-47
  33, 45,  0,  0,  0,  0,  0,  0, 34,  0,  0,  0, 35,  0, 36, 27,  // 48-63
   0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 39,  0,  0,  0,  // 64-79
   0,  0,  0,  0,  0, 38,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  // 80-95
   0, 42,  0,  0,  0,  0,  0,  0,  0,  0,  0, 40,  0,  0,  0,  0,  // 96-111
   0,  0,  0, 44,  0,  0,  0,  0, 41,  0,  0,  0,  0,  0,  0,  0   // 112-127
};

// Index: 6-bit code. Value: the character to show on the LCD.
const char codeToChar[46] = {
  '\0',                                                    // 0  = end / padding
  'A','B','C','D','E','F','G','H','I','J','K','L','M',     // 1-13
  'N','O','P','Q','R','S','T','U','V','W','X','Y','Z',     // 14-26
  '0','1','2','3','4','5','6','7','8','9',                 // 27-36
  ' ',                                                     // 37
  '.','?','!',':','-','+',',','='                          // 38-45
};

void addChar(char c){
  if(len < maxLen){
    msg[len] = c;
    len ++;
  }
}

void cursorChar(char c){
  if(len < maxLen){
    msg[len] = c;
  }  
}

void clearMsg(){
  morse = 1;
  len = 0;
  wordEnd = true;
  letterEnd = true;
}

void printMsg(int8_t line = 0, uint8_t start = 0){
  printLine(line, msg, _min(len+1, maxLen), start);
}

void newChar(){
  morse = 1;
}

void newDot(){
  if(morse < 128){
    morse = morse << 1;  // up to 7 elements; a 7-element pattern is just not a character
  }
  else{
    // 8th element = error: drop the pattern and the last character
    morse = 1;
    if(len > 0) len--;
    wordEnd = true;
  }
}

void dot(){
  morse = morse | 0; 
  
}

void dash(){
  morse = morse | 1;

}

char getMorseChar(){
  return codeToChar[morseToCode[morse]];
}

void printMorse(int8_t line = 1){
  
  uint8_t firstBit = 8;
  for(int8_t i = 7; i >= 0; i --){
    uint8_t bit = morse >> i & 1;
    if(firstBit != 8){
      morseText[firstBit - 1 - i] = bit ? '-' : MIDDLE_DOT;
    }
    else if(bit){
      firstBit = i;
    }
    
  }
  for(uint8_t i = firstBit; i < 16; i++){
    morseText[i] = ' ';
  }

  printLine(line, morseText, 16);
}

long holdTime = 0;

uint8_t action = 0; // 0 : write, 1 : send, 2 : clear, 3 : menu, 4 : cancel

void printHoldTime(){
  const char *text;
  switch(action){
    case 1 :
      text = "SEND";
      break;
    case 2 :
      text = "CLEAR";
      break;
    case 3 :
      text = "MENU";
      break;
    case 4 :
      text = "CANCEL";
      break;
  }
  printText(0, text);
  uint8_t nbSegment = 16*static_cast<float>(holdTime) / (cancelGap * timeUnit);
  for(uint8_t i = 0; i < 16; i ++){
    morseText[i] = (nbSegment > i) ? BAR : ' ';
  }
  printLine(1, morseText, 16);
}

void updateMorseScreen(){
  if(action == 0){
    char morseChar = getMorseChar();
    if(morseChar == '\0'){
      cursorChar(' ');
    }
    else{
      cursorChar(morseChar);
    }
    uint8_t offset = len + 1 == maxLen ? 15 : 14;
    printMsg(0, _max(len - offset, 0));
    printMorse();

    if(len < maxLen){
      showCursor();
      setCursor(0, _min(len, offset));
    }
    else{
      hideCursor();
    }
  }
  else{
    hideCursor();
    printHoldTime();
  }
  
  
}

void setup() {
  Serial.begin(115200);

  //LCD
  initDisplay();

  ledcAttach(backLightPin, 25000, 8);

  printText(0, "Hello");
  printText(1, "Ruler test");

  setBackLight(0);

  // Led, buzzer, btn
  pinMode(ledPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, HIGH);
  pinMode(btnPin, INPUT_PULLUP);

  // Encoder

  pinMode(encAPin , INPUT_PULLUP);
  pinMode(encBPin, INPUT_PULLUP);
  pinMode(encbtnPin, INPUT_PULLUP);
  prevAB = (digitalRead(encAPin) << 1) | digitalRead(encBPin);

}

bool btnDebounceState = false;
long btnDebounceTime = 0;
constexpr long btnDebounceDelay = 10; 
bool btnHold = false;

enum Windows {
  Preview,
  Write,
  MainMenu, // Option : history, name : xxxxxx(current name), Time unit : 50-500 (default : 100), led : 0-10, volume : 0-10, pitch : 0-10, backlight : 0-10
  HistoryMenu,
  NameMenu
}

void loop() {

  now = millis();
  bool btnRead = !digitalRead(btnPin);
  if(btnRead != btnDebounceState){
    btnDebounceState = btnRead;
    btnDebounceTime = now;
  }
  else if(now > btnDebounceTime + btnDebounceDelay) {
    btnHold = btnDebounceState;
  }
  bool btnSwitch = btnHold != btnHeld;

  if(btnSwitch) lastBtnTime = now;

  long btnTimeGap = now - lastBtnTime;

  
  if(btnHold){
    if(letterEnd){
      newChar();
      action = 0;
    }

    if(btnSwitch){
      newDot();
    }
    holdTime = btnTimeGap;
    if(btnTimeGap >= cancelGap * timeUnit){
      action = 4;
    }
    else if(btnTimeGap >= menuGap * timeUnit){
      action = 3;
    }
    else if(btnTimeGap >= clearGap * timeUnit){
      action = 2;
    }
    else if(btnTimeGap >= sendGap * timeUnit){
      action = 1;
      letterEnd = true;
      morse = 1;
    }
    else if(btnTimeGap >= letterGap * timeUnit){
      dash();
    }
    else{
      dot();
    }

    letterEnd = false;  
  }
  else{
    if(action == 0){
      if(btnTimeGap >= letterGap * timeUnit && !letterEnd){
            char morseChar = getMorseChar();
            if(morseChar != '\0'){
              addChar(morseChar);
              wordEnd = false;
            }
            letterEnd = true;
            morse = 1;
            
          }
          if(btnTimeGap >= wordGap * timeUnit && !wordEnd && len + 1 < maxLen){
            addChar(' ');
            wordEnd = true;
          }
    }
    else if(btnSwitch){
      switch(action) {
        case 1 :
          // Send the message
          clearMsg();
          break;
        case 2 :
          clearMsg();
          break;
        case 3 :
          // Menu toggle here
          break;
        case 4 :
          // Nothing
          break;
      }
      action = 0;
    }
    
  }

  updateMorseScreen();
  updateCursorBlink(now);

  if(btnSwitch){

    // Button feedback
    if(btnHold){
      digitalWrite(ledPin, LOW); // open led
      tone(buzzerPin, 500);
    }
    else{
      noTone(buzzerPin);
      digitalWrite(ledPin, HIGH); // close led
      digitalWrite(buzzerPin, HIGH);
    }

    // Morse
    lastBtnTime = now;
  }


  btnHeld = btnHold;

  bool stepped = encUpdate();

  if(stepped){
    float lightLevel = toggle ? (position/24.0f) : 0.0f;
    setBackLight(lightLevel);
  }
}
