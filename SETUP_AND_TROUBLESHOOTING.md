# SmartCrop wiring and upload

This setup uses a classic ESP32 development board with GPIO 22 and 23, a classic Arduino Uno R3 or ATmega328P Nano, a red LED, a green LED, two 220–330 Ω resistors, a breadboard, jumpers, two USB data cables and a phone. Two optional 10 kΩ resistors hold the Arduino inputs LOW while the ESP32 is starting. The phone sends the pixels. The ESP32 runs the trained model. The Arduino drives the LEDs.

## Wiring

Unplug both USB cables while building. Use a common breadboard ground rail.

| From | To |
| --- | --- |
| ESP32 GND | Common ground rail |
| Arduino GND | Same ground rail |
| ESP32 GPIO 23 (IO23) | Arduino D2 |
| ESP32 GPIO 22 (IO22) | Arduino D3 |
| Arduino D10 | 220–330 Ω resistor → long leg of red LED |
| Arduino D9 | 220–330 Ω resistor → long leg of green LED |
| Short leg of red LED | Ground rail |
| Short leg of green LED | Ground rail |
| Arduino D2, optional | 10 kΩ resistor → ground rail |
| Arduino D3, optional | Another 10 kΩ resistor → ground rail |

Put each LED's two legs in different breadboard rows. The short leg is the cathode, usually on the flat side of the LED body. For the optional resistors, connect each resistor in parallel from its input to ground. Keep the jumpers from the ESP32 in place.

Power both boards from separate laptop USB ports. Leave VIN, 5V, 3V3 and TX/RX headers out of this wiring. Pins D2 and D3 are inputs in the supplied Arduino sketch. Keep both boards powered during tests.

## Upload the two sketches

1. Extract the ZIP. Open `Arduino_LEDs/Arduino_LEDs.ino` in Arduino IDE. Choose **Arduino Uno** (or **Arduino Nano** for a classic Nano) and the Arduino's COM port. Click **Upload**. When the Arduino resets, red and then green should each flash for half a second. This tests the LEDs without any phone or AI.
2. Open `ESP32_SmartCrop/ESP32_SmartCrop.ino` in a separate IDE window. Install **esp32 by Espressif Systems** in Boards Manager if needed. Choose **ESP32 Dev Module** for the classic generic board in the transcript and select its COM port. The original log used COM3, which can change. If the previously used **Huge APP (3MB No OTA/1MB SPIFFS)** option is available on your 4 MB board, keep it selected.
3. Keep the Edge Impulse Arduino library that compiled in the transcript. If missing, use **Sketch → Include Library → Add .ZIP Library** and install the export of your own trained image classification project. The sketch expects `anshul1663-project-1_inferencing.h`. If your export uses another name, change the include to the actual header filename. Keep one installed copy of the library. WiFi.h and WebServer.h come from the ESP32 board package. Start with the ESP32 core that last compiled your project.
4. Click **Upload** on the ESP32 sketch. On the ESP32 COM port, open Serial Monitor at **115200** and press **EN/RST** if you missed the startup text. Type `r` and press Enter, then try `g` after the red LED goes out. Each corresponding LED should stay on for four seconds. If the Arduino's startup test worked but this test fails, check the shared ground and the GPIO 23 → D2 and GPIO 22 → D3 jumpers.
5. Join **SmartCrop_AI** on your phone and choose to stay connected if it says “No internet.” Type **http://192.168.4.1** in the browser or use the address printed in Serial Monitor. Take a leaf photo in the phone's camera app or select an existing JPG/PNG on the page. Center the leaf in the picture. Tap **Analyze leaf**. Reload the page after each firmware change.
6. For the model in the transcript, Serial Monitor should show **RGB upload: 6912 / 6912 bytes**, then the heap readings and class scores. The browser shows the winning label and its score. A score of at least 80% with a recognized label lights its LED for four seconds. The 80% is a demo threshold. Both LEDs stay off for uncertainty or an unrecognized label. Test with a held-out healthy photo and a held-out unhealthy photo.

## If something fails

| Symptom | What to check |
| --- | --- |
| `WiFi.h: No such file` | Check that the ESP32 sketch window has the Espressif package and ESP32 board selected. |
| `_inferencing.h: No such file` | Install the Edge Impulse export and compare the include with the exact filename in the installed library. |
| Linker error mentioning `objs.a` and `not an object` | This is a build failure. Get a fresh build from a new sketch folder with the board/core that last built successfully, then reinstall a fresh export if it persists. Use the first linker error for diagnosis. The transcript does not establish the archive error's cause. |
| `text section exceeds available space` | Check the flash partition. The transcript's later 36% flash usage was within the Huge APP partition. |
| `receivedBytes does not name a type` or cascading `Serial0` errors | Open the supplied sketches by themselves. Earlier patch instructions left a duplicate block outside a function. |
| Browser reports the wrong RGB upload size | Reload the page from the new firmware. Use the supplied page, which sends model-sized RGB bytes as a multipart file. |
| Correct byte count, then `failed to allocate tensor arena` / `-6` | Follow the model memory test below. |
| Scores appear, but red/green seems wrong | Use `r` and `g` to verify wiring, then read the label and score. The expected classes are `healthy` and `not healthy`, with aliases listed in the sketch. If your export uses another class name, add its exact lowercase spelling to the appropriate comparison. |

## Model memory test

1. If a normal scan still prints `-6`, change `modelOnlyTest` near the top of the ESP32 sketch to `true`, upload and read Serial Monitor at 115200. The ESP32 runs inference once on a blank image with Wi-Fi off. Ignore the prediction. Record whether it prints **Model-only test passed** and compare the two largest-block readings.
2. If the test passes with Wi-Fi off and scans fail, the model fits by itself but the combined setup still needs more memory headroom. If the test also fails, the export is already failing without the web stack. In either case, use a smaller Edge Impulse model for this board.
3. In your Edge Impulse project, keep the Image classification pipeline and **Fit shortest axis** resize mode used in the transcript. If already at 48 × 48, try a smaller image size such as 32 × 32 and a lighter classifier if available. Regenerate features and retrain. Check model testing results before deployment. Export as an **Arduino library**, choose **Quantized (int8)** and enable **EON Compiler** if offered. Install that new export from ZIP in place of the old library.
4. Restore `modelOnlyTest = false`, upload and repeat the phone test. The page reads the exported model's dimensions automatically. A 32 × 32 model expects 3,072 RGB bytes. Changing the sketch's image size by itself does not shrink the model.

The model ZIP is specific to your trained Edge Impulse project and must be installed separately. Use both sketch folders and keep their names as extracted.

## Simulation results

Both sketches ran together in a host-side C++ simulation with simulated GPIOs, simulated time, and a stub classifier. The phone page's JavaScript sent real multipart HTTP requests using simulated image and canvas inputs. The C++ sketch received the uploaded bytes using the same upload callbacks as the ESP32 firmware.

| Test | Result |
| --- | --- |
| Arduino startup, ESP32 serial `r` and `g`, both signals high | Red then green at startup. Manual LED pulses last four simulated seconds. Both LEDs stay off for conflicting signals. |
| 48 × 48 and 32 × 32 photo payloads | 6,912 and 3,072 RGB bytes reached the firmware respectively. Correct LED for each recognized class. |
| Low score or unknown model label | Both LEDs off. |
| Missing, short, oversized, duplicate, wrong-field or aborted upload | HTTP 400. The classifier was never called. |
| Injected classifier `-6` | HTTP 503 with a model-RAM message. Both LEDs off and the next valid scan can run. |
| Undecodable image or interrupted fetch | Page showed an error and let the user retry. |

These checks exercise the program logic. A target Arduino IDE build, photos decoded on the phone, physical wiring and the real model's accuracy and RAM fit require the actual model library and boards.
