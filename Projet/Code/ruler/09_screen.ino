void updateScreen(){
  if(bleSending){
    hideCursor();
    printText(0, "SENDING...");
    printText(1, "");
  }
  else if(typing()){
    updateMorseScreen();
  }
  else if(currentWindow == Preview){
    drawPreview();
  }
  else if(action != 0){
    hideCursor();
    printHoldTime();
  }
  else if(currentWindow == MainMenu){
    drawMainMenu();
  }
  else if(currentWindow == HistoryMenu){
    drawHistory();
  }
}
