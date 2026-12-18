"""Hardware-free test: publishes realistic fake circuits to MQTT in the same JSON format as the firmware.
Usage: python tools/simulator.py [--host localhost]"""
import argparse, json, math, random, time
import paho.mqtt.client as mqtt

ap = argparse.ArgumentParser(); ap.add_argument("--host", default="localhost"); ap.add_argument("--port", type=int, default=1883)
a = ap.parse_args()
V = 230.0
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="sim-node1")
c.will_set("home/status/node1", "offline", retain=True)
c.connect(a.host, a.port); c.loop_start(); c.publish("home/status/node1", "online", retain=True)

def load(ch, t):
    h = (t / 3600) % 24
    if ch == 1:   # fridge-like duty cycle + overnight standby
        return 0.6 + (1.2 if int(t / 600) % 2 else 0) + random.gauss(0, .02)
    if ch == 2:   # evening lighting/TV
        return 1.5 if 18 <= h < 23 else 0.1
    if ch == 3:   # AC, afternoon
        return 6.0 + random.gauss(0, .2) if 13 <= h < 17 else 0.0
    return 0.05 + abs(math.sin(t / 900)) * 0.3  # misc

wh = [0.0] * 4; last = time.time()
while True:
    now = time.time(); dt = now - last; last = now
    for i in range(4):
        irms = max(0.0, load(i + 1, now)); va = irms * V; wh[i] += va * dt / 3600
        c.publish(f"home/energy/node1/c{i+1}", json.dumps({"Irms": round(irms, 3), "apparent_va": round(va, 1), "wh_total": round(wh[i], 3), "uptime_s": int(now % 1e6)}))
    time.sleep(1)
