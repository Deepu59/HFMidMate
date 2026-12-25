# HFMidMate

A smart medicine pill-box web app for iPhone.

## Open the app

[Open HFMidMate](https://deepu59.github.io/HFMidMate/)

![HFMidMate QR code](hfmidmate-qr.png)

## Hardware

See the [HFMidMate circuit diagram](hardware/README.md#circuit-diagram).

## iPhone QR pairing

Open this link format after adding a pairing code:

```text
https://deepu59.github.io/HFMidMate/index.html#token=PAIRING_CODE
```

Replace `PAIRING_CODE` with the code supplied by the pill box. Do not place a real token in this repository.

For a physical iPhone test, follow [TESTING.md](TESTING.md).

## Actions completed on 2026-12-24

- Created a five-page iPhone interface: Home, Medicines, Appointments, Contact, and Report.
- Redesigned the app for elderly users with large text and controls.
- Added light and dark mode support.
- Added morning, afternoon, and evening dose schedules.
- Added QR and manual pairing support using `localStorage`.
- Added iPhone safe-area, Apple Web App, and Add to Home Screen metadata.
- Added a 180px Apple touch icon and a PNG QR code for the GitHub Pages app.
- Added the physical iPhone testing checklist.
- Verified all pages and assets through Live Server and GitHub Pages.
- Removed the SVG touch icon and SVG-only Home Screen references.
- Confirmed no real Blynk token was found in the code or Git history.

## Current status

- **Real:** iPhone layout, five pages, navigation, QR fragment handling, local storage, and manual pairing backup.
- **Sample data:** medicine details, appointment details, adherence report, and family contact.
- **Not connected yet:** Blynk/API calls, live pill-box controls, SMS, calls, and save endpoints.
