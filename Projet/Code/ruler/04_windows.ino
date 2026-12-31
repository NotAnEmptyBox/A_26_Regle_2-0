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
