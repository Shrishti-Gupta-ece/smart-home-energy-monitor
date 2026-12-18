# Smart Home Energy Monitoring System

Real-time, per-circuit electricity monitoring built with **ESP32 + CT clamps, MQTT, InfluxDB, Grafana and Home Assistant**. The whole server stack starts with one Docker Compose command, and a built-in simulator lets you run and test everything **without any hardware**.

![Project overview](docs/overview.png)

## Why this project

Homes, hostels and small facilities usually see only a monthly bill. They cannot tell which appliance wastes power, or what keeps running overnight on standby. This project gives utility-style visibility using low-cost, non-invasive sensors and open-source tools:

- Per-circuit current, apparent power (VA) and energy (kWh)
- Cost tracking, daily usage and standby baseline
- Automatic alerts for standby waste, finished appliance cycles, peak load and a node going offline

## Architecture

```
CT clamp -> ESP32 -> Mosquitto (MQTT) -+-> Telegraf -> InfluxDB -> Grafana
(current)   (Irms, VA, Wh)             |
                                       +-> Home Assistant (sensors, Energy page, alerts)
```

| Component | Role |
|---|---|
| CT clamps (non-invasive) | Measure current without touching mains wiring |
| ESP32 | Samples the signal, computes Irms, apparent power and energy, publishes JSON |
| Mosquitto | MQTT message broker |
| Telegraf | Consumes MQTT and writes to InfluxDB |
| InfluxDB 2 | Time-series storage |
| Grafana | Dashboards: power, current, kWh, cost, daily usage, standby baseline |
| Home Assistant | Live sensors, Energy dashboard, automations and notifications |
| Docker Compose | Runs the whole server stack |

## Screenshots

### Grafana dashboard
![Grafana dashboard](docs/screenshots/01-grafana-dashboard.png)

### Home Assistant

| Sensors | Energy history |
|---|---|
| ![Sensors](docs/screenshots/02-home-assistant-sensors.png) | ![Energy history](docs/screenshots/03-home-assistant-energy-history.png) |

| Power history | Current history |
|---|---|
| ![Power history](docs/screenshots/04-home-assistant-power-history.png) | ![Current history](docs/screenshots/08-home-assistant-current-history.png) |

| Automations | Energy dashboard |
|---|---|
| ![Automations](docs/screenshots/05-automations.png) | ![Energy dashboard](docs/screenshots/09-home-assistant-energy-dashboard.png) |

### Running stack and live MQTT data

![Docker containers](docs/screenshots/06-docker-containers.png)

![Live MQTT messages](docs/screenshots/07-mqtt-live-messages.png)

> The data in these screenshots comes from `tools/simulator.py`, which publishes the same JSON format as the ESP32 firmware. Testing with real hardware and clamp calibration is the next step.

## How to read the dashboard

| Panel | Meaning |
|---|---|
| Apparent power (VA) | Live load per circuit. A jump means an appliance switched on or off (for example a fridge compressor cycling) |
| Current (A) | The same signal in amps. Power is about current x 230 V |
| Energy, last 24 h (kWh) | Units consumed per circuit |
| Cost, last 24 h (INR) | kWh x tariff (default 8 INR per kWh, editable in `infra/grafana/dashboards/home-energy.json`) |
| Daily kWh (14 days) | One bar per day and circuit |
| Standby baseline | Minimum VA per 5 minutes: the power drawn when everything should be off |

**Key terms.** Irms is the root-mean-square current in amps. Apparent power (VA) is Irms x 230 V and is not true watts, because voltage and phase are not measured. Energy (Wh / kWh) is power accumulated over time; 1 kWh is one unit on your bill.

## Repository structure

```
smart-home-energy-monitor/
├── firmware/                 ESP32 firmware (PlatformIO, Arduino framework)
│   ├── src/main.cpp          4-channel sampling, Irms, energy, MQTT, OTA, NVS calibration
│   ├── src/pzem/main.cpp     Optional true-power node (PZEM-004T over Modbus)
│   └── include/              config.h and secrets.h.example
├── infra/                    Docker Compose stack
│   ├── docker-compose.yml
│   ├── mosquitto/ telegraf/ grafana/ homeassistant/
│   └── .env.example
├── tools/simulator.py        Fake data publisher (no hardware needed)
└── docs/                     Wiring, calibration, overview and screenshots
```

## Quick start (no hardware needed)

**Requirements:** Docker Desktop, Python 3 and VS Code (with the PlatformIO extension only if you use the ESP32).

**1. Configure credentials**

```bash
cp infra/.env.example infra/.env     # Windows PowerShell: Copy-Item infra\.env.example infra\.env
```

Edit `infra/.env` and set your own passwords and token. This file is git-ignored.

**2. Start the stack**

```bash
cd infra
docker compose up -d
docker compose ps        # all 5 containers should be "Up"
cd ..
```

**3. Send simulated data**

```bash
pip install -r tools/requirements.txt
python tools/simulator.py
```

Watch the messages arrive:

```bash
docker exec -it mosquitto mosquitto_sub -v -t "home/#"
```

**4. Open the dashboards**

| Service | URL |
|---|---|
| Grafana | http://localhost:3000 (user `admin`, password from `.env`) - dashboard **Home Energy** is pre-loaded |
| Home Assistant | http://localhost:8123 |
| InfluxDB | http://localhost:8086 |

**5. Connect Home Assistant to MQTT**

After the first-time setup go to *Settings -> Devices & services -> Add integration -> MQTT* and use:

- Broker: `mosquitto`
- Port: `1883`
- Username and password: leave empty

The three Circuit 1 sensors and the four automations appear automatically. To use the Energy page, open *Energy* and add **Circuit 1 Energy** as grid consumption. Hourly statistics can take 1 to 2 hours to show up.

## Using a real ESP32

1. Build the low-voltage analog front end from [`docs/wiring.md`](docs/wiring.md).
2. Configure and flash:

```bash
cd firmware
cp include/secrets.h.example include/secrets.h     # set Wi-Fi and MQTT_HOST (your PC's LAN IP)
pio run -t upload
pio device monitor
```

3. Set `CLAMP_RATED_A` in `firmware/include/config.h` to the amps that produce 1 V on your clamp (check the datasheet).
4. Calibrate against a known resistive load (see [`docs/calibration.md`](docs/calibration.md)). In the serial monitor:

```
cal 1 4.35      # channel 1, known current in amps
show
```

Stop the simulator before the real ESP32 starts publishing, otherwise the two data sources will mix.

**Optional true power.** Environment `esp32-pzem` reads voltage, current, power and power factor from a PZEM-004T v3 over Modbus and publishes to `home/energy/main/c1`. Mains wiring of that module must be done by a qualified electrician.

## MQTT contract (v1)

| Topic | Payload |
|---|---|
| `home/energy/<node>/c<N>` | `{"Irms": 0.60, "apparent_va": 138.0, "wh_total": 200.0, "uptime_s": 3600}` |
| `home/status/<node>` | `online` or `offline` (retained, MQTT last will) |

## Home Assistant automations

| Automation | Trigger |
|---|---|
| High standby power overnight | Above 120 VA for 30 min between 00:00 and 05:00 |
| Appliance cycle finished | Below 5 VA for 3 min (for example a washing machine) |
| Energy node offline | No heartbeat from the ESP32 for 2 min |
| Peak load limit | Circuit exceeds 3000 VA |

Notifications use Home Assistant's built-in persistent notifications. Replace them with `notify.mobile_app_<your_phone>` in `infra/homeassistant/automations.yaml` for phone alerts.

## Design notes and fixes over the original guide

- MQTT wildcards must be a whole topic level, so Telegraf subscribes to `home/energy/+/+` and parses `node` and `circuit` tags from the topic.
- Non-blocking Wi-Fi and MQTT reconnect, MQTT last-will status, and OTA updates.
- Energy is integrated over real elapsed time and saved to flash every 5 minutes, so it survives reboots.
- The DC bias is removed with the window mean and calibrated ADC readings are used (`analogReadMilliVolts`).
- The power field is named `apparent_va` because without voltage and phase it is VA, not watts.

## Limitations

- Apparent power only (VA). True watts need voltage and phase measurement (PZEM or a DIN energy meter).
- Clamp-based accuracy is roughly 5 to 8 % after calibration, and about 2 % with a DIN meter.
- Mosquitto allows anonymous connections for easy lab use. For production, enable passwords and ACLs and do not expose port 1883 to the internet.
- Screenshots in this repository use simulated data.

## Safety

Use only non-invasive clamps around a single insulated conductor, or off-the-shelf meters with low-voltage communication. Never expose or touch mains conductors. Any mains wiring must be done by a qualified electrician.

## Roadmap

- [ ] Test with real ESP32 and CT clamps, publish calibration results
- [ ] Add voltage sensing for true power and power factor
- [ ] Authenticated MQTT with TLS
- [ ] Phone notifications and per-appliance cycle detection

## Tech stack

ESP32, PlatformIO, MQTT (Mosquitto), Telegraf, InfluxDB 2, Grafana, Home Assistant, Docker Compose, Python.

## License

Add a license of your choice (for example MIT) as a `LICENSE` file.
