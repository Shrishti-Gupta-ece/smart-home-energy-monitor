# Calibration (Step 3)
1. Clamp one conductor feeding a resistive load (heater / bulb). Measure true current with a reference clamp meter,
   or compute I = P / V from the load's rating and a measured mains voltage.
2. Open the PlatformIO serial monitor (115200) and run: `cal 1 4.35` (channel 1, known amps).
3. Constant is saved to NVS. Run `show` to confirm. Repeat at 2-3 loads to check linearity (target ≤5 % error).
