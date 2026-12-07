#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <base64.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <TJpg_Decoder.h>

const char* WIFI_SSID      = "WIFI_SSID";
const char* WIFI_PASS      = "WIFI_PASS";
const char* CLIENT_ID      = "CLIENT_ID";
const char* CLIENT_SECRET  = "CLIENT_SECRET";
const char* REFRESH_TOKEN  = "REFRESH_TOKEN";

#define TFT_SCK  4
#define TFT_MOSI 6
#define TFT_CS   7
#define TFT_DC   3
#define TFT_RST  10

#define ART_SIZE   128
#define CROP       11
#define TITLE_Y    130
#define TITLE_H    16
#define ARTIST_Y   147
#define ARTIST_H   9
#define BAR_Y      156
#define BAR_H      4

Adafruit_ST7735 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 titleCv(128, TITLE_H);
GFXcanvas16 artistCv(128, ARTIST_H);

uint16_t COL_BG, COL_GREEN, COL_GREY, COL_BAR_BG;

String accessToken = "";
unsigned long tokenTime = 0, lastPoll = 0, lastBar = 0, lastScroll = 0;

String curTitle = "", curArtist = "", curArt = "";
String titleClean = "";
long progressMs = 0, durationMs = 0;
bool isPlaying = false;
unsigned long progressStamp = 0;

int titleW = 0;
int scrollOff = 0;
bool needScroll = false;

bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  int16_t dx = x - CROP;
  int16_t dy = y - CROP;
  if (dx >= ART_SIZE || dy >= ART_SIZE) return true;
  if (dx + (int16_t)w <= 0 || dy + (int16_t)h <= 0) return true;
  int16_t hh = h;
  if (dy + hh > ART_SIZE) hh = ART_SIZE - dy;
  if (dy < 0) {
    bitmap += (-dy) * w;
    hh += dy;
    dy = 0;
  }
  tft.drawRGBBitmap(dx, dy, bitmap, w, hh);
  return true;
}

String cleanText(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    unsigned char c = s[i];
    if (c >= 32 && c < 127) o += (char)c;
  }
  o.trim();
  return o;
}

bool refreshAccessToken() {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  http.begin(c, "https://accounts.spotify.com/api/token");
  String auth = base64::encode(String(CLIENT_ID) + ":" + String(CLIENT_SECRET));
  http.addHeader("Authorization", "Basic " + auth);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int code = http.POST("grant_type=refresh_token&refresh_token=" + String(REFRESH_TOKEN));
  bool ok = false;
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString())) {
      accessToken = doc["access_token"].as<String>();
      tokenTime = millis();
      ok = true;
    }
  } else {
    Serial.printf("Token error: %d\n", code);
    Serial.println(http.getString());
  }
  http.end();
  return ok;
}

bool drawAlbumArt(const String& url) {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.begin(c, url);
  if (http.GET() != 200) { http.end(); return false; }

  int len = http.getSize();
  size_t cap = (len > 0) ? len : 60000;
  if (cap > 100000) { http.end(); return false; }
  uint8_t* buf = (uint8_t*)malloc(cap);
  if (!buf) { http.end(); Serial.println("malloc failed"); return false; }

  WiFiClient* s = http.getStreamPtr();
  size_t n = 0;
  unsigned long t = millis();
  while (n < cap && millis() - t < 6000) {
    int a = s->available();
    if (a) {
      n += s->readBytes(buf + n, min((size_t)a, cap - n));
      t = millis();
      if (len > 0 && n >= (size_t)len) break;
    } else {
      if (!s->connected()) break;
      delay(1);
    }
  }
  http.end();

  bool ok = false;
  if (n > 0) {
    TJpgDec.drawJpg(0, 0, buf, n);
    ok = true;
  }
  free(buf);
  return ok;
}

void renderTitle() {
  titleCv.fillScreen(COL_BG);
  titleCv.setFont(&FreeSansBold9pt7b);
  titleCv.setTextColor(0xFFFF);
  titleCv.setTextWrap(false);
  if (!needScroll) {
    titleCv.setCursor(2, 12);
    titleCv.print(titleClean);
  } else {
    titleCv.setCursor(2 - scrollOff, 12);
    titleCv.print(titleClean);
    titleCv.setCursor(2 - scrollOff + titleW + 30, 12);
    titleCv.print(titleClean);
  }
  tft.drawRGBBitmap(0, TITLE_Y, titleCv.getBuffer(), 128, TITLE_H);
}

void renderArtist() {
  String a = cleanText(curArtist);
  if (a.length() > 21) a = a.substring(0, 19) + "..";
  artistCv.fillScreen(COL_BG);
  artistCv.setFont(NULL);
  artistCv.setTextSize(1);
  artistCv.setTextColor(COL_GREY);
  artistCv.setTextWrap(false);
  artistCv.setCursor(3, 1);
  artistCv.print(a);
  tft.drawRGBBitmap(0, ARTIST_Y, artistCv.getBuffer(), 128, ARTIST_H);
}

void prepareTitle() {
  titleClean = cleanText(curTitle);
  if (titleClean.length() == 0) titleClean = "Now Playing";
  int16_t x1, y1;
  uint16_t w, h;
  titleCv.setFont(&FreeSansBold9pt7b);
  titleCv.getTextBounds(titleClean, 0, 12, &x1, &y1, &w, &h);
  titleW = w;
  needScroll = (titleW > 124);
  scrollOff = 0;
}

void drawProgress() {
  long pos = progressMs;
  if (isPlaying) pos += (millis() - progressStamp);
  if (pos > durationMs) pos = durationMs;
  int fill = durationMs > 0 ? (int)((long long)pos * 128 / durationMs) : 0;
  if (fill > 128) fill = 128;
  tft.fillRect(0, BAR_Y, fill, BAR_H, isPlaying ? COL_GREEN : COL_GREY);
  tft.fillRect(fill, BAR_Y, 128 - fill, BAR_H, COL_BAR_BG);
}

void showIdle() {
  tft.fillScreen(COL_BG);
  tft.setFont(NULL);
  tft.setTextSize(1);
  tft.setTextColor(COL_GREY);
  tft.setCursor(14, 76);
  tft.print("on SPOTIFY");
}

void fetchNowPlaying() {
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.begin(c, "https://api.spotify.com/v1/me/player/currently-playing");
  http.addHeader("Authorization", "Bearer " + accessToken);
  int code = http.GET();

  if (code == 200) {
    JsonDocument filter;
    filter["is_playing"] = true;
    filter["progress_ms"] = true;
    filter["item"]["name"] = true;
    filter["item"]["duration_ms"] = true;
    filter["item"]["artists"][0]["name"] = true;
    filter["item"]["album"]["images"][0]["url"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(),
                                               DeserializationOption::Filter(filter));
    if (!err && !doc["item"].isNull()) {
      String title = doc["item"]["name"].as<String>();
      String artist = doc["item"]["artists"][0]["name"].as<String>();
      JsonArray imgs = doc["item"]["album"]["images"].as<JsonArray>();
      String art = "";
      if (imgs.size() >= 2) art = imgs[1]["url"].as<String>();
      else if (imgs.size() == 1) art = imgs[0]["url"].as<String>();

      bool wasPlaying = isPlaying;
      isPlaying = doc["is_playing"] | false;
      progressMs = doc["progress_ms"] | 0;
      durationMs = doc["item"]["duration_ms"] | 0;
      progressStamp = millis();

      if (title != curTitle || artist != curArtist) {
        curTitle = title;
        curArtist = artist;
        tft.fillScreen(COL_BG);
        if (art != "") {
          curArt = art;
          if (!drawAlbumArt(curArt)) Serial.println("Art failed");
        }
        prepareTitle();
        renderTitle();
        renderArtist();
        drawProgress();
      } else if (wasPlaying != isPlaying) {
        drawProgress();
      }
    }
  } else if (code == 204) {
    if (curTitle != "") { curTitle = ""; curArt = ""; showIdle(); }
  } else if (code == 401) {
    refreshAccessToken();
  } else {
    Serial.printf("API error: %d\n", code);
    Serial.println(http.getString());
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(24000000);
  tft.setRotation(0);

  COL_BG     = tft.color565(0, 0, 0);
  COL_GREEN  = tft.color565(29, 185, 84);
  COL_GREY   = tft.color565(170, 170, 170);
  COL_BAR_BG = tft.color565(45, 45, 45);

  tft.fillScreen(COL_BG);

  TJpgDec.setJpgScale(2);
  TJpgDec.setSwapBytes(true);
  TJpgDec.setCallback(tftOutput);

  tft.setTextColor(0xFFFF);
  tft.setCursor(4, 70);
  tft.print("WiFi connecting...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(300);

  tft.fillScreen(COL_BG);
  tft.setCursor(4, 70);
  tft.print("Spotify login...");
  while (!refreshAccessToken()) delay(2000);
  showIdle();
}

void loop() {
  if (millis() - tokenTime > 3500UL * 1000) refreshAccessToken();

  if (millis() - lastPoll > 4000) {
    lastPoll = millis();
    fetchNowPlaying();
  }

  if (curTitle != "") {
    if (needScroll && millis() - lastScroll > 45) {
      lastScroll = millis();
      scrollOff += 1;
      if (scrollOff >= titleW + 30) scrollOff = 0;
      renderTitle();
    }
    if (millis() - lastBar > 500) {
      lastBar = millis();
      drawProgress();
    }
  }
}