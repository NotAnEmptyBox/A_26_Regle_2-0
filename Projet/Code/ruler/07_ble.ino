// ---------- Bluetooth ----------

// the message is sent as one non connectable advertising packet and received by scanning
constexpr uint16_t bleCompany = 0xFFFF;
constexpr uint8_t bleMaxPacket = 31;
constexpr uint8_t bleCodes = nameMaxLen + maxLen;                 // the name and the message always take their full size, filled with spaces
constexpr uint8_t blePacketSize = 4 + (6 * bleCodes + 7) / 8;      // length, type, company (2), packed codes
constexpr uint32_t bleSendTime = 500;    // ms
constexpr uint16_t bleAdvInterval = 80;  // 0.625 ms units, 50 ms
constexpr uint16_t bleScanInterval = 100; // ms
constexpr uint16_t bleScanWindow = 100;   // ms, equal to the interval for a 100% duty cycle
constexpr uint32_t bleRepeatWindow = 1000; // ms, the same message seen again within this time is a repeat of the same send

constexpr uint8_t bleOk = 0;
constexpr uint8_t bleBadSize = 1;
constexpr uint8_t bleBadStructure = 2;
constexpr uint8_t bleBadCompany = 3;
constexpr uint8_t bleBadPadding = 4;
constexpr uint8_t bleBadChar = 5;
constexpr uint8_t bleEmpty = 6;

// Packet : [length] [0xFF] [company low] [company high] [6 bit codes : name (6) then message (25), filled with spaces]

uint8_t charToCode(char c){
  for(uint8_t code = 1; code < sizeof(codeToChar); code++){
    if(codeToChar[code] == c){
      return code;
    }
  }
  return 0;
}

// returns the size of the packet, 0 if a character can not be sent
uint8_t bleEncode(uint8_t *out, const char *name, uint8_t nameLen, const char *text, uint8_t textLen){
  out[0] = blePacketSize - 1;
  out[1] = 0xFF;
  out[2] = bleCompany & 0xFF;
  out[3] = bleCompany >> 8;
  memset(out + 4, 0, blePacketSize - 4);
  for(uint8_t i = 0; i < bleCodes; i++){
    char c = ' ';
    if(i < nameMaxLen){
      if(i < nameLen) c = name[i];
    }
    else if(i - nameMaxLen < textLen){
      c = text[i - nameMaxLen];
    }
    uint8_t code = charToCode(c);
    if(code == 0){
      return 0;
    }
    for(uint8_t b = 0; b < 6; b++){
      if(code >> (5 - b) & 1){
        uint8_t bit = 6 * i + b;
        out[4 + bit / 8] |= 0x80 >> (bit % 8);
      }
    }
  }
  return blePacketSize;
}

// checks a whole advertising payload, returns bleOk or the reason it was refused
uint8_t bleDecode(const uint8_t *raw, size_t size, char *name, char *text){
  if(size != blePacketSize){
    return bleBadSize;
  }
  if(raw[0] != size - 1 || raw[1] != 0xFF){
    return bleBadStructure;
  }
  if(raw[2] != (bleCompany & 0xFF) || raw[3] != (bleCompany >> 8)){
    return bleBadCompany;
  }
  uint8_t usedBits = 6 * bleCodes;
  if(usedBits % 8 != 0 && (raw[size - 1] & (0xFF >> (usedBits % 8))) != 0){
    return bleBadPadding;
  }
  char decoded[bleCodes + 1];
  for(uint8_t i = 0; i < bleCodes; i++){
    uint8_t code = 0;
    for(uint8_t b = 0; b < 6; b++){
      uint8_t bit = 6 * i + b;
      code = (code << 1) | (raw[4 + bit / 8] >> (7 - bit % 8) & 1);
    }
    if(code == 0 || code >= sizeof(codeToChar)){
      return bleBadChar;
    }
    decoded[i] = codeToChar[code];
  }
  uint8_t nameLen = nameMaxLen;
  while(nameLen > 0 && decoded[nameLen - 1] == ' ') nameLen--;
  uint8_t textLen = maxLen;
  while(textLen > 0 && decoded[nameMaxLen + textLen - 1] == ' ') textLen--;
  if(textLen == 0){
    return bleEmpty;
  }
  memcpy(name, decoded, nameLen);
  name[nameLen] = '\0';
  memcpy(text, decoded + nameMaxLen, textLen);
  text[textLen] = '\0';
  return bleOk;
}


// ---------- Receiving ----------

portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
bool bleRxPending = false;
char bleRxName[nameMaxLen + 1];
char bleRxText[maxLen + 1];
bool bleHaveLast = false;
uint32_t bleLastSeen = 0;
char bleLastName[nameMaxLen + 1];
char bleLastText[maxLen + 1];

// runs in the Bluetooth task, it only checks and stores the message, the screen is handled by bleUpdate
class BleScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *device) override {
    const std::vector<uint8_t> &payload = device->getPayload();
    char name[nameMaxLen + 1];
    char text[maxLen + 1];
    if(bleDecode(payload.data(), payload.size(), name, text) != bleOk){
      return;
    }
    portENTER_CRITICAL(&bleMux);
    uint32_t seen = millis();
    bool repeat = bleHaveLast && seen - bleLastSeen < bleRepeatWindow && !strcmp(name, bleLastName) && !strcmp(text, bleLastText);
    bleLastSeen = seen;
    if(!repeat){
      bleHaveLast = true;
      strcpy(bleLastName, name);
      strcpy(bleLastText, text);
      strcpy(bleRxName, name);
      strcpy(bleRxText, text);
      bleRxPending = true;
    }
    portEXIT_CRITICAL(&bleMux);
  }
};

BleScanCallbacks bleScanCallbacks;

void startScan(){
  NimBLEDevice::getScan()->start(0, false, true);
}

// ---------- Sending ----------

bool bleSending = false;
uint32_t bleSendStop = 0;

void bleSend(){
  uint8_t last = len;
  while(last > 0 && msg[last - 1] == ' ') last--;
  if(last == 0){
    return;
  }
  uint8_t packet[bleMaxPacket];
  uint8_t size = bleEncode(packet, deviceName, strlen(deviceName), msg, len);
  if(size == 0){
    return;
  }
  NimBLEDevice::getScan()->stop();
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  advertising->stop();
  NimBLEAdvertisementData data;
  data.setManufacturerData(packet + 2, size - 2);
  advertising->setAdvertisementData(data);
  advertising->start(0);
  bleSending = true;
  bleSendStop = millis() + bleSendTime;
}


// ---------- Setup and loop ----------

void bleInit(){
  NimBLEDevice::init("");
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  advertising->setConnectableMode(BLE_GAP_CONN_MODE_NON);
  advertising->setMinInterval(bleAdvInterval);
  advertising->setMaxInterval(bleAdvInterval);
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&bleScanCallbacks, true);
  scan->setActiveScan(false);
  scan->setInterval(bleScanInterval);
  scan->setWindow(bleScanWindow);
  scan->setMaxResults(0);
  startScan();
}

void receiveMessage(){
  char name[nameMaxLen + 1];
  char text[maxLen + 1];
  portENTER_CRITICAL(&bleMux);
  strcpy(name, bleRxName);
  strcpy(text, bleRxText);
  bleRxPending = false;
  portEXIT_CRITICAL(&bleMux);
  addHistory(name, text);
  startBeep(pitchFreq(), previewBeepTime);
  showLights(receiveLightTime);
  if(currentWindow == Preview){
    previewFull = false; // the newest message is shown
  }
  else{
    previewPending = true;
  }
}

void bleUpdate(){
  if(bleSending && (int32_t)(millis() - bleSendStop) >= 0){
    NimBLEDevice::getAdvertising()->stop();
    bleSending = false;
    startScan();
  }
  if(bleRxPending){
    receiveMessage();
  }
  if(previewPending && currentWindow == Write && action == 0 && !btnHold && !bleSending){
    openPreview();
  }
}
