// ---------- Received messages ----------

constexpr uint8_t historyMax = 20;

struct Received {
  char name[nameMaxLen + 1];
  char text[maxLen + 1];
  uint32_t time;
};

Received history[historyMax];
uint8_t historyCount = 0;
uint8_t historyIndex = 0;
bool historyZoom = false;
bool previewFull = false;
bool previewPending = false;

void addHistory(const char *name, const char *text){
  memmove(&history[1], &history[0], sizeof(Received) * (historyMax - 1));
  strcpy(history[0].name, name);
  strcpy(history[0].text, text);
  history[0].time = millis();
  if(historyCount < historyMax){
    historyCount++;
  }
  if(currentWindow == HistoryMenu && historyIndex < historyMax - 1){
    historyIndex++; // keep showing the same message
  }
  if(historyIndex >= historyCount){
    historyIndex = historyCount - 1;
  }
}

void openHistory(){
  historyIndex = 0;
  historyZoom = false;
}

void formatAge(char *out, uint32_t s){
  if(s < 60){
    snprintf(out, 12, "%luS", (unsigned long)s);
  }
  else if(s < 3600){
    snprintf(out, 12, "%luM", (unsigned long)(s / 60));
  }
  else if(s < 86400){
    snprintf(out, 12, "%luH", (unsigned long)(s / 3600));
  }
  else{
    snprintf(out, 12, "%luD", (unsigned long)(s / 86400));
  }
}

// full : only the message, else "NAME - 1M32S AGO - MESSAGE" with ... if something is hidden
void drawMessage(uint8_t index, bool full){
  hideCursor();
  const Received &r = history[index];
  char line[64];
  if(full){
    snprintf(line, sizeof(line), "%s", r.text);
  }
  else{
    char age[12];
    formatAge(age, (millis() - r.time) / 1000);
    if(r.name[0] != '\0'){
      snprintf(line, sizeof(line), "%s - %s AGO - %s", r.name, age, r.text);
    }
    else{
      snprintf(line, sizeof(line), "%s AGO - %s", age, r.text);
    }
  }
  uint8_t length = strlen(line);
  if(length > 32){
    line[29] = '.';
    line[30] = '.';
    line[31] = '.';
    length = 32;
  }
  printLine(0, line, _min(length, 16));
  printLine(1, line, length, 16);
}

void drawPreview(){
  drawMessage(0, previewFull);
}

void drawHistory(){
  if(historyCount == 0){
    hideCursor();
    printText(0, "NO MESSAGES");
    printText(1, "");
  }
  else{
    drawMessage(historyIndex, historyZoom);
  }
}

void openPreview(){
  morse = 1;
  letterEnd = true;
  currentWindow = Preview;
  previewFull = false;
  previewPending = false;
  outputsDirty = true;
}
