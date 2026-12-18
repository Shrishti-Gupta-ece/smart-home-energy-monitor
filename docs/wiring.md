# Wiring (low-voltage side only)
Per channel (repeat for each clamp, ESP32 ADC1 pins 34/35/32/33):

```
3V3 ──[10k]──┬──[10k]── GND          bias node ≈ 1.65 V
             ├── 10 µF ── GND
             └── clamp jack SLEEVE
clamp jack TIP ──[100 Ω]──┬── ADC pin
                          └── 0.1 µF ── GND
bias node also feeds the TIP side through the clamp (clamp is a floating source: sleeve=bias, tip=signal)
```
Corrections vs. the source guide: the bias node is tied to the clamp's *return* (sleeve) so the AC rides on 1.65 V;
a series 100 kΩ into the ADC is not needed with a voltage-output clamp and would load the ADC. Use a small 100 Ω series
resistor + 0.1 µF (≈16 kHz low-pass). Only clamps with a built-in burden (voltage output, e.g. SCT-013-030) can connect directly;
current-output clamps (e.g. SCT-013-000) need a burden resistor. Check your clamp's datasheet for its rated amps per 1 V.
Clamp one insulated live conductor only (never live+neutral together). No bare mains work by students.
