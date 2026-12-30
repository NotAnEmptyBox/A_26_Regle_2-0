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


// ---------- Encoder ----------

const int8_t encTable[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
constexpr int8_t encDir = 1; // 1 : clockwise = next / higher, -1 : reversed
uint8_t prevAB;
int8_t acc = 0;
int8_t encDelta = 0;
bool encClick = false;
bool lastEncbtn = false;
unsigned long lastEncbtnTime = 0;

bool encUpdate(){
  encDelta = 0;
  encClick = false;
  uint8_t ab = (digitalRead(encAPin) << 1) | digitalRead(encBPin);
  if (ab != prevAB) {
    acc += encTable[(prevAB << 2) | ab];
    prevAB = ab;
    if (acc >= 4) {
      acc = 0;
      encDelta = encDir;
    }
    else if (acc <= -4) {
      acc = 0;
      encDelta = -encDir;
    }
  }

  bool btn = !digitalRead(encbtnPin);
  if (btn != lastEncbtn && millis() - lastEncbtnTime > 20) {
    lastEncbtnTime = millis();
    lastEncbtn = btn;
    if (btn){
      encClick = true;
    }
  }

  return encDelta != 0 || encClick;
}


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
constexpr uint8_t maxLen = 25;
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


// ---------- Windows and hold actions ----------

enum Windows {
  Preview,
  Write,
  MainMenu, // Option : history, name : xxxxxx(current name), Time unit : 50-500 (default : 100), led : 0-10, volume : 0-10, pitch : 0-10, backlight : 0-10
  HistoryMenu,
  NameMenu
};

Windows currentWindow = Write;

bool typing(){
  return currentWindow == Write || currentWindow == NameMenu;
}

long holdTime = 0;

uint8_t action = 0; // 0 : none. Write : 1 send, 2 clear, 3 menu, 4 cancel. Name : 1 save, 2 discard, 3 clear, 4 cancel. Menus : 1 save, 2 discard, 3 cancel

uint8_t lastAction(){
  return currentWindow == Write || currentWindow == NameMenu ? 4 : 3;
}

// every action comes one holdStep after the previous one, the first one a holdStep after the end of a dash
uint8_t holdAction(long t){
  long start = dashGap * timeUnit;
  if(t < start){
    return 0;
  }
  long n = (t - start) / holdStep;
  return n > lastAction() ? lastAction() : n;
}

void printHoldTime(){
  const char *text = "";
  if(currentWindow == Write){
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
  }
  else if(currentWindow == NameMenu){
    switch(action){
      case 1 :
        text = "SAVE";
        break;
      case 2 :
        text = "DISCARD";
        break;
      case 3 :
        text = "CLEAR";
        break;
      case 4 :
        text = "CANCEL";
        break;
    }
  }
  else{
    switch(action){
      case 1 :
        text = "SAVE";
        break;
      case 2 :
        text = "DISCARD";
        break;
      case 3 :
        text = "CANCEL";
        break;
    }
  }
  printText(0, text);
  long full = lastAction() * (long)holdStep;
  long elapsed = holdTime - dashGap * timeUnit;
  long nbSegment = 16 * elapsed / full;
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
    uint8_t offset = 14 + _max(len + 2 - capacity,0);
    printMsg(0, _max(len - offset, 0));
    printMorse(currentWindow == Write);

    if(len < capacity){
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


// ---------- Settings and outputs ----------

int16_t ledLevel = 10;
int16_t volume = 5;
int16_t pitch = 4;
int16_t backlight = 0;

int16_t power = 100; // %, master level for volume, led and backlight, changed by the encoder in Write
constexpr int16_t powerStep = 5;
constexpr int16_t powerMin = 0;

bool outputsDirty = true;
bool ledAttached = false;
bool buzzerAttached = false;
bool previewBeep = false;
uint32_t buzzerStopAt = 0;
constexpr uint16_t previewBeepTime = 200;
constexpr float volumeStepDb = 4.0f;

// notes of a C6 chord, pitch 4 is C5
const uint16_t pitchNotes[11] = {220, 262, 330, 392, 523, 659, 784, 1047, 1319, 1568, 1760};

uint32_t pitchFreq(){
  return pitchNotes[pitch];
}

void setLed(float level){
  level = constrain(level, 0.0f, 1.0f);
  uint32_t duty = (uint32_t)(powf(level,2.2f)*255.0f + 0.5f);
  if(duty == 0){
    if(ledAttached){
      ledcDetach(ledPin);
      ledAttached = false;
    }
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, HIGH);
    return;
  }
  if(!ledAttached){
    ledcAttach(ledPin, 5000, 8);
    ledAttached = true;
  }
  ledcWrite(ledPin, 255 - duty); // the led is active low
}

void buzzerOff(){
  if(buzzerAttached){
    ledcDetach(buzzerPin);
    buzzerAttached = false;
  }
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, HIGH);
}

// each volume step is volumeStepDb quieter than the one above, the master power scales the amplitude
void buzzerOn(uint32_t freq){
  float amplitude = volume == 0 ? 0.0f : powf(10.0f, -(10 - volume) * volumeStepDb / 20.0f) * (power / 100.0f);
  uint32_t duty = (uint32_t)(asinf(amplitude) / PI * 1023.0f + 0.5f); // 10 bits, the fundamental is sin(PI * duty), 50% is the loudest
  if(duty == 0){
    buzzerOff();
    return;
  }
  if(!buzzerAttached){
    ledcAttach(buzzerPin, freq, 10);
    buzzerAttached = true;
  }
  else{
    ledcChangeFrequency(buzzerPin, freq, 10);
  }
  ledcWrite(buzzerPin, duty);
}

void startBeep(uint32_t freq, uint16_t ms){
  buzzerOn(freq);
  previewBeep = true;
  buzzerStopAt = millis() + ms;
}

void startPreviewBeep(){
  startBeep(pitchFreq(), previewBeepTime);
}

void applyOutputs(){
  float p = power / 100.0f;
  setBackLight(backlight / 10.0f * p);
  bool ledOn = btnHold || currentWindow != Write;
  setLed(ledOn ? ledLevel / 10.0f * p : 0.0f);
}


// ---------- Menu ----------

enum ItemType : uint8_t {
  ItemWindow,
  ItemSlider
};

struct MenuItem {
  const char *title;
  ItemType type;
  int16_t *value;
  int16_t minValue;
  int16_t maxValue;
  int16_t step;
  Windows target;
  const char *text;
};

constexpr uint8_t menuCount = 8;

MenuItem menu[menuCount] = {
  {"HISTORY",   ItemWindow, nullptr,    0,   0,   0,  HistoryMenu, nullptr},
  {"NAME",      ItemWindow, nullptr,    0,   0,   0,  NameMenu,    deviceName},
  {"TIME UNIT", ItemSlider, &timeUnit,  50,  500, 10, MainMenu,    nullptr},
  {"LED",       ItemSlider, &ledLevel,  0,   10,  1,  MainMenu,    nullptr},
  {"VOLUME",    ItemSlider, &volume,    0,   10,  1,  MainMenu,    nullptr},
  {"PITCH",     ItemSlider, &pitch,     0,   10,  1,  MainMenu,    nullptr},
  {"BACKLIGHT", ItemSlider, &backlight, 0,   10,  1,  MainMenu,    nullptr},
  {"HOLD TIME", ItemSlider, &holdStep,  200, 950, 25, MainMenu,    nullptr}
};

int16_t menuBackup[menuCount];
uint8_t menuIndex = 0;
int8_t menuDir = 1;
bool menuEditing = false;
bool arrowPhase = true;
uint32_t lastArrowBlink = 0;

void restartArrowBlink(){
  lastArrowBlink = millis();
  arrowPhase = true;
}

void updateArrowBlink(uint32_t now){
  if(now - lastArrowBlink >= blinkDelay){
    lastArrowBlink = now;
    arrowPhase = !arrowPhase;
  }
}

// first visible option : the screen shows the new option and the one selected before it
uint8_t menuTop(){
  uint8_t top = menuDir > 0 ? (menuIndex > 0 ? menuIndex - 1 : 0) : menuIndex;
  return top < menuCount - 1 ? top : menuCount - 2;
}

void formatMenuLine(char *buf, uint8_t idx){
  const MenuItem &item = menu[idx];
  char mark = idx == menuIndex && !menuEditing && arrowPhase ? '>' : ' '; // the arrow blinks while scrolling, the underline while editing
  if(item.type == ItemSlider){
    snprintf(buf, 17, "%c%s : %d", mark, item.title, *item.value);
  }
  else if(item.text != nullptr){
    snprintf(buf, 17, "%c%s : %s", mark, item.title, item.text);
  }
  else{
    snprintf(buf, 17, "%c%s", mark, item.title);
  }
}

// column of the smallest digit of the value
uint8_t valueEndColumn(uint8_t idx){
  char digits[8];
  uint8_t n = snprintf(digits, sizeof(digits), "%d", *menu[idx].value);
  return 1 + strlen(menu[idx].title) + 3 + n - 1;
}

void drawMainMenu(){
  char buf[17];
  uint8_t top = menuTop();
  for(uint8_t row = 0; row < 2; row++){
    formatMenuLine(buf, top + row);
    printText(row, buf);
  }
  if(menuEditing){
    showCursor();
    setCursor(menuIndex - top, valueEndColumn(menuIndex));
  }
  else{
    hideCursor();
  }
}

void drawSubMenu(const char *text){
  printText(0, text);
  printText(1, "");
  hideCursor();
}

void menuMove(int8_t dir){
  int8_t next = menuIndex + dir;
  if(next < 0 || next >= menuCount){
    return;
  }
  menuIndex = next;
  menuDir = dir;
  restartArrowBlink();
}

void menuAdjust(int8_t dir){
  MenuItem &item = menu[menuIndex];
  int16_t old = *item.value;
  *item.value = constrain(old + dir * item.step, item.minValue, item.maxValue);
  if(*item.value == old){
    return;
  }
  outputsDirty = true;
  if(item.value == &pitch || item.value == &volume){
    startPreviewBeep();
  }
}

void openName(){
  msgLen = len;
  buf = nameEdit;
  capacity = nameMaxLen;
  len = 0;
  morse = 1;
  letterEnd = true;
  wordEnd = true;
}

void closeName(bool keep){
  if(keep){
    while(len > 0 && nameEdit[len - 1] == ' ') len--;
    if(len > 0){
      memcpy(deviceName, nameEdit, len);
      deviceName[len] = '\0';
    }
  }
  buf = msg;
  capacity = maxLen;
  len = msgLen;
  morse = 1;
}

void menuSelect(){
  MenuItem &item = menu[menuIndex];
  if(item.type == ItemSlider){
    menuEditing = true;
    restartBlink();
  }
  else{
    currentWindow = item.target;
    if(currentWindow == NameMenu){
      openName();
    }
  }
}

void openMenu(){
  for(uint8_t i = 0; i < menuCount; i++){
    if(menu[i].type == ItemSlider){
      menuBackup[i] = *menu[i].value;
    }
  }
  menuIndex = 0;
  menuDir = 1;
  menuEditing = false;
  currentWindow = MainMenu;
  outputsDirty = true;
  restartArrowBlink();
}

void saveMenu(){
  menuEditing = false;
  if(currentWindow == NameMenu){
    closeName(true);
  }
  power = 100;
  currentWindow = currentWindow == MainMenu ? Write : MainMenu;
  outputsDirty = true;
  restartArrowBlink();
}

void discardMenu(){
  menuEditing = false;
  if(currentWindow == MainMenu){
    for(uint8_t i = 0; i < menuCount; i++){
      if(menu[i].type == ItemSlider){
        *menu[i].value = menuBackup[i];
      }
    }
    currentWindow = Write;
  }
  else{
    if(currentWindow == NameMenu){
      closeName(false);
    }
    currentWindow = MainMenu;
  }
  outputsDirty = true;
  restartArrowBlink();
}

void handleEncoder(){
  if(action != 0){
    return;
  }
  if(currentWindow == Write){
    if(encDelta != 0){
      power = constrain(power + encDelta * powerStep, powerMin, 100);
      outputsDirty = true;
    }
  }
  else if(currentWindow == MainMenu){
    if(menuEditing){
      if(encDelta != 0) menuAdjust(encDelta);
      if(encClick){
        menuEditing = false;
        restartArrowBlink();
      }
    }
    else{
      if(encDelta != 0) menuMove(encDelta);
      if(encClick) menuSelect();
    }
  }
}

void runHoldAction(){
  if(currentWindow == NameMenu){
    switch(action){
      case 1 :
        saveMenu();
        break;
      case 2 :
        discardMenu();
        break;
      case 3 :
        clearMsg();
        break;
      case 4 :
        // Nothing
        break;
    }
  }
  else if(currentWindow == Write){
    switch(action){
      case 1 :
        // Send the message
        clearMsg();
        break;
      case 2 :
        clearMsg();
        break;
      case 3 :
        openMenu();
        break;
      case 4 :
        // Nothing
        break;
    }
  }
  else{
    switch(action){
      case 1 :
        saveMenu();
        break;
      case 2 :
        discardMenu();
        break;
      case 3 :
        // Nothing
        break;
    }
  }
}

void updateScreen(){
  if(typing()){
    updateMorseScreen();
  }
  else if(action != 0){
    hideCursor();
    printHoldTime();
  }
  else if(currentWindow == MainMenu){
    drawMainMenu();
  }
  else if(currentWindow == HistoryMenu){
    drawSubMenu("HISTORY");
  }
}

void setup() {
  Serial.begin(115200);

  //LCD
  initDisplay();

  ledcAttach(backLightPin, 25000, 8);

  printText(0, "HELLO");
  printText(1, "RULER TEST");

  // Led, buzzer, btn
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, HIGH);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, HIGH);
  pinMode(btnPin, INPUT_PULLUP);

  // Encoder

  pinMode(encAPin , INPUT_PULLUP);
  pinMode(encBPin, INPUT_PULLUP);
  pinMode(encbtnPin, INPUT_PULLUP);
  prevAB = (digitalRead(encAPin) << 1) | digitalRead(encBPin);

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
    if(typing()){
      if(letterEnd){
        newChar();
      }

      if(btnSwitch){
        newDot();
      }
    }
    holdTime = btnTimeGap;
    action = holdAction(btnTimeGap);
    if(typing()){
      if(action != 0){
        morse = 1;
      }
      else if(btnTimeGap >= dashGap * timeUnit){
        dash();
      }
      else{
        dot();
      }

      letterEnd = false;
    }
  }
  else{
    if(action == 0){
      if(typing()){
        if(btnTimeGap >= letterGap * timeUnit && !letterEnd){
          char morseChar = getMorseChar();
          if(morseChar != '\0'){
            addChar(morseChar);
            wordEnd = false;
          }
          letterEnd = true;
          morse = 1;

        }
        if(btnTimeGap >= wordGap * timeUnit && !wordEnd && len + 1 < capacity){
          addChar(' ');
          wordEnd = true;
        }
      }
      else if(btnSwitch){
        encDelta = 0;
        encClick = true;
        handleEncoder();
      }
    }
    else if(btnSwitch){
      runHoldAction();
      action = 0;
      letterEnd = true;
      wordEnd = true;
    }

  }

  updateScreen();
  updateCursorBlink(now);
  updateArrowBlink(now);

  if(btnSwitch){

    // Button feedback
    if(btnHold){
      buzzerOn(pitchFreq());
    }
    else{
      buzzerOff();
    }
    outputsDirty = true;

    // Morse
    lastBtnTime = now;
  }


  btnHeld = btnHold;

  if(encUpdate()){
    handleEncoder();
  }

  if(previewBeep && (long)(millis() - buzzerStopAt) >= 0){
    previewBeep = false;
    if(!btnHold){
      buzzerOff();
    }
  }

  if(outputsDirty){
    applyOutputs();
    outputsDirty = false;
  }
}