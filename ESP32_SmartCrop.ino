#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <anshul1663-project-1_inferencing.h>

// Set true for the no-Wi-Fi model memory check. Restore false for normal scans.
constexpr bool modelOnlyTest = false;
constexpr int redPin = 23;
constexpr int greenPin = 22;
constexpr unsigned long pulseMs = 4000;
constexpr float minimumScore = 0.80f;
constexpr int tensorArenaAllocationError = -6;
constexpr char wifiName[] = "SmartCrop_AI";

constexpr size_t pixelCount =
    size_t(EI_CLASSIFIER_INPUT_WIDTH) * EI_CLASSIFIER_INPUT_HEIGHT;
static uint8_t pixels[pixelCount * 3];

WebServer server(80);
enum class UploadState { idle, receiving, complete, invalid };
UploadState uploadState = UploadState::idle;
size_t received = 0;

enum class LeafStatus { unsure, unhealthy, healthy };
void showStatus(LeafStatus status);
bool ledActive = false;
unsigned long ledStarted = 0;

const char page[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SmartCrop</title>
<style>
  body { font: 17px system-ui, sans-serif; max-width: 480px; margin: 32px auto; padding: 0 16px; }
  button { display: block; margin: 16px 0; padding: 10px 14px; }
  #status { white-space: pre-wrap; }
</style>
<h1>SmartCrop</h1>
<label for="leaf">Choose a leaf photo</label>
<input id="leaf" type="file" accept="image/*">
<button id="scan" type="button">Analyze leaf</button>
<p id="status" role="status"></p>
<script>
const leaf = document.getElementById("leaf");
const scan = document.getElementById("scan");
const statusMessage = document.getElementById("status");

scan.onclick = async () => {
  const photo = leaf.files[0];
  if (!photo) {
    statusMessage.textContent = "Choose a leaf photo first.";
    return;
  }

  scan.disabled = true;
  statusMessage.textContent = "Preparing image...";
  const url = URL.createObjectURL(photo);
  try {
    const dimensions = await fetch("/model-size", {cache: "no-store"});
    if (!dimensions.ok) throw new Error("Could not read model dimensions.");
    const {width, height} = await dimensions.json();

    const image = new Image();
    image.src = url;
    try {
      await image.decode();
    } catch {
      throw new Error("This photo could not be opened. Try a JPG or PNG.");
    }

    const canvas = document.createElement("canvas");
    canvas.width = width;
    canvas.height = height;
    const ctx = canvas.getContext("2d", {alpha: false});
    if (!ctx) throw new Error("Could not read image pixels on this browser.");

    // Center-crop to match the model aspect ratio, then resize.
    const scale = Math.max(width / image.naturalWidth, height / image.naturalHeight);
    const cropWidth = width / scale;
    const cropHeight = height / scale;
    ctx.drawImage(image,
      (image.naturalWidth - cropWidth) / 2,
      (image.naturalHeight - cropHeight) / 2,
      cropWidth, cropHeight, 0, 0, width, height);

    const rgba = ctx.getImageData(0, 0, width, height).data;
    const rgb = new Uint8Array(width * height * 3);
    for (let pixel = 0; pixel < width * height; pixel++) {
      rgb[pixel * 3] = rgba[pixel * 4];
      rgb[pixel * 3 + 1] = rgba[pixel * 4 + 1];
      rgb[pixel * 3 + 2] = rgba[pixel * 4 + 2];
    }

    const form = new FormData();
    form.append("pixels", new Blob([rgb], {type: "application/octet-stream"}), "leaf.rgb");
    statusMessage.textContent = "Running the model on the ESP32...";
    const response = await fetch("/analyze", {method: "POST", body: form});
    const message = await response.text();
    statusMessage.textContent = response.ok ? message : "Scan failed. " + message;
  } catch (error) {
    statusMessage.textContent = "Scan failed. " + error.message;
  } finally {
    URL.revokeObjectURL(url);
    scan.disabled = false;
  }
};
</script>
</html>
)HTML";

void showStatus(LeafStatus status) {
  digitalWrite(redPin, LOW);
  digitalWrite(greenPin, LOW);
  ledActive = status != LeafStatus::unsure;
  if (ledActive) {
    digitalWrite(status == LeafStatus::unhealthy ? redPin : greenPin, HIGH);
    ledStarted = millis();
  }
}

void resetUpload() {
  received = 0;
  uploadState = UploadState::idle;
}

void receivePixels() {
  HTTPUpload &part = server.upload();
  switch (part.status) {
    case UPLOAD_FILE_START:
      // A scan must contain exactly one file named "pixels".
      uploadState = uploadState == UploadState::idle && part.name == "pixels"
                        ? UploadState::receiving : UploadState::invalid;
      break;
    case UPLOAD_FILE_WRITE:
      if (uploadState != UploadState::receiving) break;
      if (part.currentSize <= sizeof(pixels) - received) {
        memcpy(pixels + received, part.buf, part.currentSize);
        received += part.currentSize;
      } else {
        uploadState = UploadState::invalid;
      }
      break;
    case UPLOAD_FILE_END:
      uploadState = uploadState == UploadState::receiving &&
                    received == sizeof(pixels) && part.totalSize == sizeof(pixels)
                        ? UploadState::complete : UploadState::invalid;
      break;
    case UPLOAD_FILE_ABORTED:
      resetUpload();
      break;
  }
}

int readModelPixels(size_t offset, size_t length, float *out) {
  if (offset > pixelCount || length > pixelCount - offset) return -1;
  const uint8_t *rgb = pixels + offset * 3;
  for (size_t i = 0; i < length; i++, rgb += 3) {
    out[i] = float((uint32_t(rgb[0]) << 16) | (uint32_t(rgb[1]) << 8) | rgb[2]);
  }
  return 0;
}

EI_IMPULSE_ERROR classify(ei_impulse_result_t &result) {
  Serial.printf("Before inference: free heap %u bytes, largest block %u bytes\n",
                ESP.getFreeHeap(), ESP.getMaxAllocHeap());

  signal_t imageSignal = {};
  imageSignal.total_length = pixelCount;
  imageSignal.get_data = readModelPixels;
  const EI_IMPULSE_ERROR error = run_classifier(&imageSignal, &result, false);
  if (error != EI_IMPULSE_OK) {
    Serial.printf("Classifier error: %d\n", int(error));
    return error;
  }

  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.printf("%s: %.4f\n", result.classification[i].label,
                  result.classification[i].value);
  }
  return error;
}

void analyze() {
  showStatus(LeafStatus::unsure);
  const bool valid = uploadState == UploadState::complete;
  Serial.printf("RGB upload: %u / %u bytes (%s)\n",
                unsigned(received), unsigned(sizeof(pixels)), valid ? "OK" : "rejected");
  resetUpload();

  if (!valid) {
    server.send(400, "text/plain", "Wrong RGB upload size. Reload the page and try again.");
    return;
  }

  ei_impulse_result_t result = {};
  const EI_IMPULSE_ERROR error = classify(result);
  if (error != EI_IMPULSE_OK) {
    if (int(error) == tensorArenaAllocationError) {
      server.send(503, "text/plain",
                  "The image arrived, but the ESP32 could not allocate model RAM (-6). "
                  "Run the model-only test in START_HERE.md.");
    } else {
      String message = String("ESP32 classifier error ") + int(error) + ". See Serial Monitor.";
      server.send(500, "text/plain", message);
    }
    return;
  }

  size_t best = 0;
  for (size_t i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (result.classification[i].value > result.classification[best].value) best = i;
  }
  const float score = result.classification[best].value;
  const char *label = result.classification[best].label;
  String normalized = label;
  normalized.trim();
  normalized.toLowerCase();

  LeafStatus state = LeafStatus::unsure;
  const char *message = "Uncertain result. Try a clearer leaf photo.";
  if (score >= minimumScore) {
    if (normalized == "healthy") {
      state = LeafStatus::healthy;
      message = "Healthy";
    } else if (normalized == "not healthy" || normalized == "unhealthy" ||
               normalized == "diseased" || normalized == "not_healthy") {
      state = LeafStatus::unhealthy;
      message = "Unhealthy";
    } else {
      message = "Unmapped class. Check the printed label in Serial Monitor.";
    }
  }

  const String response = String(message) + "\nModel class: " + label +
                          "\nModel score: " + String(score * 100.0f, 1) + "%";
  server.send(200, "text/plain; charset=utf-8", response);
  showStatus(state);
}

void setup() {
  Serial.begin(115200);
  pinMode(redPin, OUTPUT);
  pinMode(greenPin, OUTPUT);
  showStatus(LeafStatus::unsure);

  Serial.printf("Model input: %d x %d (%u RGB bytes)\n",
                EI_CLASSIFIER_INPUT_WIDTH, EI_CLASSIFIER_INPUT_HEIGHT, unsigned(sizeof(pixels)));
  if (modelOnlyTest) {
    WiFi.mode(WIFI_OFF);
    Serial.println("Model-only test on a blank image. Ignore the predicted label.");
    ei_impulse_result_t result = {};
    if (classify(result) == EI_IMPULSE_OK) Serial.println("Model-only test passed.");
    return;
  }

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(wifiName)) {
    Serial.println("Could not start SmartCrop_AI.");
    return;
  }

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", page);
  });
  server.on("/model-size", HTTP_GET, []() {
    char dimensions[64];
    snprintf(dimensions, sizeof(dimensions), "{\"width\":%d,\"height\":%d}",
             EI_CLASSIFIER_INPUT_WIDTH, EI_CLASSIFIER_INPUT_HEIGHT);
    server.send(200, "application/json", dimensions);
  });
  server.on("/analyze", HTTP_POST, analyze, receivePixels);
  server.begin();
  Serial.print("Open http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("Send r or g here to test the corresponding LED.");
}

void loop() {
  if (ledActive && millis() - ledStarted >= pulseMs) showStatus(LeafStatus::unsure);

  if (Serial.available()) {
    const int command = Serial.read();
    if (command == 'r') showStatus(LeafStatus::unhealthy);
    if (command == 'g') showStatus(LeafStatus::healthy);
  }
  if (!modelOnlyTest) {
    server.handleClient();
    // A failed or aborted request must never carry bytes into the next upload.
    resetUpload();
  }
}
