# DIY 2-Axis A4 CNC Pen Plotter

A custom-built 2-axis Cartesian CNC pen plotter powered by an **Arduino Uno**, **CNC Shield V3**, **NEMA 17 stepper motors**, and an **MG90S servo** pen-lift mechanism. Controlled directly from Chrome or Edge over USB using a standalone **Web Serial Studio** with smooth single-stroke handwriting and custom font recording.

---

## Physical Prototype (Real Build)

Built on a low-cost wooden frame with stainless steel linear rods, linear bearings, and belt-driven X/Y axes.

![Physical 2-Axis CNC Pen Plotter Overview](build_overview.jpeg)

![Arduino Uno and CNC Shield V3 Electronics](build_electronics.jpeg)

---

## 3D Concept Design (Modeled & Rendered in Blender)

*Note: The images below are 3D mechanical concept renders modeled and rendered in Blender prior to/alongside physical assembly, separate from the real prototype photos above.*

![Blender 3D Concept Overview](render_overview.jpeg)

![Blender 3D Carriage and Servo Close-Up](render_carriage.jpeg)

---

## Key Features

- **Zero-Install Browser Controller (`a4_handwriting_plotter.html`):** Connects directly to the Arduino at `115200` baud using the Web Serial API with a line-by-line `OK` handshake.
- **Natural Single-Stroke Handwriting:** Uses Catmull-Rom splines with configurable slant, spacing, and subtle per-letter variation in both *Flowing Script* and *Natural Print* modes.
- **Custom Handwriting Recorder:** Draw and save your own letters in the browser (stored in `localStorage` with JSON export/import).
- **Anti-Jitter Firmware (`plotter_streamer.ino`):** Detaches the servo signal (`penServo.detach()`) while the pen is down to eliminate Timer1 servo vibration.
- **Smooth Motion Control:** Bresenham line interpolation with trapezoidal acceleration/deceleration ramps to prevent skipped steps.
- **Safety Controls:** Supports an instant serial abort (`!` or `Esc` key) and an optional hardware emergency stop switch on pin `A0`.

---

## Hardware & Wiring

- **Microcontroller:** Arduino Uno
- **Driver Board:** CNC Shield V3 + 2× A4988 Stepper Drivers (1/16 microstepping, 80 steps/mm with 20-tooth GT2 pulleys)
- **Motors:** 2× NEMA 17 Stepper Motors (X and Y axes)
- **Pen Lift:** MG90S Servo connected to the `Z+` endstop pin (`Pin 11`)
- **Power:** 12V DC input to the CNC Shield V3 `12–36V` terminal

**Pin Mapping (`plotter_streamer.ino`):**
- **Enable Motors (Active LOW):** Pin `8`
- **X-Axis Step / Dir:** Pin `2` / Pin `5`
- **Y-Axis Step / Dir:** Pin `3` / Pin `6`
- **Pen Lift Servo:** Pin `11` (`Z+`)
- **Optional Hardware E-Stop:** Pin `A0` (to `GND`)

---

## Quick Start

1. Open `plotter_streamer.ino` in the Arduino IDE, select **Arduino Uno**, and upload it.
2. Connect 12V power to the CNC Shield V3 and plug the Arduino Uno into your PC via USB.
3. Open `a4_handwriting_plotter.html` in **Google Chrome** or **Microsoft Edge**.
4. Click **Connect Plotter**, select your Arduino COM/USB port, run **4cm Dir Check** (pen up) to verify axis directions, and click **Plot Page**.

---

## Future Improvements

- Record and add a live cursive plotting demo video.
- Add heatsinks to the A4988 drivers and tidy up cable routing on the wooden carriage.
- Add physical homing limit switches for automatic `(0, 0)` calibration.
