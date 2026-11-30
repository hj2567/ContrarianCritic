# The Contrarian: An Interactive Robotic Art Critic

**The Contrarian** is an interactive robotic art critic that challenges conventional perceptions of artistic value. Using the Harvard Art Museums API, the device retrieves and displays artworks in real time while expressing approval or disapproval through a custom, 3D-printed thumb-shaped servo horn.

Unlike a conventional critic, The Contrarian favors overlooked artworks while dismissing those that receive greater public attention. By pressing a button, viewers can discover new artworks and observe the critic's response, questioning the relationship between popularity and artistic merit.

## Project Demo

<img width="800" height="450" alt="demo" src="https://github.com/user-attachments/assets/cc8583d5-9ed4-4286-a20a-b766e3b8a8fc" />

## Recreation

### What You Need

- LilyGo T-Display ESP32
- SG90 micro servo motor
- USB-C cable
- Jumper wires
- 5V power supply suitable for the servo
- 3D printer and filament
- Computer with the [Arduino IDE](https://www.arduino.cc/en/software)
- [Harvard Art Museums API key](https://harvardartmuseums.org/collections/api)
- The following Arduino libraries:
  - [`TFT_eSPI`](https://github.com/Bodmer/TFT_eSPI) by Bodmer
  - [`ESP32Servo`](https://github.com/madhephaestus/ESP32Servo)
  - [`PNGdec`](https://github.com/bitbank2/PNGdec) by Larry Bank
  - [`Arduino_JSON`](https://github.com/arduino-libraries/Arduino_JSON)

### Setup

1. Download and install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Add ESP32 support to the Arduino IDE by following the [Arduino-ESP32 installation guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html).
3. Install the four required libraries through the Arduino IDE Library Manager.
4. Configure `TFT_eSPI` for the LilyGo T-Display:
   - Locate the `TFT_eSPI` library folder in your Arduino libraries.
   - Open `User_Setup_Select.h`.
   - Comment out: `#include <User_Setup.h>`
   - Uncomment: `#include <User_Setups/Setup25_TTGO_T_Display.h>`
5. Request an API key from the [Harvard Art Museums API](https://harvardartmuseums.org/collections/api).
6. Connect the LilyGo T-Display ESP32 to your computer with a USB-C cable.
7. In the Arduino IDE, select the appropriate ESP32 board and serial port under **Tools**.

### Hardware Connections

Connect the SG90 servo motor according to the following configuration:

| Servo Wire | Connection |
| --- | --- |
| Signal (Orange) | GPIO 27 |
| Power (Red) | 5V power supply |
| Ground (Brown) | GND |

Ensure that the servo power supply and ESP32 share a common ground.

The project uses the built-in button on GPIO 35, so no additional button is required.

### 3D Printing and Assembly

1. Download the custom [Thumb Servo Horn](CAD/Thumb%20Servo%20Horn.stl) and [Enclosure](CAD/Enclosure.stl) CAD files from this repository.
2. Export the models as STL files if necessary and 3D print both components.
3. Secure the SG90 servo motor inside the enclosure.
4. Attach the custom thumb-shaped servo horn to the motor.
5. Connect the servo motor to the ESP32 according to the wiring configuration above.
6. Place the ESP32 inside the enclosure, ensuring that the display and built-in button remain accessible.
7. Calibrate the servo by adjusting the `SERVO_MIN` and `SERVO_MAX` values in the Arduino sketch until the thumb aligns with the intended positions. Stay within the supported pulse-width range of your servo and avoid forcing it against its mechanical limits.

The enclosure uses the provided course design, while the custom thumb-shaped servo horn was designed specifically for this project.

### Running the Project

1. Clone or download this repository.
2. Open `ContrarianCritic/ContrarianCritic.ino` in the Arduino IDE.
3. Enter your WiFi network name, WiFi password, and Harvard API key in the `ssid`, `password`, and `API_KEY` variables at the beginning of the sketch.
4. Verify the sketch to make sure it compiles successfully.
5. Upload the sketch to the LilyGo T-Display ESP32.
6. After connecting to WiFi, the device will automatically retrieve and display an artwork from the Harvard Art Museums collection.
7. The servo will express its judgment based on the artwork's total number of page views:
   - **Fewer than 100 page views:** Thumbs up.
   - **100 or more page views:** Thumbs down.
8. Press the built-in button to retrieve another artwork and observe the critic's response.

The popularity threshold can be adjusted by modifying the `POPULARITY_THRESHOLD` variable in the Arduino sketch.

If an artwork fails to load, the device automatically attempts to retrieve another suitable artwork. The Arduino Serial Monitor can be opened at 115200 baud to view artwork metadata, download status, and debugging information.

## Project Blog

For more about the concept, design decisions, physical fabrication, and development process behind **The Contrarian**, visit my [Project Blog](https://app.notion.com/p/Module-4-APIs-3dc28368cff980de9ea0eba66c382200).
