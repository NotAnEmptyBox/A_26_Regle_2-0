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

  bleInit();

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

  if(btnSwitch){
    lastBtnTime = now;
    wake(wakeTime);
  }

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
        encClick = false;
        keyEvent = holdTime >= dashGap * timeUnit ? 2 : 1;
        handleEncoder();
        keyEvent = 0;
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
  cursorSolid = !typing() && btnHold && holdTime >= dashGap * timeUnit; // in the menus the underline stays on while a dash is held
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
    wake(wakeTime);
  }

  if(previewBeep && (long)(millis() - buzzerStopAt) >= 0){
    previewBeep = false;
    if(!btnHold){
      buzzerOff();
    }
  }

  bleUpdate();
  updateTimedOutputs();
  updateMenuLed();

  if(outputsDirty){
    applyOutputs();
    outputsDirty = false;
  }
}
