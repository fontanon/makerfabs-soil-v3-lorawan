# Makerfabs Soil Moisture Sensor V3: LoRaWAN and Home Assistant

An experimental LoRaWAN Class A firmware for the Makerfabs LoRa Soil Moisture Sensor V3, tested on a commercial PCB marked V1.2 with an ATmega328P and an 868 MHz SX127x radio. It sends soil moisture, air temperature, air humidity and supply voltage to The Things Stack using OTAA. A JavaScript uplink decoder and Home Assistant setup notes are included.

![Makerfabs V3 sensor showing the electronics, probe and battery holder](docs/images/makerfabs-v3.jpg)

*Makerfabs V3 sensor and battery holder. Image: [Makerfabs V3 repository](https://github.com/Makerfabs/Lora-Soil-Moisture-Sensor/tree/master/V3).*

> **Before publishing:** the supplied `I2C_AHT10` files were copied from Tamadite's forum post and closely resemble SparkFun's AHT20 library. The forum copy does not identify a license. Confirm redistribution rights and preserve all required attribution and license notices before making this repository public. Do not assume that this entire repository is MIT-licensed.

## License

Original project contributions are offered under the [MIT License](LICENSE),
subject to any applicable third-party rights. This license does not grant
rights to third-party material. The redistribution terms for
`src/I2C_AHT10.cpp`, `src/I2C_AHT10.h`, and the Makerfabs images in
`docs/images/` have not been established. Dependencies retain their own
licenses. Resolve these rights before publishing the repository, including its
Git history.

## Hardware and limitations

- ATmega328P, 8 MHz, 3.3 V; Arduino Pro Mini compatible bootloader, STK500 v1 at 57600 baud on the tested board.
- EU868 SX1276/RFM95-compatible radio, AHT10, capacitive soil probe; D5 powers the environmental sensor.
- Two AAA cells or a suitable regulated supply. Confirm the adapter voltage, polarity and power arrangement before connection; do not assume two power sources can be connected in parallel safely.
- Radio pin mapping: NSS D10, reset D4, DIO0 D2, DIO1 D6, DIO2 D7. Soil oscillator D9, soil ADC A2; I²C SDA A4, SCL A5. The PCB V1.2 schematic connects the DIO lines through R16–R18.
- The firmware uses AVR **idle**, not deep power-down, between LMIC jobs. Timer0 remains active. Battery current and lifetime have not been measured. Low-Power 1.81 is pinned for the reference setup but is not used by the current firmware.
- After a transmission completes, the next reading is scheduled 1,200 seconds later; the actual interval between uplinks is slightly longer and may be extended by duty-cycle restrictions. Repeated resets trigger new joins and should not be used for routine polling.
- The tested build uses 28,394 of 30,720 bytes of flash and 1,686 of 2,048 bytes of static RAM. The remaining RAM must accommodate the stack; hardware runtime stress testing remains necessary.
- This implementation targets LoRaWAN 1.0.2; persistent session and DevNonce management across resets are not implemented. Review network policy and avoid frequent resets or joins. It is not a LoRaWAN 1.0.4/1.1 implementation.

## Requirements

PlatformIO Core or IDE, an AVRDUDE installation, a 3.3 V USB-to-UART adapter compatible with the board's J1 header, a suitable antenna, and a reachable LoRaWAN gateway. The tested host used PlatformIO Core 6.2.0 and AVRDUDE 7.1. Confirm the actual port (`/dev/ttyUSB0` below is only an example) and board pinout before connecting.

![Makerfabs V3 sensor connected to a USB-to-serial adapter](docs/images/usb-adapter.jpg)

*Example programming connection. Image: [Makerfabs V3 wiki](https://wiki.makerfabs.com/Lora_Soil_Moisture_Sensor_V3.html). Verify the adapter orientation, pinout and 3.3 V setting for your own hardware.*

Dependencies are fixed in `platformio.ini`: Atmel AVR platform 5.1.0, Arduino AVR framework 5.2.0, AVR toolchain 1.70300.191015 (GCC 7.3.0), MCCI LMIC 4.0.0 at commit `48f04f1413a7f10bf52d979fe01c4d00911100d8`, and Low-Power 1.81.0. A build from tracked files and an empty PlatformIO package directory succeeded on Linux with PlatformIO Core 6.2.0 and example credentials. PlatformIO Core is installed separately and is not pinned by this project; this check does not establish byte-for-byte identical builds on other systems.

## Back up the original firmware first

The following commands **read** from the board and create local files. Choose a new, private backup directory and never overwrite an existing backup. Bootloader access and memory visibility differ across boards; a successful read does not prove that fuses, lock bits or a bootloader can be restored via serial. Preserve ISP access if full recovery is important.

```bash
mkdir backup
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -n
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -n -U flash:r:backup/original-flash.hex:i
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -n -U flash:r:backup/original-flash.bin:r
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -n -U eeprom:r:backup/original-eeprom.hex:i
wc -c backup/original-flash.bin
sha256sum backup/original-flash.hex backup/original-flash.bin backup/original-eeprom.hex
```

Confirm device signature `0x1e950f`, check command exit status and compare a second read if reliable backup is essential. The binary size on the tested ATmega328P was 32,768 bytes; size alone does not establish that all protected regions were readable. Fuses and lock bits are not preserved by these commands. `backup/` is Git-ignored and can contain private identifiers or credentials: keep it private and do not share it.

For serial restoration, inspect the backup and bootloader compatibility first, then use an appropriate AVRDUDE flash write command. Serial bootloaders commonly cannot restore their own protected bootloader area or configure fuses; an ISP programmer and a verified recovery plan may be required. Restoring EEPROM is a separate operation and can overwrite device data.

## Register with The Things Stack

1. Create an application and register an end device manually. Choose **OTAA**, Class A, **LoRaWAN MAC 1.0.2**, **PHY 1.0.2 revision B**, and **Europe 863–870 MHz (SF9 for RX2)**. Select settings appropriate to the actual regional radio and local regulations; this build is EU868 only.
2. Obtain a unique DevEUI, the JoinEUI and an AppKey from the registration. Use exactly the values configured in the network server. A zero JoinEUI is valid only when it matches the registration.
3. Keep the AppKey private. Do not commit credentials, publish compiled images, paste verbose build commands or upload original dumps. A compiled image contains the AppKey. Rotate any AppKey that has been exposed.
4. At the device's **Payload formatters → Uplink**, select a custom JavaScript formatter and paste `ttn/decoder.js`. Save it and inspect Live data after an uplink.

LMIC begins with regional default join receive parameters; it reads post-join RX2 data rate from the Join-Accept. An OTAA JOIN and decoded uplink were observed on one EU868 device, but TTN configuration, gateway coverage and reception timing still need testing on each installation.

## Configure and build

```bash
cp .env.template .env
chmod 600 .env
# Edit .env privately: use hexadecimal DevEUI, JoinEUI and AppKey from TTN.
pio run
```

Use 16 hexadecimal digits for each EUI and 32 for the AppKey, without spaces or quotes. Enter EUIs in the order shown in TTN; `scripts/secrets.py` reverses each EUI for LMIC and retains the AppKey byte order. The sample AppKey is deliberately invalid, so a build fails until configured. Do not run a verbose build in public or attach full build logs: compiler options may expose credentials. `.env`, `.pio/` and `backup/` are excluded from Git.

The defaults `air = 865`, `water = 636` and `bandgap_mv = 1100` in `src/main.cpp` were measured or assumed for one individual board. They are starting points, not universal sensor calibration values. Recompile after changing them.

Run the decoder checks with `node tests/decoder.test.js`.

## Flash and monitor

After confirming the backup and build, connect the adapter to J1 at 3.3 V. Verify port and signature, then upload and let AVRDUDE perform its verification:

```bash
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -n
avrdude -p m328p -c arduino -P /dev/ttyUSB0 -b 57600 -U flash:w:.pio/build/makerfabs_v3/firmware.hex:i
pio device monitor -p /dev/ttyUSB0 -b 9600
```

The bootloader write erases and replaces the application flash. Do not interrupt a write. If serial auto-reset fails, check adapter seating, power, orientation, 3.3 V and the bootloader baud rate; manual reset timing may be necessary. A successful flash verification does not prove a successful JOIN or sensor accuracy. Serial output contains LMIC event numbers; `JOINED` indicates a successful join. Check TTN Live data for a decoded uplink.

## Payload

The unconfirmed FPort 1 uplink contains nine bytes, little-endian for multibyte values:

| Bytes | Field | Encoding |
| --- | --- | --- |
| 0 | `soil_moisture` | uint8, relative percent 0–100 |
| 1–2 | `soil_adc` | uint16, raw ADC count |
| 3–4 | `temperature` | int16, hundredths of °C; `0x8000` means unavailable |
| 5–6 | `humidity` | uint16, hundredths of % relative humidity; `0xffff` means unavailable |
| 7–8 | `battery_voltage` | uint16, millivolts; decoder returns volts |

For example `10 3b 03 73 05 95 23 a4 0c` decodes to 16%, ADC 827, 13.95 °C, 91.09% RH and 3.236 V. The voltage is the MCU supply estimated from the internal bandgap. With a USB adapter or a regulator it is **not necessarily the cell voltage**; the bandgap varies between chips and needs calibration against a multimeter. AHT10 measures ambient air, not soil temperature.

## Calibrate the soil probe

![Makerfabs diagram of the V3 capacitive soil sensing circuit](docs/images/soil-sensing-circuit.jpg)

*The V3 MCU generates the probe waveform and reads the filtered signal through the ADC. Image: [Makerfabs V3 wiki](https://wiki.makerfabs.com/Lora_Soil_Moisture_Sensor_V3.html#41-circuit).*

1. With the intended power supply, place the clean, fully dry probe in air without touching its sensing area; record `soil_adc` from the serial log or TTN.
2. Immerse only the area marked for soil in water, keeping electronics, connectors and antenna dry. Wait for a stable reading and record `soil_adc` again.
3. Set `air` and `water` in `src/main.cpp`, ensure `air > water`, rebuild and flash. The example board measured 865 in air and 636 in water on batteries; these values are not portable calibration constants.
4. Test again in both conditions. This is a relative scale, not volumetric water content. Establish practical thresholds in the actual substrate and observe dry-to-wet behavior before automating irrigation.

## Home Assistant

The TTN `decoded_payload` supplies numeric fields. The [Home Assistant The Things Network integration](https://www.home-assistant.io/integrations/thethingsnetwork/) can create entities from decoded fields when configured with its required storage integration; other integrations may require explicit mappings. Configure units °C, % RH, % soil moisture and V for the respective values; ADC is unitless. Exact entity IDs depend on the integration and installation. Avoid assuming that a linear voltage-to-percent conversion accurately represents battery state, especially with a regulator. Test unavailable states and stale data before using any irrigation automation.

## Future work

- Evaluate deep sleep between transmissions, preserving LMIC timing and radio receive windows, and measure current and battery life on actual hardware before claiming an improvement.
- Investigate measurement of the actual battery voltage when powered through a regulator. The existing `battery_voltage` field reports the MCU supply and is not necessarily the cell voltage; calibrate the bandgap reference against a multimeter.
- Verify reliability across long-running operation, power interruptions, rejoin attempts, and sensor failures. Confirm that reconnects and repeated joins remain compatible with the selected LoRaWAN version and network policies.
- Test reproducibility on other operating systems and verify whether builds with identical inputs are byte-for-byte identical.

## References and attribution

- [Makerfabs V3 product and wiki](https://wiki.makerfabs.com/Lora_Soil_Moisture_Sensor_V3.html); [manufacturer repository and V3 firmware](https://github.com/Makerfabs/Lora-Soil-Moisture-Sensor/tree/master/V3).
- [PCB V1.2 schematic (Eagle)](https://github.com/Makerfabs/Lora-Soil-Moisture-Sensor/blob/master/V3/hardware/Lora%20Soil%20Moisture%20Sensor%20v1.2.sch) and [schematic PDF](https://github.com/Makerfabs/Lora-Soil-Moisture-Sensor/blob/master/V3/hardware/Lora%20Soil%20Moisture%20Sensor%20v1.2.PDF).
- [Tamadite's V3 LoRaWAN reference and AHT10 code](https://community.home-assistant.io/t/makerfabs-soil-moisture-sensor-v3-lorawan-ttn-v3-and-ha-integration/446021), including its second code post. The project is adapted from that work, not the original factory flash.
- [SparkFun AHT20 library](https://github.com/sparkfun/SparkFun_Qwiic_Humidity_AHT20_Arduino_Library): the forum AHT10 code closely resembles it; original source credits Priyanka Makin and SparkFun Electronics. Its redistribution terms and the forum author's modifications require verification before publication.
- [MCCI Arduino LMIC](https://github.com/mcci-catena/arduino-lmic/tree/v4.0.0), [Rocket Scream Low-Power](https://github.com/rocketscream/Low-Power), and [The Things Stack device registration](https://www.thethingsindustries.com/docs/hardware/devices/adding-devices/).
- [ATmega328P product documentation](https://www.microchip.com/en-us/product/ATmega328P), [Semtech SX1276 documentation](https://www.semtech.com/products/wireless-rf/lora-connect/sx1276), and [AHT10 manufacturer documentation](http://www.aosong.com/en/products-21.html). Verify the radio fitted to your board before selecting a datasheet.

This is experimental software; test on your own hardware and network before relying on its measurements or controlling irrigation.
