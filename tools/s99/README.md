# IronOS on the Sequre S99: add-ons

How to open them: on the home screen press both buttons at once, briefly or held. The heater is cut off while the add-ons are open.
In the menu: `-` next item (hold it to scroll), `+` select, both buttons back.

The screen speaks Polish in the firmware built with `lang=PL` and English in any other.

| Add-on | Buttons |
|---|---|
| Tips | `-` next, `+` select, hold `+` to change the resistance, both back |
| Calibration | `-`/`+` value of the thermometer, press both for the next point, hold both to abort |
| Counters | `-` next tip, hold `+` to reset |
| Graph | hold both while heating: graph or the ordinary screen |
| Tetris | press `-`/`+` to move, hold `+` to rotate, hold `-` to drop |
| Racing | `-` left, `+` right |
| Wolf and eggs | `-` left/right, `+` up/down |
| Arkanoid, Pong | hold `+` for up, hold `-` for down |
| Snake | `-` turn left, `+` turn right |
| Mini Doom | press to shoot, hold `-`/`+` to turn, hold both to walk, press both for a pause |
| Periodic table | `-` next, hold `-`/`+` to run forward/backward, press `+` for details (4 pages) |
| Calculator, calculation | `-` along the strip of keys, `+` select, hold `+` for `=`; the item HEX/DEC/BIN changes the base of the digits. Division and `>>` are unsigned |
| Calculator, bits | `-` next bit, `+` flips 0/1, hold `+` to clear |
| Timetable | `-` day, `+` further lessons |
| Tunes | `-` next, `+` play, any button stops |
| Presets | hold `+` on the home screen, then hold both: 280, 320, 380 °C |

The last item of the Games menu turns the music on.

In the games holding both buttons quits (Mini Doom: through the pause).

## True temperature of the 5.5 ohm tip

In an S99 tip the sensor and the heater are connected in series. On videos of a real iron the reading right after a heater pulse was 40 to 300 °C too high, depending on how the tip sat, and needed a few tenths of a second to come back. The ordinary controller saw an overheated tip, cut the power and held the tip too cold, and the number on the screen kept jumping.

The option `truetemp` heats in portions of up to 2.5 s. After each one it waits until the reading stops falling quickly (0.23 s to 1.2 s) and measures only then. From the first portions it learns how much energy this tip needs. The big number on the screen is an average of about 1 s; the controller and the heater protection get the reading without averaging. Tips below 5 ohm work as before.

When the reading after a portion was more than 30 °C too high, the graph shows that instead of the tip number, for example `+65`. If this number suddenly grows, take the tip out, wipe the contacts and push it in all the way.

## Tips

Four profiles: G1 to G4. A profile keeps the resistance of the tip (5.5 Ω, 2.5 Ω and the others from the IronOS list), the set temperature and its own calibration. The active profile and its resistance are shown on the home screen and while heating. After a reset of the settings it is G1, 5.5 Ω, 320 °C, no correction.

The profile can be changed only while the heater is off. Changing the resistance asks first and restarts the iron, so that the charger negotiates a new voltage. The firmware **does not detect a wrong resistance**, so change the tip first, then select the profile and check the resistance on the screen.

## Calibration with a tip thermometer

You need a tip thermometer (for example with a type K sensor) and a bit of solder on the sensor.

1. Insert the tip, select its profile in Tips and open Calibration.
2. The iron heats to 200, 280, 350 and 400 °C in turn. Wait until the screen says MEASURE instead of "wait".
3. Touch the sensor with the tinned tip, wait for a steady value and set it with `-` and `+`.
4. Press both buttons at once for the next point. After the fourth one the heater goes off and `+` saves the correction.

Holding both buttons, a missing tip, a heater alarm and 3 minutes without a button abort it: the heater goes off and nothing is saved. The correction can be -20 to +60 °C, and neighbouring points must not differ too much. Below 200 °C the correction shrinks to zero at 25 °C, above 400 °C it is constant.

## Graph and counters

Hold both buttons while heating to replace the ordinary screen with a graph of the last 32 seconds: the temperature as a line, the set point as dots, the power at the bottom. Hold them again to go back. A short press of both still stops heating. When button locking is on in the settings, holding both locks the buttons and there is no graph.

The counters show the heating time (including sleep) and the energy of each tip. The energy is **calculated** from the voltage, the resistance of the tip and the width of the pulses; nothing measures it. It is saved when heating ends, and every 5 minutes while heating, so unplugging the iron loses at most the last few minutes. Each save goes to a new place, so an interrupted one does not damage the previous one.

## Own tunes

On the PC page, in USB mode, paste tunes in the RTTTL format, one per line, and press "Upload to the iron":

    Scale:d=8,o=5,b=140:c,d,e,f,g,a,b,4c6

There is room for 16 tunes, 2 KB in total, about 900 notes. Octaves 3 to 7. They are at the end of the Tunes list, and an upload replaces the previous ones. "Read from the iron" turns them back into text.

## Backup and restore

On the PC page, in USB mode. "Save a backup" downloads a file with the settings, tips, counters, tunes and timetable. "Restore" checks the version and the checksum, and the iron checks every value once more before it saves anything. A file from another version needs a separate confirmation. Files saved by the older, Polish page (`S99_kopia_...json`) work as well.

The bootloader erases the settings at every firmware update, so save a backup **before** it, with the page that came with the new version.

## Heater protection

Always on, without any option. When the heater gets power and the temperature reading does not rise, the firmware switches the heater off for a moment and checks whether the reading drops. If the sensor does not react, heating ends and a warning with a sound stays until you press a button.

In a simulation a tip that had been hot before reached about 490 °C (450 °C with the option `truetemp`) before the firmware cut it off. The firmware can not help when the heater transistor itself fails short.

## Choosing the add-ons and building

Every add-on is an option of its own. Without any option the result is the plain IronOS for the S99 as on the branch `dev`, with the heater protection.

### On GitHub, without installing anything

1. Once: the tab **Actions**, the button **I understand my workflows, go ahead and enable them**.
2. Open `tools/s99/choice.txt`, press the pencil, change `yes` or `no` (and the language, `EN` or `PL`) and press **Commit changes**.
3. In **Actions** open the newest "S99: build the .hex file". After a few minutes **Artifacts** at the bottom of the page holds `S99_IronOS` with the .hex file and the PC page.

GitHub shows the form with tick boxes (**Run workflow**) only when `.github/workflows/s99.yml` is on the default branch.

### On a computer (Linux or WSL)

    sudo apt install make git gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib python3-bdflib
    python3 tools/s99/choose.py

The menu shows the size of each add-on and the free space, keeps the choice in `choice.txt` and writes a file with the date in its name to `source/Hexfile/`. If the choice does not fit, there is an error and no .hex file.

### Just make

    cd source && make clean && make -j4 model=S99 lang=EN addons=snake,tetris,truetemp firmware-EN

`addons=all` turns on everything. Names: `truetemp calibration profiles graph counters holdentry tetris racing wolf arkanoid pong snake doom calculator dice cheatsheet elements tunes owntunes presets memview usb backup timetable rtc`. The clock turns on the timetable; timetable, backup and own tunes turn on USB. Own tunes also turn on Tunes. Run `make clean` after changing the list. Only `choose.py` turns the `.bin` into a file for the bootloader: the ordinary .hex from `make` does not have the layout that the Sequre bootloader wants.

## Flash memory

| Address | What |
|---|---|
| 08000000 | Sequre bootloader, do not touch |
| 08004C00 | program, up to 99 KB |
| 0801D800 | own tunes, 2 pages |
| 0801E000 | counters, 2 pages |
| 0801E800 | tips: resistance, temperature, calibration |
| 0801EC00 | timetable, 2 pages |
| 0801F400 | IronOS logo |
| 0801F800 | IronOS settings |
| 0801FC00 | settings and calibration of the Sequre firmware, do not touch |

This is the layout with add-ons. The plain IronOS keeps the logo and the settings where `dev` has them: 08013800 and 08013C00.

At every upload of a .hex file the bootloader erases everything from 08004C00 on, so also the settings, tips, counters, tunes and timetable.

## DS3231 clock (optional)

On the display bus: SCL = PB6, SDA = PB7, 3.3 V, address 0x68, on boards H1.4 and H1.5. Used addresses: the display 0x3C, and on H1.4 also the FS2711 0x2D.
On H1.5 the FS2711 is on PB11/PB10. The S99 has no I2C accelerometer, only a vibration sensor on PA3. A foreign chip at 0x68 (such as the MPU6050 or DS1307) is rejected.

## PC page

`tools/s99/pc/build_page.py` puts one HTML file together (for Chrome or Edge, it uses Web Serial). The addresses of the variables come from the ELF file, so `choose.py` builds the page together with the firmware and it fits only that one. The page has English and Polish; it starts with the language of the firmware.

## Authors

IronOS: Ralim and contributors, GPLv3. Periodic table: idea and data from Periodic Table 1.40 (NokiX), (c) 2005-2006 druidbartek, (c) 2010 NuukiaWorld, GPLv3. Tunes: Beethoven, Chopin, Bach, Grieg, Offenbach, Tárrega and Fučík, works in the public domain, transcribed by ourselves.
