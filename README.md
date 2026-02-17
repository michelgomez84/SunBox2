# 90420_LOUNGERA_LOCK_BOX_ALPHA_PROTOTYPE

## Firmware Architecture

### Submodules
There are 5 Library Submodules for this project:
* ePaper Library
* RFID Library
* Arduino-ESP32 Library
* RadioLib
* QR-Code-generator

#### ePaper Display
[Waveshare e-Paper Master Repo](https://github.com/waveshareteam/e-Paper/tree/master)

A trimmed copy of just the C library files has been copied into a local repo here:
[Waveshare C Library](https://github.com/mattmcclellan211/Waveshare-ePaper-C-Lib)

Within the library, there are 4 components:
* Config
  * Configure the emodule to work with the underlying architecture
* Fonts
  * Art assets for drawing text to the display
* GUI
  * `GUI_BMPfile.c` functions to draw BMP file to a frame buffer
  * `GUI_Paint.c` functions to draw basic shapes, lines, etc. to a frame buffer
* e-Paper
  * Primary functions to initalize and draw to the screen


#### RFID Module
Forked from officialy released library here: [MFRC522-I2C-Library](https://github.com/arozcan/MFRC522-I2C-Library)

This module is built on the Wire functionality of the Arduino C library.  The `arduino-esp32` module must be included for this to compile and run.

Use the `rfid_init` function to initialize the I2C bus and the `rfid_dowork` function to trigger the module to scan for RFID tags.  When a tag is scanned, a buffer is created on the heap, the memory contents of the tag are dumped to the buffer and returned to the calling function.  **IMPORTANT:** This buffer must be freed by the calling function or there will be a memory leak on each RFID tag scanned.

#### Arduino-ESP32
Library directly used as submodule here: [arduino-esp32](https://github.com/espressif/arduino-esp32)

This module is used for the Wire library to make the RFID module simply drop-in.

#### LoRa Module
Library directly used as submodule here: [RadioLib](https://github.com/jgromes/RadioLib)

This prototype build is "LoRa ready", but no code has been developed to actually integrate LoRa functionality yet.

#### QR Code Generator
Library directly used as submodule here: [QR-Code-generator](https://github.com/nayuki/QR-Code-generator)

This library is used to dynamically generate QR codes to display on the e-Paper display.  Given that the QR code is static, it could be pre-rendered and displayed as a BMP file, but this module gives more flexibility for the future.

---
### GPIO
There are 3 primary ADC inputs, 3 digital inputs, and 5 digital outputs.
#### ADC
The following are ADC inputs:
* Thermistor (GPIO 4): Measures temperature of the internal battery.
* External Charge (GPIO 7): Measures current being pushed out to the external USB-C port.
* Internal Battery (GPIO 5): Measures the voltage of the internal battery.

#### Digital I/O
The following are digital inputs:
* Battery Charge (GPIO 47): External battery is charging the Internal battery (Active LOW)
* Battery Standby (GPIO 21): External battery connected, but Internal battery is fully charged (Active LOW)
* Latch Sense (GPIO 35): Feedback from the latch.  High when latch is closed, low when latch is open.

The following are digital outputs:
* Latch control (GPIO 36): Cause the latch to open.  Requires ~4 seconds to fully cycle the latch as per thier datasheet. (Active LOW)
* External Charge Control (GPIO 45): Disable the external charing circuit (for use when overheating).
* Buzzer (GPIO 8): Simple buzzer to allow user feedback.  Not currently implemented in software.
* Internal Charge Control (GPIO 48): Disable internal charging circuit (for use when overheating).
* 5V Power Control (GPIO 0): Disable the 5V regulator circuit.  This will disable the RFID and Latch.

---
### The Sunbox Object

Everything needed to track the state of the device is encapsulated within a structure hierarhy.
The following are the structures used to organize these variables:
* `sunbox_t`
  * State flags
  * Any IPC variables
  * Handles for CA/Cert/Keys
  * Handles for ADC
  * All internal buffers
    * String buffer for text to the ePaper display
    * ePaper frame buffer
    * MQTT topic buffer
    * JSON parser buffer
    * QR Code Gen buffers (2)
* `sunbox_state`: Holds the state variables matching the AWS backend's Device Shadow
  * `isLocked`: Status of the latch
  * `pin`: PIN of the registered user's RFID
  * `valid_until`: Expiration date of the registered user
  * `batteryLevel`: Reported battery state in percentage
* `sunbox_config_t`: Holds configuration information needed for the MQTT connection
* `sunbox_reservation_t`: For future use.  Possibly to be merged into `sunbox_state`

in the `sunbox_t` struct.  
Within the `sunbox_t` master struct, the following structures are used for organization:
, the `sunbox_state` struct holds the actual state variables matching the AWS Shadow backend.

---
### MQTT
All communication with AWS uses MQTT.  Serialization will also leverage the MQTT client code.

For the Alpha Prototype, serializaiton will connect to a broker on the local network (`mqtt://192.168.1.145:1883`).  Afterwards, the AWS connection is to the backend broker here: `mqtts://a3cb73t1l9mlil-ats.iot.us-east-2.amazonaws.com:8883`


---
### JSON
The basic structure of the JSON communication with the AWS backend is structured as follows:
```
{
  "state": {
    "desired": {
      "lockerStatus": "locked",
      "code": {
        "pin": "007",
        "validUntil": "2024-12-23T20:00:00.000Z"
      },
      "batteryLevel": "75"
    },
    "reported": {
      "lockerStatus": "locked",
      "code": {
        "pin": "007",
        "validUntil": "2024-12-23T20:00:00.000Z"
      },
      "batteryLevel": "75"
    }
  }
}
```

---
### Serialization
When the device powers up, it will check for 4 files in SPIFFS:
* `/cfg`: Device configuration
  * `unit_id`: The name this device presents itself to the AWS Backend as
  * `wifi_ssid`: The local Wi-Fi station name to connect to
  * `wifi_pw`: The locla Wi-Fi station password
* `/ca.pem`: Certificate Authority PEM file.  This establishes who we trust when trying to connect to AWS.
* `/cert.pem`: Our signed certificate.  Used for the cloud to trust us.
* `/private_key.pem`: Our private key.  Used to establish the secure (TLS) connection to the cloud backend.

If any of these files are missing, the device goes into "serialization mode".  While in this mode, it will attempt to connect to a local MQTT broker and request these files from a the local server.  
The device posts on the topic `/[MAC]/get/[file]`, where `[MAC]` is the MAC address of the Wi-Fi radio and `[file]` is the missing file (as described above).
Once all of the missing files are recieved, the device will disconnect and attempt to connect to the AWS backend.
**NOTE:** There is currently no way to change serialization once the files are present except by reprogramming the board.  A process by which to reset as well as a provisioning process are to be developed in a future release.

---
### Provisioning

Not yet implemented.  Currently, provisioning can only be done by setting the SSID/Password during the serialization process.  
