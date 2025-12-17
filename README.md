# Zigbee Mailbox Contact Sensor

A battery-friendly Zigbee contact sensor for XIAO ESP32-C6 that reports open/close state to Home Assistant (via ZHA or Zigbee2MQTT).

## Hardware Required

- Seeed Studio XIAO ESP32-C6
- Reed switch (normally open)
- Magnet (attached to mailbox door)
- Battery (the XIAO can run from LiPo via its battery connector)

## Wiring

| Component    | XIAO Pin |
|--------------|----------|
| Reed Switch  | GPIO2 + GND |
| Boot Button  | GPIO9 (built-in, used for factory reset) |

The reed switch should be wired between GPIO2 and GND. The internal pullup is enabled, so when the magnet is present (door closed), the switch closes and pulls the pin LOW.

## Building and Flashing

### Prerequisites

1. Install [VS Code](https://code.visualstudio.com/)
2. Install [PlatformIO extension](https://platformio.org/install/ide?install=vscode)
3. Clone or copy this project

### First Time Setup

```bash
# Erase flash completely (important for Zigbee partition setup)
pio run --target erase

# Build and upload
pio run --target upload

# Monitor serial output
pio device monitor
```

### Subsequent Updates

```bash
pio run --target upload
```

## Pairing with Home Assistant

### Using ZHA (Zigbee Home Automation)

1. Go to Settings → Devices & Services → Zigbee Home Automation
2. Click "Add Device"
3. Power on your XIAO (or factory reset if already paired elsewhere)
4. The device should appear as a contact sensor

### Using Zigbee2MQTT

1. Enable pairing mode in Zigbee2MQTT
2. Power on your XIAO
3. The device should appear and be auto-discovered

## Factory Reset

Hold the BOOT button (GPIO9) for more than 3 seconds. The device will reset its Zigbee configuration and reboot, ready to join a new network.

## LED Indicators

- **Blinking during startup**: Connecting to Zigbee network
- **Brief flash**: State change detected (open/close)
- **Solid while holding button**: Factory reset in progress

## Customization

Edit `src/main.cpp` to change:

- `SENSOR_PIN` - Change the GPIO for the reed switch
- `MANUFACTURER_NAME` and `MODEL_NAME` - Device identification
- Logic inversion if using normally-closed reed switch

## Troubleshooting

### "Failed to find zb_storage partition"

This means the partition table wasn't flashed correctly. Run:
```bash
pio run --target erase
pio run --target upload
```

### Device not appearing in coordinator

1. Check that your coordinator is in pairing mode
2. Try factory reset (hold BOOT 3+ seconds)
3. Make sure the device is within Zigbee range

### Weak signal / dropouts

The ESP32-C6's Zigbee radio is not the strongest. Consider adding a Zigbee router (any mains-powered Zigbee device like a smart plug) between the mailbox and your coordinator.

## Power Consumption

For maximum battery life, you'll want to add deep sleep. The current code doesn't implement deep sleep yet - it's designed to verify everything works first. 

A future enhancement would wake on GPIO interrupt (mailbox opened), report the state, then go back to sleep. This could achieve months of battery life on a single charge.

## License

MIT - do whatever you want with it.
