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
