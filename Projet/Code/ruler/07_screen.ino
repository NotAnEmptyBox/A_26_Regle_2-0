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
