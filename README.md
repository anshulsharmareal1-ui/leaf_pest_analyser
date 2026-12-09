# leaf_pest_analyser
# SmartCrop — AI-Based Leaf Health Detection

SmartCrop is an embedded plant-leaf classification prototype. A user selects a leaf image on a phone connected to the ESP32's Wi-Fi access point. The ESP32 hosts a small web interface, preprocesses the image to the dimensions required by the deployed Edge Impulse model, runs inference locally, and sends a digital status signal to an Arduino. The Arduino controls green and red indicator LEDs.

> **Prototype note:** This project is a demonstration of image classification, not a validated agricultural diagnostic tool. Model predictions depend on the training data, image conditions, and confidence threshold. Do not use the output as the sole basis for crop-treatment decisions.

## System architecture

![SmartCrop system architecture](docs/smartcrop-system-architecture.png)

## Hardware

- ESP32 development board (hosts Wi-Fi AP, web server, and AI inference)
- Arduino Uno R3 or classic ATmega328P Nano (LED controller)
- One green LED and one red LED
- Two 220–330 Ω current-limiting resistors
- Jumper wires and breadboard
- Two USB data cables and a smartphone
- Common ground between ESP32 and Arduino

## Signal connections

| ESP32 / Arduino connection | Purpose |
|---|---|
| ESP32 GPIO 23 → Arduino D2 | Red / unhealthy signal |
| ESP32 GPIO 22 → Arduino D3 | Green / healthy signal |
| ESP32 GND ↔ Arduino GND | Common ground |
| Arduino D10 → resistor → red LED anode | Red indicator output |
| Arduino D9 → resistor → green LED anode | Green indicator output |
| LED cathodes → GND | LED return |

The supplied Arduino sketch treats D2 and D3 as digital inputs. Do not connect the ESP32 5 V pin to the Arduino signal pins. Keep both boards powered during operation.

## Repository layout

```text
SmartCrop-GitHub/
├── README.md
├── .gitignore
├── firmware/
│   ├── ESP32_SmartCrop/
│   │   └── ESP32_SmartCrop.ino
│   └── Arduino_LEDs/
│       └── Arduino_LEDs.ino
└── docs/
    ├── SETUP_AND_TROUBLESHOOTING.md
    └── smartcrop-system-architecture.png
```

## Software requirements

- Arduino IDE
- Espressif ESP32 board package
- Edge Impulse Arduino library exported from your own trained image-classification project
- A phone browser with JavaScript and image/canvas support

The ESP32 sketch currently includes `anshul1663-project-1_inferencing.h`. Install the matching Edge Impulse Arduino library ZIP in Arduino IDE. If your export uses a different header name, update the include line to match it. The trained model library is not included in this repository because it is specific to the Edge Impulse project and was not part of the supplied source files.

## Setup

1. Open `firmware/Arduino_LEDs/Arduino_LEDs.ino` in Arduino IDE, select Arduino Uno (or classic Nano), choose its port, and upload.
2. Open `firmware/ESP32_SmartCrop/ESP32_SmartCrop.ino` in another Arduino IDE window. Select the ESP32 board and port, install the matching Edge Impulse library, and upload.
3. Open the ESP32 Serial Monitor at **115200 baud**. The sketch prints the access-point address (normally `192.168.4.1`).
4. Connect the phone to the `SmartCrop_AI` Wi-Fi network. If prompted that it has no internet, stay connected.
5. Open `http://192.168.4.1`, choose a leaf photo, and press **Analyze leaf**.
6. The browser center-crops/resizes the image to the model dimensions, converts it to RGB pixels, and uploads those pixels to the ESP32 for inference.

For detailed wiring, upload steps, serial commands, and troubleshooting, see [SETUP_AND_TROUBLESHOOTING.md](docs/SETUP_AND_TROUBLESHOOTING.md).

## Model and confidence threshold

The ESP32 sketch reads the model input dimensions from the Edge Impulse library. The observed 48 × 48 model produces 6,912 RGB bytes per image (`48 × 48 × 3`). The current source uses:

```cpp
constexpr float minimumScore = 0.80f;
```

A recognized class must meet this threshold before an LED status is accepted. Lowering the threshold can make the demo respond more often, but it can also increase incorrect classifications. Choose a threshold using held-out test images and report the model's limitations.

## LED behavior

- Healthy prediction meeting the threshold: ESP32 GPIO 22 goes HIGH → Arduino D3 → green LED on Arduino D9.
- Not-healthy prediction meeting the threshold: ESP32 GPIO 23 goes HIGH → Arduino D2 → red LED on Arduino D10.
- Low-confidence or unrecognized result: both signals and both LEDs remain OFF.
- The ESP32 also accepts `r` and `g` in Serial Monitor for manual signal testing.

## Limitations

- The classifier's accuracy depends on the quality and diversity of its training and test images.
- Different camera distances, lighting, angles, and backgrounds can change predictions.
- A low confidence score means the model is uncertain; it does not prove that a leaf is healthy or unhealthy.
- The Edge Impulse model library must be supplied/installed separately.
- The setup guide describes the supplied prototype wiring and code; verify physical wiring before powering the circuit.

## License

Add a license before publishing if you want others to reuse or modify this project. Also check the license of your Edge Impulse model and any training images before sharing them.

