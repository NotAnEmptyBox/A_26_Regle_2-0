// ---------- Settings and outputs ----------

int16_t ledLevel = 10;
int16_t volume = 5;
int16_t pitch = 4;
int16_t backlight = 0;

int16_t power = 100; // %, master level for volume, led and backlight, changed by the encoder in Write
constexpr int16_t powerStep = 5;
constexpr int16_t powerMin = 0;

bool outputsDirty = true;

constexpr uint32_t wakeTime = 30000;         // ms, the backlight stays on this long after an interaction
constexpr uint32_t receiveLightTime = 10000; // ms, backlight and led after a received message
uint32_t backlightUntil = 0;
uint32_t ledUntil = 0;
bool backlightLit = false;
bool ledTimed = false;
bool ledOnOption = false; // the menu is on the led setting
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

void wake(uint32_t ms){
  uint32_t until = millis() + ms;
  if((int32_t)(until - backlightUntil) > 0){
    backlightUntil = until;
  }
}

void showLights(uint32_t ms){
  ledUntil = millis() + ms;
  wake(ms);
}

void updateTimedOutputs(){
  uint32_t t = millis();
  bool lit = (int32_t)(backlightUntil - t) > 0;
  bool timed = (int32_t)(ledUntil - t) > 0;
  if(lit != backlightLit || timed != ledTimed){
    backlightLit = lit;
    ledTimed = timed;
    outputsDirty = true;
  }
}

void applyOutputs(){
  float p = power / 100.0f;
  setBackLight(backlightLit ? backlight / 10.0f * p : 0.0f);
  bool ledOn = btnHold || ledTimed || ledOnOption;
  setLed(ledOn ? ledLevel / 10.0f * p : 0.0f);
}
