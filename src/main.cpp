void loop() {
  M5.update();
  server.handleClient();
  if (mode == MENU) {
    if (M5.BtnA.wasPressed()) { menuIdx = (menuIdx + 1) % 3; drawMenu(); }
    if (M5.BtnB.wasPressed()) {
      if (menuIdx == 0) {
        loadFiles(false);
        if (fileCnt > 0) { mode = PHOTO; curIdx = 0; showPhoto(0); }
        else { M5.Display.fillScreen(TFT_BLACK); M5.Display.setCursor(5,5); M5.Display.println("No photos!"); delay(1000); drawMenu(); }
      } else if (menuIdx == 1) {
        loadFiles(true);
        if (fileCnt > 0) { mode = GIF_MODE; curIdx = 0; }
        else { M5.Display.fillScreen(TFT_BLACK); M5.Display.setCursor(5,5); M5.Display.println("No GIFs!"); delay(1000); drawMenu(); }
      } else {
        mode = WIFI_INFO;
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.setCursor(5, 5);
        M5.Display.println("WiFi: M5StickC3\nPass: 12345678\nURL: 192.168.4.1\nB: back");
      }
    }
  } else if (mode == PHOTO) {
    if (fileCnt == 0) { mode = MENU; drawMenu(); return; }
    if (M5.BtnA.wasPressed()) { curIdx = (curIdx + 1) % fileCnt; showPhoto(curIdx); }
    if (M5.BtnB.wasPressed()) { mode = MENU; drawMenu(); }
  } else if (mode == GIF_MODE) {
    if (fileCnt == 0) { mode = MENU; drawMenu(); return; }
    if (playGif(curIdx) == 1) curIdx = (curIdx + 1) % fileCnt;
    else { mode = MENU; drawMenu(); }
  } else if (mode == WIFI_INFO) {
    if (M5.BtnB.wasPressed()) { mode = MENU; drawMenu(); }
  }
}
