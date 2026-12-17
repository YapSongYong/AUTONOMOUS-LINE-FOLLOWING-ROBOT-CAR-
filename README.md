# Smart Robot Car

An Arduino-powered line-following robot car that reads coloured floor markings with two RGB colour sensors, avoids obstacles with an ultrasonic sensor, and drives itself to a charging station, where it shows a charging animation on an LCD.

## Features

- **Colour-based path following.** Two TCS34725 RGB sensors read the track and steer the car away from coloured lines.
- **Two routes.** The car avoids a different set of colours depending on whether it is on its normal lap or heading to the charging station.
- **Lap counting.** An IR sensor detects a black marker and counts laps, using a pin-change interrupt and a 30-second lockout so one marker isn't counted twice.
- **Obstacle detection.** An ultrasonic sensor stops the car if something is closer than 10 cm and shows `MOVE` on the LCD. The car resumes once the path is clear.
- **Charging station routine.** A second IR sensor detects the charging station. The car stops, shows a "Charging..." progress bar from 0% to 100%, then displays "Fully Charged!".
- **Non-blocking sensor reads.** Sensor switching uses `millis()` timing instead of `delay()`, so the car keeps responding while it waits for the I2C multiplexer to settle.

## How It Works

### Behaviour by lap

| Black marker count | Mode | Colours the car steers away from |
| --- | --- | --- |
| 0 | Normal track | Red and Blue |
| 1 | Charging track | Green and Blue |

On each pass through `loop()` the car runs the obstacle check first, then the colour tracking for the current mode, then drives the motors.

### Steering logic

The two colour sensors are read alternately through the I2C multiplexer. On the normal track:

- White: drive forward
- Sensor 0 sees a hazard colour: turn **right**
- Sensor 1 sees a hazard colour: turn **left**
- Anything else (Green, Unknown): drive forward

On the charging track, the same logic applies, but the hazard colours are Green and Blue.

### Charging sequence

1. The car passes the black marker once, so `blackCounter == 1`.
2. Only then does the charging IR sensor (A1) start being monitored.
3. When the sensor goes from HIGH to LOW (object detected), charging is armed.
4. When the sensor still reads LOW, the car brakes and plays the charging animation: 11 steps, 3 seconds each (about 33 seconds in total).
5. The LCD shows `Fully Charged!` and the program halts.

### Obstacle detection

Every 60 ms, the ultrasonic sensor sends a pulse. If an object is within 10 cm, the motors brake and the LCD shows `MOVE`. The rest of the loop is skipped until the obstacle is removed.

## Hardware

| Component | Purpose |
| --- | --- |
| ATmega328-based Arduino (e.g. Uno or Nano) | Main controller |
| I2C multiplexer at address `0x70` (e.g. TCA9548A) | Lets two TCS34725 sensors share one I2C bus |
| 2x Adafruit TCS34725 RGB colour sensors | Track colour detection |
| 16x2 I2C LCD at address `0x27` | Status messages and charging animation |
| 2x IR sensors | Black marker (lap) detection and charging station detection |
| HC-SR04 ultrasonic sensor | Obstacle detection |
| Motor driver and 2 DC motors | Left and right drive |

### Pin mapping

| Pin | Function |
| --- | --- |
| `9` (LM1), `6` (LM2) | Left motor |
| `5` (RM3), `3` (RM4) | Right motor |
| `A0` | IR sensor for black marker (pin-change interrupt) |
| `A1` | IR sensor for charging station |
| `11` | Ultrasonic TRIG |
| `10` | Ultrasonic ECHO |
| `7`, `8` | RGB sensor LEDs |
| `SDA` / `SCL` | I2C bus (multiplexer, LCD, RGB sensors) |

### I2C multiplexer channels

| Channel | Device |
| --- | --- |
| 0 | RGB sensor 0 |
| 1 | RGB sensor 1 |
| 2 | LCD |

## Software Requirements

Install these libraries through the Arduino IDE Library Manager:

- **Adafruit TCS34725** (and its dependency, Adafruit BusIO)
- **LiquidCrystal_I2C**
- **Wire** (built in)

## Getting Started

1. Wire the components according to the tables above.
2. Open `SmartRobotCar.ino` in the Arduino IDE.
3. Install the required libraries.
4. Select your board and port, then upload the sketch.
5. Open the Serial Monitor at **9600 baud** if you want to add debug output.
6. Place the car on a track with white ground and coloured guide lines, a black lap marker, and a charging station with an IR-detectable object.

## Calibration

The colour thresholds in `detectColor()` are raw RGB values from the TCS34725 sensors, configured for a 50 ms integration time and 16x gain. Each sensor has its own thresholds because the two sensors respond slightly differently.

If colours aren't detected reliably in your setup (different lighting, track material, or sensor height), print the raw `r`, `g`, `b` values over Serial and adjust the thresholds to match.

Motor speeds are set in `FORWARD()`, `LEFT()`, and `RIGHT()`. The left and right values differ slightly to compensate for motor imbalance, so you may need to tweak them for your car.

### Tunable constants

| Constant | Default | Description |
| --- | --- | --- |
| `lockTime` | 30000 ms | Cooldown between black marker counts |
| `settleDelay` | 75 ms | Wait time after switching multiplexer channels |
| `ultraInterval` | 60 ms | Time between ultrasonic checks |
| Obstacle distance | 10 cm | Stopping distance, set in `ultrasonicTask()` |

## Known Quirks

- **Pin 10 is used twice.** `sensorLED[2]` is defined as pin 10, which is also `ECHO_PIN`. The setup loop only initialises the first two LEDs, so this doesn't cause a problem today, but avoid using the third LED entry without changing the pin.
- **After the second black marker** (`blackCounter >= 2`), neither tracking mode runs, so the car keeps its last motor command.
- **The charging routine is blocking.** Once it starts, the car stops responding to anything else until the sketch halts at the end.

## Project Structure

```
SmartRobotCar/
├── SmartRobotCar.ino   # Main sketch
└── README.md
```
