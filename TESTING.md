# HFMidMate iPhone Test Checklist

Open `https://deepu59.github.io/HFMidMate/` in iOS Safari.

| Check | Steps | Expected result | Pass/Fail |
|---|---|---|---|
| Add to Home Screen | Tap Share, then Add to Home Screen. Reopen from the home screen. | HFMidMate opens in standalone web-app mode with the HFMidMate icon. | |
| Safe areas | Test on a notched iPhone and iPhone with a home indicator. | Header is below the notch; bottom navigation stays above the home indicator and never covers content. | |
| Page width | Open all five pages at 375px and 430px iPhone widths. | Content fits, text is readable, and there is no sideways scrolling. | |
| Light and dark mode | Set iOS to Light, then Dark, and reopen each page. | Colors change appropriately and text remains readable. | |
| Input zoom | Tap each text, number, telephone, and time input. | Safari does not zoom the page; inputs are readable. | |
| Home page | Open Home and try the five bottom-navigation items. | Every page opens and the current navigation item is highlighted. | |
| Medicine page | Review the three dose fields and schedule. | Morning, Afternoon, and Evening are clearly shown. | |
| Appointment page | Enter doctor name, hospital location, and appointment date/time. | Fields accept input and the Save appointment control remains visible. | |
| Contact page | Enter a telephone number. | Field accepts input and the Save phone control remains visible. | |
| QR pairing | Open the page address with `#token=<real pairing code>`. | Address removes the token hash, `Pill box paired` appears, and pairing survives a reload. | |
| Manual pairing | Open the Home page, expand Enter code manually, enter a pairing code, and save it. | `Pill box paired` appears and the code survives a reload. | |
| Navigation coverage | Scroll to the bottom of each page. | Final content can be read above the fixed navigation and home indicator. | |
| Keyboard | Open each input and dismiss the keyboard. | Layout is usable and no input remains hidden behind the navigation or keyboard. | |
| Blynk behavior | Test only against the intended pill-box setup. | No pairing or API calls should depend on an unconfigured real token. | |

## What is real

- The iPhone layout, pages, navigation, local styles, Apple web-app metadata, token hash parsing, localStorage persistence, and manual pairing backup.
- No real pairing token is stored in source code.

## Sample data

- Medicine: Paracetamol, 10 tablets, one per dose, 08:00/14:00/18:00.
- Appointment: Dr. Anjali Sharma, 18 January 2026, 10:30 AM.
- Report: 92% adherence and recent sample activity.
- Family contact is a placeholder and has no saved real number.

## Not connected yet

- Blynk/API calls.
- Medicine, appointment, and phone save behavior.
- Pill-box Test box, Test SMS, and Call family controls.
- Live dose status and report data.
