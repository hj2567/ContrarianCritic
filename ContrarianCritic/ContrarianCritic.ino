#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <ESP32Servo.h>
#include <PNGdec.h>
#include <Arduino_JSON.h>

const char* ssid = "WIFI";
const char* password = "WIFI_PW";

const String API_KEY = "HARVARD_API_KEY";

const String API_URL = "https://api.harvardartmuseums.org/object";


const int SERVO_PIN = 27;
const int BUTTON_PIN = 35;
const int BACKLIGHT_PIN = 4;

const int THUMBS_UP = 0;
const int THUMBS_DOWN = 180;

const int SERVO_MIN = 300;
const int SERVO_MAX = 2300;

TFT_eSPI tft = TFT_eSPI();
Servo criticServo;
PNG png;


const int POPULARITY_THRESHOLD = 100;

const int MAX_IMAGE_SIZE = 120000;
const int MAX_IMAGE_WIDTH = 244;

const int IMAGE_MARGIN = 2;
const int MAX_ATTEMPTS = 3;

uint16_t lineBuffer[MAX_IMAGE_WIDTH];

int artworkX = 0;
int artworkY = 0;

int previousArtworkID = -1;

bool previousButtonState = HIGH;

struct Artwork {
  int id;
  int pageViews;
  String title;
  String artist;
  String imageURL;
};

// DISPLAY STATUS MESSAGE

void showStatus(String message) {

  tft.fillScreen(TFT_BLACK);

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(10, 10);

  tft.println(message);
}

// CONNECT TO WIFI

bool connectWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  showStatus("Connecting to WiFi...");

  Serial.print("Connecting to WiFi");

  unsigned long startTime = millis();

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);
    Serial.print(".");

    if (millis() - startTime > 20000) {

      Serial.println("\nWiFi connection failed");
      showStatus("WiFi connection failed");

      return false;
    }
  }

  Serial.println("\nWiFi connected!");

  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  return true;
}

// FETCH JSON FROM HARVARD

String fetchJSON(String url) {

  WiFiClientSecure client;

  client.setInsecure();
  client.setHandshakeTimeout(10);

  HTTPClient http;

  http.setConnectTimeout(10000);
  http.setTimeout(20000);
  http.useHTTP10(true);

  http.setFollowRedirects(
    HTTPC_STRICT_FOLLOW_REDIRECTS
  );

  if (!http.begin(client, url)) {

    Serial.println("API connection failed");

    return "";
  }

  http.setUserAgent("ContrarianCritic/1.0");
  http.addHeader("Accept", "application/json");

  Serial.println("Requesting Harvard metadata...");

  int httpCode = http.GET();

  Serial.print("API HTTP status: ");
  Serial.println(httpCode);

  String response = "";

  if (httpCode == HTTP_CODE_OK) {

    response = http.getString();

  } else {

    Serial.println("API request failed");

    if (httpCode > 0) {

      Serial.println(
        http.getString().substring(0, 500)
      );
    }
  }

  http.end();
  client.stop();

  return response;
}

// PNG DISPLAY CALLBACK

int displayPNG(PNGDRAW* pDraw) {

  if (pDraw->iWidth > MAX_IMAGE_WIDTH) {

    Serial.println("PNG row too wide");

    return 0;
  }

  int screenY = artworkY + pDraw->y;

  // Skip rows outside the display

  if (screenY < 0 || screenY >= tft.height()) {
    return 1;
  }

  // Convert PNG pixels to RGB565

  png.getLineAsRGB565(
    pDraw,
    lineBuffer,
    PNG_RGB565_LITTLE_ENDIAN,
    0x00000000
  );

  int screenX = artworkX;
  int startPixel = 0;
  int drawWidth = pDraw->iWidth;

  // Clip pixels outside the left edge

  if (screenX < 0) {

    startPixel = -screenX;
    drawWidth -= startPixel;
    screenX = 0;
  }

  // Clip pixels outside the right edge

  if (screenX + drawWidth > tft.width()) {

    drawWidth = tft.width() - screenX;
  }

  if (drawWidth <= 0) {
    return 1;
  }

  // Draw a full-resolution image row

  tft.pushImage(
    screenX,
    screenY,
    drawWidth,
    1,
    lineBuffer + startPixel
  );

  return 1;
}

// DOWNLOAD AND DISPLAY PNG

bool showArtwork(String imageURL) {

  showStatus("Downloading artwork...");

  uint8_t* imageBuffer = nullptr;

  int imageSize = 0;

  size_t bytesRead = 0;

  // Release HTTPS resources before decoding

  {

    WiFiClientSecure client;

    client.setInsecure();
    client.setHandshakeTimeout(10);

    HTTPClient http;

    http.setConnectTimeout(10000);
    http.setTimeout(20000);

    http.useHTTP10(true);

    http.setFollowRedirects(
      HTTPC_STRICT_FOLLOW_REDIRECTS
    );

    if (!http.begin(client, imageURL)) {

      Serial.println("Image connection failed");

      return false;
    }

    http.setUserAgent("ContrarianCritic/1.0");
    http.addHeader("Accept", "image/png");

    Serial.println("Requesting PNG image...");
    Serial.println(imageURL);

    int httpCode = http.GET();

    Serial.print("Image HTTP status: ");
    Serial.println(httpCode);

    if (httpCode != HTTP_CODE_OK) {

      if (httpCode > 0) {

        Serial.println(
          http.getString().substring(0, 500)
        );
      }

      http.end();
      client.stop();

      return false;
    }

    imageSize = http.getSize();

    Serial.print("PNG content length: ");
    Serial.println(imageSize);

    // A content length of -1 is valid.
    // It means the server did not specify a size.

    if (imageSize == 0 || imageSize > MAX_IMAGE_SIZE) {

      Serial.println("Unsupported image size");

      http.end();
      client.stop();

      return false;
    }

    size_t capacity;

    if (imageSize > 0) {

      capacity = imageSize;

    } else {

      capacity = 8192;
    }

    imageBuffer = (uint8_t*)malloc(capacity);

    if (imageBuffer == nullptr) {

      Serial.println("Image allocation failed");

      http.end();
      client.stop();

      return false;
    }

    auto* stream = http.getStreamPtr();

    unsigned long lastDataTime = millis();

    bool downloadFailed = false;

    while (true) {

      if (imageSize > 0 && bytesRead >= (size_t)imageSize) {
        break;
      }

      int available = stream->available();

      if (available > 0) {

        size_t toRead = min((size_t)available, (size_t)4096);

        if (imageSize > 0) {

          toRead = min(toRead, (size_t)imageSize - bytesRead);
        }

        if (bytesRead + toRead > MAX_IMAGE_SIZE) {

          Serial.println("Image too large");

          downloadFailed = true;

          break;
        }

        // Expand buffer when required

        if (bytesRead + toRead > capacity) {

          size_t newCapacity = max(capacity * 2, bytesRead + toRead);

          newCapacity = min(newCapacity, (size_t)MAX_IMAGE_SIZE);

          uint8_t* newBuffer = (uint8_t*)realloc(imageBuffer, newCapacity);

          if (newBuffer == nullptr) {

            Serial.println("Unable to expand image buffer");

            downloadFailed = true;

            break;
          }

          imageBuffer = newBuffer;
          capacity = newCapacity;
        }

        int received = stream->read(imageBuffer + bytesRead, toRead);

        if (received > 0) {

          bytesRead += received;

          lastDataTime = millis();
        }

      } else {

        if (!http.connected()) {
          break;
        }

        delay(10);
      }

      if (millis() - lastDataTime > 20000) {

        Serial.println("Download timed out");

        downloadFailed = true;

        break;
      }

      yield();
    }

    http.end();
    client.stop();

    if (downloadFailed || bytesRead == 0 || (imageSize > 0 && bytesRead != (size_t)imageSize)) {

      Serial.println("Incomplete image download");

      free(imageBuffer);

      return false;
    }
  }

  Serial.print("Downloaded PNG bytes: ");
  Serial.println(bytesRead);

  Serial.print("Free heap before decoding: ");
  Serial.println(ESP.getFreeHeap());

  // Verify that downloaded file is a PNG

  const uint8_t pngSignature[] = {137, 80, 78, 71, 13, 10, 26, 10};

  if (bytesRead < 8 || memcmp(imageBuffer, pngSignature, 8) != 0) {

    Serial.println("Downloaded file is not PNG");

    free(imageBuffer);

    return false;
  }

  // Open PNG image

  int result = png.openRAM(
    imageBuffer,
    (int)bytesRead,
    displayPNG
  );

  if (result != PNG_SUCCESS) {

    Serial.print("PNG open error: ");
    Serial.println(result);

    free(imageBuffer);

    return false;
  }

  int imageWidth = png.getWidth();
  int imageHeight = png.getHeight();

  Serial.print("PNG dimensions: ");
  Serial.print(imageWidth);
  Serial.print(" x ");
  Serial.println(imageHeight);

  // Allow minor server-side rounding differences

  if (imageWidth <= 0 ||
      imageHeight <= 0 ||
      imageWidth > MAX_IMAGE_WIDTH ||
      imageWidth > tft.width() + 2 ||
      imageHeight > tft.height() + 2) {

    Serial.println(
      "PNG substantially exceeds screen dimensions"
    );

    png.close();
    free(imageBuffer);

    return false;
  }

  if (imageWidth > tft.width() || imageHeight > tft.height()) {

    Serial.println(
      "Minor dimension overflow: clipping edges"
    );
  }

  // Center artwork on display

  artworkX = (tft.width() - imageWidth) / 2;
  artworkY = (tft.height() - imageHeight) / 2;

  tft.fillScreen(TFT_BLACK);

  tft.setSwapBytes(true);

  Serial.println("Decoding full-resolution PNG...");

  unsigned long decodeStart = millis();

  tft.startWrite();

  result = png.decode(NULL, 0);

  tft.endWrite();

  png.close();

  free(imageBuffer);

  Serial.print("PNG decode result: ");
  Serial.println(result);

  Serial.print("Decode time: ");
  Serial.print(millis() - decodeStart);
  Serial.println(" ms");

  if (result == PNG_SUCCESS) {

    Serial.println("Artwork displayed successfully!");

    return true;
  }

  Serial.println("PNG decoding failed");

  return false;
}

// CONTRARIAN CRITIC DECISION

void critiqueArtwork(bool overlooked) {

  // Return to neutral

  criticServo.write(90);

  delay(700);

  if (overlooked) {

    Serial.println("Servo: THUMBS UP");

    criticServo.write(THUMBS_UP);

  } else {

    Serial.println("Servo: THUMBS DOWN");

    criticServo.write(THUMBS_DOWN);
  }

  delay(700);
}

// CONSTRUCT HARVARD IMAGE URL

String buildImageURL(String imageURL) {

  if (imageURL.startsWith("http://")) {

    imageURL.replace("http://", "https://");
  }

  while (imageURL.endsWith("/")) {

    imageURL.remove(imageURL.length() - 1);
  }

  // Request a slightly smaller image to
  // accommodate Harvard's rounding behavior.

  int requestedWidth = tft.width() - IMAGE_MARGIN;
  int requestedHeight = tft.height() - IMAGE_MARGIN;

  imageURL += "/full/!";

  imageURL += String(requestedWidth);

  imageURL += ",";

  imageURL += String(requestedHeight);

  imageURL += "/0/default.png";

  return imageURL;
}

// FETCH RANDOM HARVARD ARTWORK

bool fetchArtwork() {

  if (!connectWiFi()) {
    return false;
  }

  showStatus("Finding artwork...");

  Serial.println();
  Serial.println("Retrieving Harvard artwork");

  // Randomly choose popularity category

  bool targetOverlooked = random(0, 2) == 1;

  String url = API_URL;

  url += "?apikey=";
  url += API_KEY;

  url += "&hasimage=1";

  url += "&fields=";
  url += "id,title,people,primaryimageurl,";
  url += "totalpageviews,rank";

  url += "&sort=random";

  url += "&size=10";

  if (targetOverlooked) {

    url += "&q=totalpageviews%3A%5B0%20TO%20";

    url += String(POPULARITY_THRESHOLD - 1);

    url += "%5D";

    Serial.println(
      "Looking for overlooked artwork..."
    );

  } else {

    url += "&q=totalpageviews%3A%5B";

    url += String(POPULARITY_THRESHOLD);

    url += "%20TO%20%2A%5D";

    Serial.println(
      "Looking for popular artwork..."
    );
  }

  // Store up to three suitable candidates

  Artwork candidates[MAX_ATTEMPTS];

  int candidateCount = 0;

  // JSON is released before image downloading

  {

    String response = fetchJSON(url);

    if (response.length() == 0) {

      Serial.println("Empty API response");

      return false;
    }

    JSONVar json = JSON.parse(response);

    if (JSON.typeof(json) == "undefined") {

      Serial.println("JSON parsing failed");

      return false;
    }

    JSONVar records = json["records"];

    if (JSON.typeof(records) != "array" || records.length() == 0) {

      Serial.println("No artwork records found");

      return false;
    }

    int count = records.length();

    int startIndex = random(0, count);

    for (int i = 0; i < count; i++) {

      if (candidateCount >= MAX_ATTEMPTS) {
        break;
      }

      int index = (startIndex + i) % count;

      JSONVar artwork = records[index];

      if (JSON.typeof(artwork["primaryimageurl"]) != "string") {
        continue;
      }

      if (JSON.typeof(artwork["totalpageviews"]) != "number") {
        continue;
      }

      int candidateID = (int)artwork["id"];

      if (candidateID == previousArtworkID) {
        continue;
      }

      String candidateURL = (const char*)artwork["primaryimageurl"];

      if (candidateURL.length() == 0) {
        continue;
      }

      Artwork& candidate = candidates[candidateCount];

      candidate.id = candidateID;

      candidate.pageViews = (int)artwork["totalpageviews"];

      candidate.imageURL = buildImageURL(candidateURL);

      candidate.title = "Untitled";
      candidate.artist = "Unknown artist";

      if (JSON.typeof(artwork["title"]) == "string") {
        candidate.title =(const char*)artwork["title"];
      }

      JSONVar people = artwork["people"];

      if (JSON.typeof(people) == "array" && people.length() > 0) {

        if (JSON.typeof(people[0]["name"]) == "string") {

          candidate.artist = (const char*)people[0]["name"];
        }
      }

      candidateCount++;
    }
  }

  if (candidateCount == 0) {

    Serial.println("No suitable artwork found");

    return false;
  }

  Serial.print("Suitable artwork candidates: ");
  Serial.println(candidateCount);

  // Try another artwork if the first fails.
  // No additional metadata API requests.

  for (int i = 0; i < candidateCount; i++) {

    Artwork& artwork = candidates[i];

    bool overlooked = artwork.pageViews < POPULARITY_THRESHOLD;

    Serial.println();

    Serial.printf("Artwork attempt %d of %d\n", i + 1, candidateCount);

    Serial.println("ARTWORK INFORMATION");

    Serial.print("Title: ");
    Serial.println(artwork.title);

    Serial.print("Artist: ");
    Serial.println(artwork.artist);

    Serial.print("Artwork ID: ");
    Serial.println(artwork.id);

    Serial.print("Total page views: ");
    Serial.println(artwork.pageViews);

    Serial.print("Overlooked: ");
    Serial.println(overlooked ? "Yes" : "No");

    Serial.print("Image URL: ");
    Serial.println(artwork.imageURL);

    // Attempt to download and display

    if (showArtwork(artwork.imageURL)) {

      previousArtworkID = artwork.id;

      // Allow viewer to observe artwork

      delay(1000);

      // Express judgment only after
      // successful artwork rendering

      critiqueArtwork(overlooked);

      return true;
    }

    Serial.println("Image failed to display");

    if (i + 1 < candidateCount) {

      Serial.println("Trying another artwork...");

      showStatus("Finding another artwork...");

      delay(1000);
    }
  }

  Serial.println("All artwork attempts failed");

  return false;
}

// LOAD NEW ARTWORK

void loadNewArtwork() {

  if (!fetchArtwork()) {

    Serial.println("Unable to retrieve artwork");

    Serial.println("Press button to try again");

    showStatus(
      "Unable to load artwork.\n\n"
      "Press button to try again."
    );
  }
}

// SETUP

void setup() {

  Serial.begin(115200);

  delay(1500);

  randomSeed(esp_random());

  Serial.println();

  Serial.println("CONTRARIAN CRITIC");
  Serial.println("Harvard Art Museums");


  // Initialize display

  tft.init();
  tft.setRotation(1);

  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);

  tft.fillScreen(TFT_BLACK);

  tft.setSwapBytes(true);

  Serial.printf(
    "Screen dimensions: %d x %d\n",
    tft.width(),
    tft.height()
  );

  // Initialize servo

  criticServo.setPeriodHertz(50);

  criticServo.attach(
    SERVO_PIN,
    SERVO_MIN,
    SERVO_MAX
  );

  Serial.print("Servo attached: ");
  Serial.println(criticServo.attached());

  // Begin in neutral position

  criticServo.write(90);

  delay(500);

  // Initialize built-in button

  pinMode(BUTTON_PIN, INPUT);

  previousButtonState = digitalRead(BUTTON_PIN);

  // Connect and retrieve first artwork

  if (connectWiFi()) {

    loadNewArtwork();
  }
}

// MAIN LOOP

void loop() {

  bool buttonState = digitalRead(BUTTON_PIN);

  if (previousButtonState == HIGH && buttonState == LOW) {

    delay(50);

    if (digitalRead(BUTTON_PIN) == LOW) {

      loadNewArtwork();
    }
  }

  previousButtonState =
    digitalRead(BUTTON_PIN);

  delay(20);
}