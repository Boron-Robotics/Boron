# Sensors, and how real their data is

Boron copies the **data** a sensor reports, not its hardware. A brain that learned from that data should also work with a real sensor. Read this before you change a sensor, add one, or wire a real one to an exported brain.

**The code decides.** The values below are copied from `kPresets` in [`core/components/sensors/`](../core/components/sensors/). Change both in the same commit.

- [What each sensor gives the brain](#what-each-sensor-gives-the-brain)
- [What every sensor can get wrong](#what-every-sensor-can-get-wrong)
- [Each sensor: Boron next to the real one](#each-sensor-boron-next-to-the-real-one)
- [How surfaces and sunlight count](#how-surfaces-and-sunlight-count)
- [What is an estimate](#what-is-an-estimate)
- [What is not modeled](#what-is-not-modeled)
- [Changing or adding a sensor](#changing-or-adding-a-sensor)
- [Using a real sensor with an exported brain](#using-a-real-sensor-with-an-exported-brain)

## What each sensor gives the brain

These formats must never change: old projects and trained brains depend on them.

| Sensor | Values | Meaning |
| :--- | :--- | :--- |
| Ray Fan | one per ray | Distance ÷ `Max Range`, from right to left |
| Sonar | 1 | Nearest distance ÷ `Max Range` |
| Radar | two per ray | Distance ÷ `Max Range`, then closing speed in m/s (plus = coming closer), from right to left |
| Altimeter | 1 | Distance ÷ `Max Range`. It looks down at first, but can point anywhere |
| Depth Grid | rows × columns | Distance ÷ `Max Range`, top row first, each row from right to left. Straight ahead or along each ray, see [Depth Grid](#depth-grid) |
| Object Tracker | 4 | Direction (x ahead, y left, z up, length 1), then distance ÷ `Max Range`. `0, 0, 0, 1` = not seen |
| Accelerometer | 3 | Acceleration in m/s² along its own axes (x ahead, y left, z up) |

- For distances, **1 = nothing seen**. Too far, too close and a lost reading all look like that.
- An Accelerometer feels gravity, as a real one does: `0, 0, 9.81` while standing level, `0, 0, 0` while falling. It is **not** a position sensor. A position worked out from it is metres off within seconds.

## What every sensor can get wrong

In the Inspector, `Works Like` sets all of these at once. `Errors` shows them one by one.

| Setting | What it does |
| :--- | :--- |
| `Noise Std` | Random error, new in every reading |
| `Noise Growth` | More noise with distance, in % of it |
| `Fixed Error` | One error up to this size, the same for a whole episode. A real sensor is also always a bit off in its own way |
| `Step` | Values come in steps of this size |
| `Dropout` | How often a reading is lost, 0 to 1. A lost one looks like nothing seen; an Accelerometer keeps its last value |
| `Delay` | Time until a reading arrives, up to 30 % more or less per episode |
| `Beam Width` | How wide a ray is. Five thin rays stand for it, and the nearest thing counts |
| `Sunlight Limit` | Above this much light, a light sensor loses range |

The very first start in Preview has no `Fixed Error`, and exactly the set `Delay`.

`Perfect (Not Real)` turns everything off. Projects from before 2026-12-30 are like that until `Make Realistic` is clicked.

## Each sensor: Boron next to the real one

Every preset follows one real sensor, but the app only shows a general name. "Boron" is what the preset is set to, "Real" is what the source says. Where "Real" is a dash, see [What is an estimate](#what-is-an-estimate).

### Ray Fan

Code: [`ray_fan.cpp`](../core/components/sensors/ray_fan.cpp). Its rays are measured one after another while it turns (`Spins`), so a scan is skewed while the robot moves.

| | `Small 2D LiDAR` | Real: RPLIDAR C1 | `Long-Range 2D LiDAR` | Real: RPLIDAR S2 |
| :--- | :--- | :--- | :--- | :--- |
| Range | 0.05 to 12 m | 0.05 to 12 m (white) | 0.05 to 30 m | 30 m (white) |
| On dark things | 6 m | 6 m | 15 m | 10 m |
| Turns per second | 10 | 8 to 12, usually 10 | 10 | 10 |
| Error | noise 0.8 cm, fixed 1.5 cm | ±3 cm | the same | ±3 cm |
| Step | 1.5 cm | 1.5 cm | 1.3 cm | 1.3 cm |
| Sunlight limit | 40 klux | 40 klux | 80 klux | 80 klux |
| Beam, lost, delay | 0.5°, 1 %, 10 ms | – | 0.5°, 1 %, 10 ms | – |

A real one measures every 0.72° or finer. Boron uses fewer rays, which the user chooses.

Sources: [RPLIDAR C1](https://files.waveshare.com/wiki/RPLIDAR-C1/SLAMTEC_rplidar_datasheet_C1_v1.0_en.pdf), [RPLIDAR S2](https://bucket-download.slamtec.com/4a5f962943b5140f97ae3b7fab7ed9bdf2adee11/SLAMTEC_rplidar_datasheet_S2_v2.0_en.pdf)

### Altimeter

Code: [`altimeter.cpp`](../core/components/sensors/altimeter.cpp).

| | `Small Laser` | Real: TFmini-S | `Long-Range Laser` | Real: TF02-Pro |
| :--- | :--- | :--- | :--- | :--- |
| Range | 0.1 to 12 m | 0.1 to 12 m (white) | 0.1 to 40 m | up to 40 m, **see below** |
| On dark things | 6 m | 7 m | 20 m | – |
| Readings per second | 100 | 1 to 1000, usually 100 | 100 | **not confirmed** |
| Error | noise 1.2 cm + 0.2 %, fixed 2.5 cm | ±6 cm up to 6 m, then ±1 % | noise 1 cm + 0.25 %, fixed 2 cm | ±5 cm up to 5 m, then ±1 % |
| Step | 1 cm | 1 cm | 1 cm | – |
| Beam | 2° | 2° | 3° | 3° |
| Sunlight limit | 70 klux | works at 70 klux | 100 klux | **not confirmed** |
| Lost, delay | 0.5 %, 10 ms | – | 0.5 %, 10 ms | – |

The sources for the TF02-Pro disagree: the maker says 40 m, ArduPilot lists 13.5 m. Check its data sheet before you rely on it.

Sources: [TFmini-S](https://files.waveshare.com/upload/2/26/SJ-PM-TFmini-S-01_A01_Datasheet.pdf), [TF02-Pro at a shop](https://www.mouser.in/en/new/benewake/benewake-tf02-pro/), [TF02-Pro at ArduPilot](https://ardupilot.org/copter/docs/common-benewake-tf02-lidar.html)

### Sonar

Code: [`sonar.cpp`](../core/components/sensors/sonar.cpp). It reports the first echo that is loud enough. The less of its cone something fills, the closer it has to be. With `Can Miss Echoes`, it also misses slanted and soft things.

| | `Small Ultrasonic` | Real: HC-SR04 | `Long-Range Ultrasonic` | Real: LV-MaxSonar-EZ |
| :--- | :--- | :--- | :--- | :--- |
| Range | 0.02 to 4 m | 0.02 to 4 m | 0.15 to 6.45 m | 0.15 to 6.45 m |
| Cone | 15° | 15° | 30° | differs per model |
| Readings per second | 16 | at most one per 60 ms | 20 | one per 49 ms |
| Step | 3 mm | 3 mm | 2.54 cm | 1 inch |
| Error | noise 0.3 cm + 0.2 %, fixed 2 cm | – | noise 1 cm + 0.2 %, fixed 3 cm | – |
| Lost, delay | 2 %, 25 ms | – | 2 %, 45 ms | – |

The HC-SR04 manual asks for a smooth target of at least 0.5 m².

Sources: [HC-SR04](https://www-users.cs.york.ac.uk/~mjf/roach/Datasheets/HCSR04_Manual.pdf), [LV-MaxSonar-EZ](https://www.maxbotix.com/documents/LV-MaxSonar-EZ_Datasheet.pdf), [how ultrasonic sensors work](https://maxbotix.com/blogs/blog/how-ultrasonic-sensors-work)

### Radar

Code: [`radar.cpp`](../core/components/sensors/radar.cpp). A speed above `Speed Limit` starts over at the other end: 6 m/s towards it reads as 3.6 m/s away from it.

| | `Small mmWave Radar` | Real: TI IWR6843 reference design |
| :--- | :--- | :--- |
| Range | 0.3 to 12.8 m | up to 12.79 m |
| View | 120° | 120° (and 40° up and down) |
| Readings per second | 10 | 10 |
| Step | 12.5 cm | tells things 12.5 cm apart |
| Speed limit | 4.8 m/s | 1.6 m/s, up to three times that with more processing |
| Speed noise | 0.05 m/s | tells speeds 0.05 m/s apart |
| Beam | 15° | about 15°, from TI's forum for the related AWR1843 |
| False echoes | 1 % per ray | they exist, how often is not said |
| Error | noise 3 cm, fixed 3 cm | – |
| Lost, delay | 5 %, 50 ms | – |

Range and speed of such a radar depend on how it is set up, so these are one example.

Sources: [TI reference design](https://ti.com/document-viewer/lit/html/TIDUEI1C/key-system-specifications-id-76d97e34-85ff-45c3-8c0e-d20c3e200186.html), [false echoes on a moving robot](https://e2e.ti.com/support/sensors-group/sensors/f/sensors-forum/909278/iwr6843aopevm-ghost-points-in-moving-robot)

### Depth Grid

Code: [`depth_grid.cpp`](../core/components/sensors/depth_grid.cpp). A cell where something near ends in front of something far is sometimes empty (`Lost at Edges`).

**`Measure Straight Ahead`** decides which distance a cell reports. On, it is how far ahead something is, so a flat wall 2 m away is 2 m in every cell. Off, it is the length of the slanted ray, about 3.2 m in the corners of the `Depth Camera`. Depth cameras and the chip below [report](https://community.st.com/t5/imaging-sensors/vl53l5cx-range-does-not-necessarily-mean-what-you-would-expect/td-p/86833) [the first](https://github.com/IntelRealSense/librealsense/wiki/Projection-in-RealSense-SDK-2.0), so new ones have it on. Projects from before 2026-12-31 have it off, and brains that learned that way need it off. `Max Range` and `Blind Zone` count the same way. A cell more than about 84° to the side reads nothing while it is on.

| | `Depth Camera` | Real: RealSense D435 | `Time-of-Flight Chip` | Real: VL53L5CX |
| :--- | :--- | :--- | :--- | :--- |
| Range | 0.28 to 10 m | from about 0.2 to 0.28 m | 0.02 to 3.5 m | 0.02 to 4 m, 3.5 m on white |
| View | 87° × 58° | 87° × 58° | 45° × 45° | 45° × 45° |
| Readings per second | 30 | 30 | 15 | 15 with 8 × 8 cells |
| Error | noise 0.2 cm + 1 %, fixed 1 cm | about 1.4 cm at 2 m, **see below** | noise 0.4 cm + 1.7 %, fixed 0.5 cm | ±5 % in the dark, ±8 to 11 % at 5 klux |
| Sunlight | no effect | – | limit 1.6 klux, so 1.1 m at 5 klux | 1.1 m at 5 klux |
| On dark things | 5 m | – | 1.75 m | 1.3 m |
| Beam of a cell | 3° | – | 5.6° | 45° ÷ 8 |
| Lost at edges | 50 % | – | 30 % | – |
| Lost, delay | 1 %, 40 ms | at least 99 % arrive | 2 %, 35 ms | – |

**Known gap:** the noise of a depth camera grows with the *square* of the distance, in Boron evenly. By the maker's formula it is about 9 cm at 5 m and 36 cm at 10 m; Boron gives about 5 and 10 cm. So it is realistic up to about 3 m and too good beyond.

Sources: [accuracy of RealSense D400](https://support.realsenseai.com/hc/en-us/articles/360059129453-Depth-accuracy-for-Intel-RealSense-D400-Series-Cameras), [VL53L5CX](https://cdn.sparkfun.com/assets/6/e/3/0/6/vl53l5cx-datasheet.pdf)

### Object Tracker

Code: [`tracker.cpp`](../core/components/sensors/tracker.cpp). With `Can Be Blocked`, something in between hides the target. Glass does not, unless looked at straight on.

| | `Camera with Markers` | Real: AprilTag camera on a robot | `Motion Capture` | Real: motion capture in the same study |
| :--- | :--- | :--- | :--- | :--- |
| Range | 0.1 to 5 m | – | up to 40 m | – |
| View | 80° | – | 360° | – |
| Readings per second | 30 | 17 to 40 | 100 | – |
| Delay | 70 ms | 72 ms (up to 105) | 5 ms | 2 ms |
| Error | noise 1 cm + 0.5 %, fixed 1 cm | half within 1.2 to 1.6 cm, 95 % within 3 to 4.5 cm | noise 0.1 cm, fixed 0.1 cm | – |
| Direction noise | 0.4° | – | 0.05° | – |
| Lost | 2 % | 1 to 16 % of the gaps are over 100 ms | never | – |
| Can be blocked | yes | yes | no | – |

The error of the real camera is without a fixed offset of about 4.6 cm, which the study took out first. A camera that nobody calibrated is further off.

Source: [localization and tracking with a robot's own camera](https://arxiv.org/pdf/2610.06215)

### Accelerometer

Code: [`accelerometer.cpp`](../core/components/sensors/accelerometer.cpp).

| | `Small Accelerometer` | Real: ADXL345 |
| :--- | :--- | :--- |
| Measures up to | 16 g | 2, 4, 8 or 16 g |
| Readings per second | 100 | 0.1 to 3200 |
| Step | 0.038 m/s² | 3.9 mg = 0.038 m/s² |
| Noise | 0.04 m/s² | about 1 step |
| Fixed error | up to 0.4 m/s² per axis | usually ±35 mg (x, y) and ±40 mg (z), so 0.34 and 0.39 m/s²; at worst ±150 and ±250 mg |
| Delay | 5 ms | – |

Sources: [ADXL345, revision B changes](https://wcm-cce.cldnet.analog.com/media/en/pcn/ADI_PCN_10_0327_Rev_A_ADXL345_Rev.%20B.doc), [ADXL345-EP](https://wcm-cce.cldnet.analog.com/media/en/technical-documentation/data-sheets/ADXL345-EP.pdf), [ADXL345](https://people.ece.ubc.ca/edc/7660.jan2018/ADXL345.pdf)

## How surfaces and sunlight count

Code: [`core/finish.cpp`](../core/finish.cpp). `Finish` of an object says how much of a sensor's range is left on it. It does not change how the object looks.

| Finish | Light (Ray Fan, Altimeter, Depth Grid) | Sound (Sonar) | Radio (Radar) |
| :--- | :--- | :--- | :--- |
| Normal | all | all, up to 25° slanted, then nothing | all |
| Dark | half | as Normal | all |
| Shiny | all up to 20° slanted, then nothing | as Normal | all |
| Glass | half when hit within 8° of straight on, else it looks through | as Normal | 70 % |
| Soft | all | half, up to 45° slanted, then nothing | 60 % |

The ground sends sound back up to 60° slanted. The whole column for sound only counts with `Can Miss Echoes`.

**Sunlight:** above its limit, a light sensor keeps `limit ÷ sunlight` of its range. As a guide: 0 = indoors, 20 = outdoors in the shade or under clouds, 100 = a bright summer day (klux).

## What is an estimate

No source gave a number for these. If you find or measure one, use it and move it to its table above.

- **Ray Fan:** beam width.
- **Sonar:** the angle at which it hears nothing, soft things, noise and fixed error, and how much of the cone must be filled.
- **Radar:** how often it has false echoes, noise and fixed error, shortest range, soft things and glass.
- **Depth Grid:** cells lost at edges, beam width of the camera, its longest range.
- **Object Tracker:** range, view and direction noise, and everything of `Motion Capture` except that it is fast.
- **All:** shiny things and glass, most lost readings, and delays except the one of `Camera with Markers`.
- **`Dark`** is half the range for every light sensor. The real ones above lie between 33 % and 58 %.
- **How an error splits** into noise and a fixed part. Data sheets mostly give one number for both.

## What is not modeled

- Rain, fog, dust and dirt on the sensor.
- Sensors that disturb each other.
- Errors that change with temperature, or slowly over time.
- A mirror that shows a second, false room. A `Shiny` thing is only missing.
- The weight of a sensor. Add it to its part.
- **Signals of the body** (speed, turn rate, gravity direction, goal direction and distance) are always exact. On a real robot they come from sensors too, so this is the largest gap left. One [drone simulator](https://arxiv.org/pdf/2606.08039) uses noise of 1 cm, 5 cm/s, 1° and 0.05 rad/s, and up to 20 ms delay.

## Changing or adding a sensor

1. **Find the maker's data sheet first.** Shops and forums copy errors. If two sources disagree, write that down here.
2. **Look for:** range on white and on dark things, shortest range, readings per second, accuracy, step (resolution), beam or view, sunlight, delay.
3. **Mind the units.** "±3 cm" is a limit, not `Noise Std`. When noise and fixed error are added up, about 95 % of all readings should be inside of it. 1 mg = 0.00981 m/s².
4. **Put the values** into `kPresets` of the sensor's file, with the real sensor in a comment. Names in the app stay general, never a brand.
5. **Errors stay off by default** in `SensorErrors`, so that old projects read exactly as before.
6. **Add a line to the data sheet test** in [`tests/test_sensing.cpp`](../tests/test_sensing.cpp). It measures a wall 300 times and checks that the error is neither larger than promised nor much smaller.
7. **Explain it** in its file in [`assets/help/sensors/`](../assets/help/sensors/), which the question marks in the Inspector show and AI apps read.
8. **Update this file** in the same commit.

What all sensors share is in [`core/sensing.cpp`](../core/sensing.cpp). How to add a new kind is in [`ai/ARCHITECTURE.md`](../ai/ARCHITECTURE.md).

## Using a real sensor with an exported brain

`io_manifest.json` in the export lists every input with its order, unit and range. For each sensor:

- **Same scale:** divide the distance by the `max_range` of the manifest, not by the real sensor's own range. Cut it off at 1.
- **Nothing seen = 1**, never 0 or the sensor's own error code.
- **Same order:** many sensors count from left to right, Boron counts from right to left.
- **Same directions:** x ahead, y left, z up, seen from the sensor. Turn the values if it is mounted differently.
- **Same kind of distance:** a Depth Grid without `Measure Straight Ahead` wants the length of the ray. Divide what a depth camera reports by cos(angle to the side) × cos(angle up or down) of the cell.
- **Large pictures:** for each cell of a Depth Grid, take a near one of the pixels in its direction, and leave out empty ones.
- **Same number of rays:** choose the measured angles nearest to Boron's rays.
- **Accelerometer:** in m/s², not in g, with gravity left in.
- **Keep the last value** until the next one arrives.
- **Compare before the robot moves:** hold it in front of a wall, in Boron and for real, and look at both numbers.
