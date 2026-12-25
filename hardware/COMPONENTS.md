# HFMidMate Components

| Component | Quantity | Use in HFMidMate |
|---|---:|---|
| ESP32 Dev Module | 1 | Main controller: Wi-Fi/Blynk connection, medicine schedule, button input, display output, DFPlayer control, and SIM800L communication |
| 0.96-inch OLED display | 1 | Shows connection status, current medicine, next dose, and alarm information |
| RTC module | 1 | Keeps accurate medicine time when power or Wi-Fi is unavailable |
| SIM800L GSM module | 1 | Sends SMS alerts and makes or supports family emergency calls |
| Capacitor | 1 or more | Filters and stabilizes supply voltage; especially important for the SIM800L during transmission bursts |
| Push button | 1 or more | Confirms a dose, stops an alarm, tests the box, or triggers emergency actions |
| Breadboard | 1 | Temporary prototype wiring for assembly and testing |
| DFPlayer Mini | 1 | Plays stored voice or alarm audio from an SD card |
| Speaker | 1 | Outputs the DFPlayer Mini alarm or reminder sound |
| Buck converter (high voltage to low voltage) | 1 | Steps battery or supply voltage down to safe ESP32 and module operating levels |
| 3.7 V lithium battery | 1 | Supplies portable backup or main power |
| Lithium battery holder | 1 | Holds and connects the 3.7 V battery |

## Power and wiring notes

- The SIM800L needs sufficient current during GSM transmission and should use a correctly rated power supply, capacitor, and common ground.
- Check every module's supported voltage before wiring. Do not feed the ESP32, OLED, RTC, or DFPlayer a voltage outside their rated input.
- The buck converter, ESP32, RTC, OLED, DFPlayer Mini, and SIM800L must share a common ground.
- A 3.7 V lithium battery requires a safe charging and protection circuit; do not charge or discharge it outside its specifications.
- Keep SIM800L antenna placement and speaker wiring clear of the ESP32 and OLED where possible to reduce noise.
