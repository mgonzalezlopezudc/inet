# Claim coverage

> **Kind:** measurement · **Status:** partial, 2026-12-23 · **Seal:** none · **Owns:** — · **Stands on:** [requirement/accepted-requirements.md](../requirement/accepted-requirements.md), [design/test-anatomy.md](../design/test-anatomy.md)

For each `R-*` requirement, what demonstrates it. This is the traceability that [AR-QUAL-TRACEABILITY](../rule/architecture.md#ar-qual-traceability) asks for, in one table.

It creates no new folder and no new test. It points into `tests/`, `showcases/` and `examples/`, which already hold the evidence — the gap it closes is that **nothing said which requirement each one serves**, so a requirement could quietly stop being true and no failing test would say so.

## How to read a row

| Column | Means |
| --- | --- |
| Requirement | the `R-*` identifier |
| Demonstrated by | the test, showcase or example, by path |
| Kind | which test category, or `showcase` / `example` |
| Establishes | *that it works* (a test), or *what it looks like* (a showcase or example) |

A requirement with no row is not necessarily untested — it is **unmapped**, which is a different and smaller problem. Mapping one is cheap: find the test that would fail if the requirement stopped holding, and add the row.

## The table

| Requirement | Demonstrated by | Kind | Establishes |
| --- | --- | --- | --- |
| [R-SCOPE-WIRELESS](../requirement/accepted-requirements.md#r-scope-wireless) | [Local busy ratio](../../../tests/protocol/wifi/itsg5/ItsG5LocalBusyRatio.test) | protocol | The receiver sees overlapping arrivals on a shared channel. The test compares received power with a threshold and checks the busy fraction across a report boundary. |
| [R-RUN-SCENARIO](../requirement/accepted-requirements.md#r-run-scenario) | [SOME/IP discovery](../../../tests/protocol/someip/SomeIpDiscovery.test), run 3 | protocol | This directed exchange tests scheduled node changes. It does not exercise multicast discovery. A timed shutdown withdraws a service at 30 ms. The client restarts at 100 ms and sends a new Find at 110 ms. The sole timeout by 170 ms must identify the second request and occur 50 ms after its submission. |
| [R-RUN-LIFECYCLE](../requirement/accepted-requirements.md#r-run-lifecycle) | [FlexRay restart](../../../tests/protocol/flexray/FlexRayTtdLifecycle.test) | protocol | A stopped ECU receives no host traffic during the observed outage. In run 1 both peers restart at a 46.5 ms offset. The returning ECU must observe a startup pair and deliver new data in cycle 8 of the shifted schedule. Host silence alone cannot establish electrical inactivity on the bus. This case covers a planned shutdown and restart only. |
| [R-RESULT-AUTOMATION](../requirement/accepted-requirements.md#r-result-automation) | [Vehicle platform checker](../../../examples/automotive/platform/check.py) | example | The script schedules a finite campaign and compares recorded events and vectors across layouts and loads. It does not test optimization or arbitrary study sizes. |

## Status

These four mappings cover specific automotive scenarios. The rest of the requirements remain unmapped here. [CAN conformance evidence](model/can/conformance.md) and [FlexRay timing notes](model/flexray/notes.md) describe what the protocol fixtures can establish. A passing scenario supports only the behavior in the last column.
