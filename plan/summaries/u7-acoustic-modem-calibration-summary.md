# U7 — Acoustic modem profiles and calibration: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Enable reproducible, provenance-backed packet-level modelling of civilian oceanographic modems, with a precise boundary between documented device parameters, synthetic PER and empirically calibrated PER.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.h), [src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h), [doc/project/evidence/model/acoustic/per-receiver.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/per-receiver.md).

## What will change

Core: offline descriptor of one publicly documented modem mode, exact aggregate packet timing and service-unit size. Runtime timing, synthetic electrical accounting and empirical PER are independent optional milestones. Optional: multiple modes, packet-length table axes, explicit turnaround and sleep/detect state. No guessed proprietary frame coding, waveform simulator, vendor endorsement or extrapolation of BER into PER without a justified error model.

## Example

The first deliverable is an offline documented FSK Rate 0 timing descriptor: 32 service bytes, 4 kHz band, 3.9 s packet duration without CI. Actual radio timing is a separate qualified extension; synthetic state energy (32.61 J over the specified 10 s fixture) is not measured WHOI energy. The calibration checker verifies both the SNIR coordinates and the error probabilities against the training records. Empirical reception remains gated on matched attempt data.

```mermaid
flowchart LR
  A[Documented mode] --> B[Exact length and airtime]
  B --> C[Eligible reception]
  C --> D{Matched PER data?}
  D -->|No| E[Label threshold or synthetic]
  D -->|Yes| F[Qualified probability]
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U7-C0 | plan: qualify one acoustic modem mode | none |
| U7-C1 | acoustic: add documented modem timing descriptor | C0 timing-source qualification only |
| U7-C1a | acoustic: qualify and expose fixed modem service duration | C1 and approved production timing probe |
| U7-C1b | power: verify synthetic modem state energy accounting | C0 energy-consumer probe; independent of C1a and empirical power |
| U7-C2 | acoustic: bind calibrated error table to exact modem mode | C0 calibration approval and C1, plus either accepted C1a or independently qualified production timing matching the mode exactly |
| U7-C3 | acoustic: model documented modem switching and sleep timing | C0 switching approval; C1 |
| U7-C4 | acoustic: publish modem calibration comparison | C1; C2/C3 only if completed |

Core is the offline timing descriptor. Optional calibration checks failures per eligible whole-frame completion against the actual PER table. Undetected or canceled receptions stay outside that denominator. The timing descriptor and calibration manifest reject duplicate keys. Calibration must also match the existing stationary-AWGN domain and the profile's receive statistic. Hardware energy still requires separate measurements.

## What a successful result looks like

An offline descriptor reproduces sourced timing; optional radio timing and electrical energy have separate acceptance criteria; empirical label appears only for matching, independently evaluated data. Incorrect profile/length never yields an accepted trial. A simulation inspection cannot affect random outcome. Existing acoustic/JANUS tests stay green.

**Dependencies:** U2 core; empirical U2-C4b gate remains. Independent of U8–U16.

**Important limits:** Documented timing, synthetic energy and empirical calibration are independent claims; no measured power or PER is assumed.

**Technical references:** [WHOI Micromodem documentation](https://acomms.whoi.edu/micro-modem/) (candidate device documentation, not PER evidence); [WHOI Micromodem-2 paper](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/08/Micromodem2_2010.pdf) (identify hardware/firmware and mode). For JANUS use the existing U1 edition gate, not inferred commercial compatibility. U2 defines the reference-domain power convention. No universal acoustic modem packet standard is assumed.

[Detailed implementation plan for agents](../pending/u7-acoustic-modem-calibration.md). This is a proposed plan, not a report of new implementation or completed experiments.
