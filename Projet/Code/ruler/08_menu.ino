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
  bool dashHeld = btnHold && holdTime >= dashGap * timeUnit;
  char mark = idx == menuIndex && !menuEditing && (arrowPhase || dashHeld) ? '>' : ' '; // the arrow blinks while scrolling and stays on while a dash is held, the underline blinks while editing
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

// the led is only lit in the menu while the led setting is being edited, to see its level
void updateMenuLed(){
  bool on = currentWindow == MainMenu && menuEditing && menu[menuIndex].value == &ledLevel;
  if(on != ledOnOption){
    ledOnOption = on;
    outputsDirty = true;
  }
}

void menuNext(){
  menuIndex = (menuIndex + 1) % menuCount;
  menuDir = 1;
  restartArrowBlink();
}

void menuAdjust(int8_t dir, bool wrap = false){
  MenuItem &item = menu[menuIndex];
  int16_t old = *item.value;
  int16_t next = old + dir * item.step;
  if(wrap && next > item.maxValue){
    next = item.minValue;
  }
  *item.value = constrain(next, item.minValue, item.maxValue);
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
    else if(currentWindow == HistoryMenu){
      openHistory();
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

// the encoder or the key : a dot moves to the next option and a dash selects, the encoder turns and clicks do the same
void handleEncoder(){
  if(action != 0){
    return;
  }
  bool dot = keyEvent == 1;
  bool dash = keyEvent == 2;
  bool select = encClick || dash;
  if(currentWindow == Preview){
    if(encClick || keyEvent != 0){
      if(previewFull){
        previewFull = false;
      }
      else if(dash){
        previewFull = true;
      }
      else{
        currentWindow = Write;
        outputsDirty = true;
      }
    }
  }
  else if(currentWindow == HistoryMenu){
    if(encDelta > 0 && historyIndex + 1 < historyCount){
      historyIndex++;
    }
    else if(encDelta < 0 && historyIndex > 0){
      historyIndex--;
    }
    if(historyZoom){
      if(dot || select){
        historyZoom = false;
      }
    }
    else if(historyCount > 0){
      if(dot){
        historyIndex = (historyIndex + 1) % historyCount;
      }
      if(select){
        historyZoom = true;
      }
    }
  }
  else if(currentWindow == Write){
    if(encDelta != 0){
      power = constrain(power + encDelta * powerStep, powerMin, 100);
      outputsDirty = true;
    }
  }
  else if(currentWindow == MainMenu){
    if(menuEditing){
      if(encDelta != 0) menuAdjust(encDelta);
      if(dot) menuAdjust(1, true);
      if(select){
        menuEditing = false;
        restartArrowBlink();
      }
    }
    else{
      if(encDelta != 0) menuMove(encDelta);
      if(dot) menuNext();
      if(select) menuSelect();
    }
  }
}

void runHoldAction(){
  if(currentWindow == HistoryMenu){
    switch(action){
      case 1 :
        historyZoom = false;
        currentWindow = MainMenu;
        outputsDirty = true;
        restartArrowBlink();
        break;
      case 2 :
        // Nothing
        break;
    }
  }
  else if(currentWindow == NameMenu){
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
        bleSend();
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
