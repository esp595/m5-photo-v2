M5.Display.fillScreen(TFT_BLACK);
  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  if (!jpeg.openRAM(jpegBuf, size, JPEGDraw)) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("Bad JPG");
    return;
  }

  int srcW = jpeg.getWidth();
  int srcH = jpeg.getHeight();

  int scale = 8;
  int opt = JPEG_SCALE_EIGHTH;
  if (srcW <= SCREEN_W && srcH <= SCREEN_H) {
    scale = 1; opt = 0;
  } else if (srcW / 2 <= SCREEN_W && srcH / 2 <= SCREEN_H) {
    scale = 2; opt = JPEG_SCALE_HALF;
  } else if (srcW / 4 <= SCREEN_W && srcH / 4 <= SCREEN_H) {
    scale = 4; opt = JPEG_SCALE_QUARTER;
  }

  int dstW = srcW / scale;
  int dstH = srcH / scale;
  offX = (SCREEN_W - dstW) / 2;
  offY = (SCREEN_H - dstH) / 2;

  jpeg.decode(0, 0, opt);
  jpeg.close();

  M5.Display.setTextColor(TFT_GREEN, TFT_BLACK);
  M5.Display.setCursor(2, SCREEN_H - 12);
  M5.Display.printf("%d/%d", idx + 1, fileCount);
}

// ---------- Проигрывание GIF ----------
int playGif(int idx) {
  if (idx < 0 || idx >= fileCount) return 0;

  File file = LittleFS.open(files[idx], "r");
  if (!file) return 0;

  size_t size = file.size();
  if (size == 0 || size > MAX_GIF) {
    file.close();
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(5, 5);
    M5.Display.println("GIF >1.5MB");
    return 0;
  }

  uint8_t* gifBuf = (uint8_t*)ps_malloc(size);
  if (!gifBuf) {
    file.close();
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(5, 5);
    M5.Display.println("No PSRAM");
    return 0;
  }
  file.read(gifBuf, size);
  file.close();

  memset(gifCanvas, 0, SCREEN_W * SCREEN_H * sizeof(uint16_t));
  M5.Display.fillScreen(TFT_BLACK);

  int result = 0;
  bool exitGif = false;

  while (!exitGif) {
    if (!gif.open(gifBuf, size, GIFDraw)) {
      exitGif = true;
      break;
    }

    gifSrcW = gif.getCanvasWidth();
    gifSrcH = gif.getCanvasHeight();
    if (gifSrcW <= 0 || gifSrcH <= 0) {
      gif.close();
      exitGif = true;
      break;
    }

    float sx = (float)SCREEN_W / (float)gifSrcW;
    float sy = (float)SCREEN_H / (float)gifSrcH;
    gifScale = (sx < sy) ? sx : sy;
    if (gifScale > 1.0f) gifScale = 1.0f;
    gifOffX = (SCREEN_W - (int)(gifSrcW * gifScale)) / 2;
    gifOffY = (SCREEN_H - (int)(gifSrcH * gifScale)) / 2;

    while (true) {
      int r = gif.playFrame(true, NULL);
      if (r <= 0) break;
      M5.Display.pushImage(0, 0, SCREEN_W, SCREEN_H, gifCanvas);
      M5.update();
      server.handleClient();

      if (M5.BtnB.wasPressed()) { result = 0; exitGif = true; break; }
      if (M5.BtnA.wasPressed()) { result = 1; exitGif = true; break; }
    }
    gif.close();

    if (!exitGif) {
      delay(10);
      M5.update();
      server.handleClient();
      if (M5.BtnB.wasPressed()) { result = 0; exitGif = true; }
      else if (M5.BtnA.wasPressed()) { result = 1; exitGif = true; }
    }
  }

  free(gifBuf);
  return result;
}

// ---------- setup ----------
void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(0);
  M5.Display.fillScreen(TFT_BLACK);

  if (!LittleFS.begin(true)) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("LittleFS Fail");
    while (1) delay(1000);
  }

  jpegBuf = (uint8_t*)ps_malloc(MAX_JPEG);
  gifCanvas = (uint16_t*)ps_malloc(SCREEN_W * SCREEN_H * sizeof(uint16_t));
  if (!jpegBuf || !gifCanvas) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("No PSRAM");
    while (1) delay(1000);
  }

  gif.begin(GIF_PALETTE_RGB565_LE);
  WiFi.softAP(AP_SSID, AP_PASS);
  setupWebServer();

  drawMenu();
}

// ---------- loop ----------
void loop() {
  M5.update();
  server.handleClient();

  if (currentMode == MENU) {
    if (M5.BtnA.wasPressed()) {
      menuIndex = (menuIndex + 1) % 3;
      drawMenu();
    }
    if (M5.BtnB.wasPressed()) {
      if (menuIndex == 0) {
        loadFileList(false);
        if (fileCount > 0) {
          currentMode = PHOTO;
          currentIndex = 0;
          showPhoto(currentIndex);
        } else {
          M5.Display.fillScreen(TFT_BLACK);
          M5.Display.setCursor(5, 5);
          M5.Display.println("No photos!");
          delay(1200);
          drawMenu();
        }
      } else if (menuIndex == 1) {
        loadFileList(true);
        if (fileCount > 0) {
          currentMode = GIF_MODE;
          currentIndex = 0;
        } else {
          M5.Display.fillScreen(TFT_BLACK);
          M5.Display.setCursor(5, 5);
          M5.Display.println("No GIFs!");
          delay(1200);
          drawMenu();
        }
      } else {
        currentMode = WIFI_INFO;
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
        M5.Display.setCursor(5, 5);
        M5.Display.println("WiFi AP:");
        M5.Display.println(AP_SSID);
        M5.Display.println("Pass:");
        M5.Display.println(AP_PASS);
        M5.Display.println("URL:");
        M5.Display.println("192.168.4.1");
        M5.Display.setCursor(5, 130);
        M5.Display.println("B: назад");
      }
    }
  } else if (currentMode == PHOTO) {
    if (fileCount == 0) { currentMode = MENU; drawMenu(); return; }
    if (M5.BtnA.wasPressed()) {
      currentIndex = (currentIndex + 1) % fileCount;
      showPhoto(currentIndex);
    }
    if (M5.BtnB.wasPressed()) {
      currentMode = MENU;
      drawMenu();
    }
  } else if (currentMode == GIF_MODE) {
    if (fileCount == 0) { currentMode = MENU; drawMenu(); return; }
    int action = playGif(currentIndex);
    if (action == 1) {
      currentIndex = (currentIndex + 1) % fileCount;
    } else {
      currentMode = MENU;
      drawMenu();
    }
  } else if (currentMode == WIFI_INFO) {
    if (M5.BtnB.wasPressed()) {
      currentMode = MENU;
      drawMenu();
    }
  }
}
