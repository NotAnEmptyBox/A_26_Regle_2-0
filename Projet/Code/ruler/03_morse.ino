// ---------- Morse key and timing ----------

bool btnHeld = false;
bool btnDebounceState = false;
long btnDebounceTime = 0;
constexpr long btnDebounceDelay = 10;
bool btnHold = false;

long now = 0;
long lastBtnTime = 0;
int16_t timeUnit = 100; // ms
int16_t holdStep = 500; // ms, gap between the hold actions
constexpr uint8_t dashGap = 3;
constexpr uint8_t letterGap = 3;
constexpr uint8_t wordGap = 7;
bool letterEnd = false;
bool wordEnd = true;
constexpr uint8_t maxLen = 30;
constexpr uint8_t nameMaxLen = 6;
char msg[maxLen + 1];
char deviceName[nameMaxLen + 1] = "NAME";
char nameEdit[nameMaxLen + 1];
char morseText[16];

// the Morse writing works on the message or on the name being edited
char *buf = msg;
uint8_t capacity = maxLen;
uint8_t msgLen = 0;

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
  if(len < capacity){
    buf[len] = c;
    len ++;
  }
}

void cursorChar(char c){
  if(len < capacity){
    buf[len] = c;
  }
}

void clearMsg(){
  morse = 1;
  len = 0;
  wordEnd = true;
  letterEnd = true;
}

void printMsg(int8_t line = 0, uint8_t start = 0){
  printLine(line, buf, _min(len+1, capacity), start);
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

void printMorse(bool showName, int8_t line = 1){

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
  if(showName){
    uint8_t nameLen = strlen(deviceName);
    memcpy(morseText + 16 - nameLen, deviceName, nameLen);
  }

  printLine(line, morseText, 16);
}
