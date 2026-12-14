[README.md](https://github.com/user-attachments/files/36347957/README.md)
# secure-multi-sensor-health-monitoring-system
Secure IoT multi-sensor health monitoring system developed at Savonia University of Applied Sciences.
# Secure Multi-Sensor Health Monitoring System

## Project Overview

This project presents the design, development and demonstration of a secure Internet of Things (IoT) multi-sensor health monitoring system.

The prototype uses an ESP32-S3 microcontroller to collect heart rate, blood oxygen saturation (SpO₂) and contact-temperature measurements. Sensor data is transmitted over Wi-Fi using MQTT to a Mosquitto broker and a Python-based backend. Verified readings and security events are presented through a web-based monitoring dashboard.

The project combines embedded systems, wireless communication, data visualisation and cybersecurity mechanisms. It is an educational proof of concept, not a certified medical device.

## Objectives

- Develop an IoT-based multi-sensor health monitoring prototype.
- Collect heart rate, SpO₂ and contact-temperature measurements.
- Display readings and device status locally on an OLED screen.
- Transmit sensor readings to a monitoring application using MQTT.
- Protect communication and verify the authenticity and freshness of incoming messages.
- Demonstrate the security mechanisms through controlled tests.

## Hardware Components

- **Microcontroller:** ESP32-S3 DevKitC-1
- **Heart rate and SpO₂ sensor:** DFRobot Heart Rate and Oximeter Sensor V2.0 (SEN0344, incorporating the MAX30102)
- **Temperature sensor:** MikroElektronika Fever Click board incorporating the MAX30205
- **Display:** SSD1306 OLED, 128 × 64 pixels
- **Enclosure:** Custom 3D-printed handheld enclosure
- **Power:** USB 5 V; the prototype does not use a battery
- Breadboard, jumper wires, soldered pin headers and other supporting components

The two sensors and OLED display communicate with the ESP32-S3 over a shared I²C bus.

## Software and Technologies

- Arduino IDE and C/C++ for ESP32-S3 firmware
- Python 3 for the backend
- Eclipse Mosquitto MQTT broker
- MQTT publish-subscribe messaging
- Paho MQTT (Python client)
- PubSubClient (ESP32 MQTT client)
- HTML, CSS and JavaScript for the web dashboard
- TLS 1.2 for transport encryption
- HMAC-SHA256 for message authentication and integrity verification
- OpenSSL for certificate generation
- NTP for clock synchronisation
- OpenSCAD for enclosure modelling

## System Architecture

The system consists of the sensor node, MQTT broker, Python backend and web dashboard.

```text
  DFRobot SEN0344 / MAX30102
  MAX30205 temperature sensor
  SSD1306 OLED display
              |
          Shared I²C
              |
          ESP32-S3
              |
       Wi-Fi / MQTT over TLS
              |
       Mosquitto broker
              |
       Python backend
  (HMAC and timestamp checks)
              |
       Web dashboard
```

The ESP32-S3 reads the sensors, displays readings locally and publishes messages to the MQTT broker. The Python backend receives the messages and checks their authentication and freshness before the readings are presented on the dashboard.

## Security Implementation

The prototype implements several security mechanisms:

- **TLS encryption:** Protects MQTT communication in transit.
- **Broker authentication:** Uses username and password authentication.
- **Topic-based access control:** MQTT access control lists (ACLs) restrict permitted topic operations.
- **Message authentication:** HMAC-SHA256 allows the backend to verify message authenticity and detect modifications.
- **Replay protection:** Timestamp checks help the backend reject outdated or replayed readings.
- **Secret handling:** Passwords, HMAC keys and private TLS material must be kept out of the public source repository.

The HMAC verification is performed by the Python backend. The MQTT broker can forward a message before the backend verifies it; this is a documented limitation of the prototype.

## Wiring

The ESP32-S3 uses a shared I²C bus for the two sensors and the OLED display.

| Connection | ESP32-S3 |
|---|---|
| VCC / 3.3 V | 3V3 |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |

The project report records these connections and the successful detection of the connected I²C devices. Check the firmware and the physical prototype before changing the wiring information.

## Message Format

The system sends sensor readings as JSON messages containing a device identifier, timestamp, sensor measurements and an HMAC-SHA256 authentication value. The backend verifies the authentication value and timestamp before accepting a reading.

The exact JSON field names and signature-generation procedure must match the firmware and Python backend implementation. Refer to the source code for the authoritative message schema.

## Repository Contents

The repository is intended to hold the project source code and supporting materials, organised according to the files actually committed by the team. The following folder layout is a suggested organisation:

```text
firmware/       ESP32-S3 firmware
backend/        Python application and broker configuration examples
dashboard/      Web dashboard files
case/           3D enclosure design files
docs/           Project documentation and supporting diagrams
```

Folder names may be adjusted to match the team's actual files. Do not add empty or placeholder folders just to match this example.

## Getting Started

This repository's setup instructions should be followed together with the configuration files and documentation committed by the team.

### Firmware

The firmware is developed in the Arduino IDE for the ESP32-S3. The project uses libraries for I²C communication, the OLED display, the heart rate and SpO₂ sensor, Wi-Fi and MQTT.

Before compiling and uploading, identify the exact library versions and configuration required by the firmware. Provide device-specific Wi-Fi, broker and HMAC settings locally. Do not commit real credentials or secret keys.

### Backend and MQTT broker

The backend is implemented in Python and communicates through an Eclipse Mosquitto MQTT broker. Install the Python dependencies listed in the repository's `requirements.txt` file, if provided, and follow the team's broker and TLS configuration instructions.

Do not commit broker password files, private TLS keys, real certificates containing private material, or HMAC secrets.

### Dashboard

The web dashboard presents the monitoring information received by the backend. Follow the dashboard-specific instructions in the repository once its files and launch procedure have been added.

## Testing

The project included functional and controlled security testing. The reported security tests demonstrated rejection of:

- Unauthenticated connection attempts.
- Operations blocked by the configured topic access-control rules.
- Modified or tampered messages.
- Messages without a valid authentication code.
- Replayed or outdated messages.

A spoofed reading was accepted by an unsecured version of the communication pipeline and rejected by the secured version.

Sensor communication was checked using an I²C scanner. The connected OLED display and sensors were detected on the shared bus.

## Data Handling and Secrets

- Use pseudonymous device identifiers, such as `Device_1`, rather than personal names.
- Do not commit real health data or other personal information.
- Do not commit Wi-Fi passwords, MQTT passwords, HMAC keys, private TLS keys or other credentials.
- Keep local secret/configuration files out of Git using `.gitignore`.
- If a secret is accidentally committed, removing it in a later commit is not enough; rotate the exposed credential or key.

## Known Limitations

- The prototype is powered by USB and does not include battery-powered operation.
- The final enclosure is handheld; a fully wearable design was not achieved.
- Sensor measurements were not clinically validated against calibrated medical equipment.
- The system does not provide persistent database storage for long-term data analysis.
- HMAC verification is performed by the backend rather than by the MQTT broker.
- Replay protection relies on timestamp information held in the application's memory.
- TLS protects communication links, but it does not provide end-to-end encryption from the sensor to the backend because the broker can access message contents.

## Team Members

- Jo-ann Chika Obewe
- Naimot Omodolapo Yekini
- Sanduni Edirisinghe
- Oluwatobiloba Ashaolu
- Adebola Omofolarin

## Academic Project

Developed as part of the Internet of Things studies at **Savonia University of Applied Sciences**.

**Disclaimer:** This project is an educational prototype and is not intended for clinical diagnosis, treatment or medical decision-making.
