# U12 — Underwater optical wireless communications: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Introduce opt-in line-of-sight optical packet links for civilian short-range underwater data collection, with explicit model geometry, energy and validity.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned), [doc/project/evidence/model/acoustic/link-budget.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/link-budget.md), [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md).

## What will change

Core: one direct line-of-sight optical medium, explicit wavelength, absorption+scattering extinction, emitter beam, receiver aperture and field-of-view, local orientation, isolated single-sender power-only threshold packet reception; actual packet airtime and optional separate electrical energy. Optional source-qualified PER and hybrid interface example. No multiple-scattering radiative transfer, water surface refraction, laser hardware control or guessed standards profile.

## Example

At 10 m, with 1 W emission, 60° half-angle, .01 m² aperture and extinction .1/m, aligned radiant power is 11.71 µW and a 60° receiver tilt halves it. The model uses the sine half-angle formula for solid angle and compares squared chord distances for beam and field-of-view membership. The tests include rays on both sides of a one-nanoradian cone. Near-field or unsupported aperture geometry gives unavailable link, not simulation abort. The comparison counts unique payload bytes at first receipt over the whole survey and separately during the same scheduled contact windows for both bearers. Core uses a power-only threshold in isolated single-sender experiments, no interference/collision claim.

```mermaid
flowchart LR
  A[Optical source] --> B{Inside emission cone?}
  B -->|Yes| C{Inside receiver field of view?}
  C -->|Yes| D[Extinction and aperture projection]
  B -->|No| E[Zero direct-path gain]
  C -->|No| E
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U12-C0 | plan: qualify optical geometry and INET composition | none |
| U12-C1 | optical: add bounded direct-path power model | C0 geometry approval |
| U12-C2a | optical: compose directional packet radio medium | C1 and approved C0 composition |
| U12-C2 | optical: compose packet radio and optical network interface | C2a |
| U12-C3 | optical: demonstrate directional mobile data transfer | C2 |
| U12-C4 | optical: compare optical and acoustic sensor transfer | C3; U4 |

Overlapping compatible nonzero-power arrivals are explicitly unsupported and not delivered; this is not an interference model.

## What a successful result looks like

A real packet arrives over a distinct optical medium only under supported wavelength, alignment and power conditions. The independent geometry oracle and optical-only UDP results match. A dedicated UDP interface case checks delivery, frame size and MTU. A separate Power-enabled configuration supplies electrical energy evidence.

**Dependencies:** Independent PHY; U5 orientation/coordinate reuse; U4 for hybrid showcase.

**Important limits:** Single-sender optical radiant-power threshold; no interference, empirical error rates, IEEE 802.15.7 compliance or hardware control.

**Technical references:** Use source-qualified underwater optical communication literature and device data at C0 (Beer–Lambert extinction and a selected geometrical emission model); [IEEE 802.15.7](https://standards.ieee.org/standard/802_15_7-2018.html) is an optical wireless standard, not assumed underwater compatibility. No standard-compliant PHY/MAC claim for a generic optical packet link. Verify optical wavelength, extinction coefficient and receiver parameter provenance. Use passive simulation only.

[Detailed implementation plan for agents](../pending/u12-underwater-optical-phy.md). This is a proposed plan, not a report of new implementation or completed experiments.
