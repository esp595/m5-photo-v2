#include <M5Unified.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WebServer.h>
#include <JPEGDEC.h>
#include <AnimatedGIF.h>
#include <M5GFX.h>
#define TFT_BLACK  0x0000
#define TFT_WHITE  0xFFFF
#define TFT_YELLOW 0xFFE0
#define TFT_GREEN  0x07E0

const int SCR_W = 135;
const int SCR_H = 240;
const size_t MAX_JPEG = 400 * 1024;
const size_t MAX_GIF  = 900 * 1024;

WebServer server(80);
JPEGDEC jpeg;
AnimatedGIF gif;

enum Mode { MENU, PHOTO, GIF_MODE, WIFI_INFO };
Mode mode = MENU;
int menuIdx = 0;
int fileCnt = 0;
int curIdx = 0;
String files[64];

uint8_t* jpgBuf = nullptr;
uint16_t* gifCanvas = nullptr;
uint8_t* gifData = nullptr;

int offX = 0;
int offY = 0;
float gScale = 1.0f;
int gOffX = 0;
int gOffY = 0;

File upFile;

int jpgDraw(JPEGDRAW* p) {
  int x = p->x + offX;
  int y = p->y + offY;
  int w = p->iWidth;
  int h = p->iHeight;
  const uint16_t* src = (const uint16_t*)p->pPixels;

  for (int row = 0; row < h; row++) {
    int dy = y + row;
    if (dy < 0 || dy >= SCR_H) continue;

    const uint16_t* srow = src + row * w;
    int sx = 0;
    int dw = w;
    int dx = x;

    if (dx < 0) {
      sx = -dx;
      dw -= sx;
      dx = 0;
    }
    if (dx + dw > SCR_W) {
      dw = SCR_W - dx;
    }
    if (dw > 0) {
      M5.Display.pushImage(dx, dy, dw, 1, srow + sx);
    }
  }
  return 1;
}

int gifDraw(GIFDRAW* p) {
  if (!p->pPixels) return 1;

  uint16_t* pal = (uint16_t*)p->pPalette;
  int sy = p->iY + p->y;
  int dy = gOffY + (int)(sy * gScale);
  if (dy < 0 || dy >= SCR_H) return 1;

  uint16_t* row = &gifCanvas[dy * SCR_W];
  for (int x = 0; x < p->iWidth; x++) {
    int dx = gOffX + (int)((p->iX + x) * gScale);
    if (dx >= 0 && dx < SCR_W) {
      uint8_t idx = p->pPixels[x];
      if (!(p->ucHasTransparency && idx == p->ucTransparent)) {
        row[dx] = pal[idx];
      }
    }
  }
  return 1;
}

void loadFiles(bool gifMode) {
  fileCnt = 0;
  File root = LittleFS.open("/");
  if (!root) return;

  File f = root.openNextFile();
  while (f && fileCnt < 64) {
    if (!f.isDirectory()) {
      String n = f.name();
      if (n.startsWith("/")) n = n.substring(1);

      String low = n;
      low.toLowerCase();

      bool isJpg = low.endsWith(".jpg") || low.endsWith(".jpeg");
      bool isGif = low.endsWith(".gif");
      bool ok = gifMode ? isGif : isJpg;

      if (n.length() > 0 && !n.startsWith(".") && ok) {
        files[fileCnt++] = "/" + n;
      }
    }
    f = root.openNextFile();
  }
}

void drawMenu() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 5);
  M5.Display.println("=== MENU ===");

  M5.Display.setCursor(5, 30);
  M5.Display.setTextColor(menuIdx == 0 ? TFT_YELLOW : TFT_WHITE);
  M5.Display.println("> Photo");

  M5.Display.setCursor(5, 50);
  M5.Display.setTextColor(menuIdx == 1 ? TFT_YELLOW : TFT_WHITE);
  M5.Display.println("> GIF");

  M5.Display.setCursor(5, 70);
  M5.Display.setTextColor(menuIdx == 2 ? TFT_YELLOW : TFT_WHITE);
  M5.Display.println("> WiFi");

  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 105);
  M5.Display.println("A: list/next");
  M5.Display.setCursor(5, 120);
  M5.Display.println("B: enter/back");
}

void showPhoto(int idx) {
  if (idx < 0 || idx >= fileCnt) return;

  File f = LittleFS.open(files[idx], "r");
  if (!f) return;

  size_t sz = f.size();
  if (sz == 0 || sz > MAX_JPEG) {
    f.close();
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(5, 5);
    M5.Display.println("File >400KB");
    return;
  }

  f.read(jpgBuf, sz);
  f.close();

  M5.Display.fillScreen(TFT_BLACK);
  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);

  if (!jpeg.openRAM(jpgBuf, sz, jpgDraw)) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("Bad JPG");
    return;
  }

  int sw = jpeg.getWidth();
  int sh = jpeg.getHeight();

  int scale = 8;
  int opt = JPEG_SCALE_EIGHTH;

  if (sw <= SCR_W && sh <= SCR_H) {
    scale = 1;
    opt = 0;
  } else if (sw / 2 <= SCR_W && sh / 2 <= SCR_H) {
    scale = 2;
    opt = JPEG_SCALE_HALF;
  } else if (sw / 4 <= SCR_W && sh / 4 <= SCR_H) {
    scale = 4;
    opt = JPEG_SCALE_QUARTER;
  }

  offX = (SCR_W - sw / scale) / 2;
  offY = (SCR_H - sh / scale) / 2;

  jpeg.decode(0, 0, opt);
  jpeg.close();

  M5.Display.setTextColor(TFT_GREEN, TFT_BLACK);
  M5.Display.setCursor(2, SCR_H - 12);
  M5.Display.printf("%d/%d", idx + 1, fileCnt);
}

int playGif(int idx) {
  if (idx < 0 || idx >= fileCnt) return 0;

  File f = LittleFS.open(files[idx], "r");
  if (!f) return 0;

  size_t sz = f.size();
  if (sz == 0 || sz > MAX_GIF) {
    f.close();
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(5, 5);
    M5.Display.println("GIF >900KB");
    return 0;
  }

  if (!gifData) {
    gifData = (uint8_t*)ps_malloc(MAX_GIF);
  }
  if (!gifData) {
    f.close();
    return 0;
  }

  f.read(gifData, sz);
  f.close();

  memset(gifCanvas, 0, SCR_W * SCR_H * 2);
  M5.Display.fillScreen(TFT_BLACK);

  int res = 0;
  bool exitG = false;

  while (!exitG) {
    if (!gif.open(gifData, sz, gifDraw)) break;

    int gW = gif.getCanvasWidth();
    int gH = gif.getCanvasHeight();
    if (gW <= 0 || gH <= 0) {
      gif.close();
      break;
    }

    float sx = (float)SCR_W / gW;
    float sy = (float)SCR_H / gH;
    gScale = sx < sy ? sx : sy;
    if (gScale > 1.0f) gScale = 1.0f;

    gOffX = (SCR_W - (int)(gW * gScale)) / 2;
    gOffY = (SCR_H - (int)(gH * gScale)) / 2;

    while (true) {
      if (gif.playFrame(true, NULL) <= 0) break;

      M5.Display.pushImage(0, 0, SCR_W, SCR_H, gifCanvas);
      M5.update();
      server.handleClient();

      if (M5.BtnB.wasPressed()) { res = 0; exitG = true; break; }
      if (M5.BtnA.wasPressed()) { res = 1; exitG = true; break; }
    }

    gif.close();

    if (!exitG) {
      delay(10);
      M5.update();
      server.handleClient();
      if (M5.BtnB.wasPressed()) { res = 0; exitG = true; }
      else if (M5.BtnA.wasPressed()) { res = 1; exitG = true; }
    }
  }

  return res;
}

void handleUpload() {
  HTTPUpload& up = server.upload();

  if (up.status == UPLOAD_FILE_START) {
    if (upFile) upFile.close();

    String fn = up.filename;
    int sl = fn.lastIndexOf('/');
    if (sl >= 0) fn = fn.substring(sl + 1);
    sl = fn.lastIndexOf('\\');
    if (sl >= 0) fn = fn.substring(sl + 1);

    String low = fn;
    low.toLowerCase();

    bool isJpg = low.endsWith(".jpg") || low.endsWith(".jpeg");
    bool isGif = low.endsWith(".gif");

    if (fn.length() == 0 || (!isJpg && !isGif)) {
      upFile = File();
      return;
    }
    upFile = LittleFS.open("/" + fn, "w");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upFile) upFile.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) {
      upFile.close();
      upFile = File();
    }
  }
}

void setupWeb() {
  server.on("/", HTTP_GET, [](){
    String h;
    h.reserve(2048);
    h += "<!DOCTYPE html><html><head><meta charset='utf-8'>";
    h += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
    h += "<style>body{background:#111;color:#eee;font-family:sans-serif;padding:12px}";
    h += "a{color:#4af}li{margin:6px 0}</style></head><body>";
    h += "<h2>M5StickC3</h2>";
    h += "<form method='POST' action='/upload' enctype='multipart/form-data'>";
    h += "<input type='file' name='file' accept='.jpg,.jpeg,.gif' required><br><br>";
    h += "<button type='submit'>Upload</button></form><hr><h3>Files</h3><ul>";

    size_t total = LittleFS.totalBytes();
    size_t used = LittleFS.usedBytes();
    h += "<p>" + String((unsigned)(used / 1024)) + " / " +
         String((unsigned)(total / 1024)) + " KB</p>";

    File root = LittleFS.open("/");
    int cnt = 0;

    if (root) {
      File f = root.openNextFile();
      while (f) {
        if (!f.isDirectory()) {
          String n = f.name();
          if (n.startsWith("/")) n = n.substring(1);

          String low = n;
          low.toLowerCase();

          bool isJpg = low.endsWith(".jpg") || low.endsWith(".jpeg");
          bool isGif = low.endsWith(".gif");
if (n.length() > 0 && !n.startsWith(".") && (isJpg || isGif)) {
            h += "<li>" + n + " (" + String((unsigned)(f.size() / 1024)) + " KB) ";
            h += "<a href='/del?f=" + n + "'>[del]</a></li>";
            cnt++;
          }
        }
        f = root.openNextFile();
      }
    }

    if (cnt == 0) h += "<li>empty</li>";
    h += "</ul></body></html>";
    server.send(200, "text/html; charset=utf-8", h);
  });

  server.on("/upload", HTTP_POST, [](){
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  }, handleUpload);

  server.on("/del", HTTP_GET, [](){
    if (server.hasArg("f")) {
      String f = server.arg("f");
      if (f.length() > 0 && f.indexOf("..") < 0) {
        if (!f.startsWith("/")) f = "/" + f;
        if (LittleFS.exists(f)) LittleFS.remove(f);
      }
    }
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });

  server.onNotFound([](){
    server.send(404, "text/plain", "Not found");
  });

  server.begin();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(0);
  M5.Display.fillScreen(TFT_BLACK);

  if (!LittleFS.begin(true)) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("FS Fail");
    while (1) delay(1000);
  }

  jpgBuf = (uint8_t*)ps_malloc(MAX_JPEG);
  gifCanvas = (uint16_t*)ps_malloc(SCR_W * SCR_H * 2);

  if (!jpgBuf || !gifCanvas) {
    M5.Display.setCursor(5, 5);
    M5.Display.println("No PSRAM");
    while (1) delay(1000);
  }

  gif.begin(GIF_PALETTE_RGB565_LE);
  WiFi.softAP("M5StickC3", "12345678");
  setupWeb();
  drawMenu();
}

void loop() {
  M5.update();
  server.handleClient();

  if (mode == MENU) {
    if (M5.BtnA.wasPressed()) {
      menuIdx = (menuIdx + 1) % 3;
      drawMenu();
    }

    if (M5.BtnB.wasPressed()) {
      if (menuIdx == 0) {
        loadFiles(false);
        if (fileCnt > 0) {
          mode = PHOTO;
          curIdx = 0;
          showPhoto(0);
        } else {
          M5.Display.fillScreen(TFT_BLACK);
          M5.Display.setCursor(5, 5);
          M5.Display.println("No photos!");
          delay(1000);
          drawMenu();
        }
      } else if (menuIdx == 1) {
        loadFiles(true);
        if (fileCnt > 0) {
          mode = GIF_MODE;
          curIdx = 0;
        } else {
          M5.Display.fillScreen(TFT_BLACK);
          M5.Display.setCursor(5, 5);
          M5.Display.println("No GIFs!");
          delay(1000);
          drawMenu();
        }
      } else {
        mode = WIFI_INFO;
        M5.Display.fillScreen(TFT_BLACK);
        M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
        M5.Display.setCursor(5, 5);
        M5.Display.println("WiFi: M5StickC3");
        M5.Display.println("Pass: 12345678");
        M5.Display.println("URL: 192.168.4.1");
        M5.Display.println("B: back");
      }
    }
  } else if (mode == PHOTO) {
    if (fileCnt == 0) {
      mode = MENU;
      drawMenu();
      return;
    }

    if (M5.BtnA.wasPressed()) {
      curIdx = (curIdx + 1) % fileCnt;
      showPhoto(curIdx);
    }

    if (M5.BtnB.wasPressed()) {
      mode = MENU;
      drawMenu();
    }
  } else if (mode == GIF_MODE) {
    if (fileCnt == 0) {
      mode = MENU;
      drawMenu();
      return;
    }

    if (playGif(curIdx) == 1) {
      curIdx = (curIdx + 1) % fileCnt;
    } else {
      mode = MENU;
      drawMenu();
    }
  } else if (mode == WIFI_INFO) {
    if (M5.BtnB.wasPressed()) {
      mode = MENU;
      drawMenu();
    }
  }
}
