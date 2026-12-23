# Deterministic encoded-bit corruption (C5)

`FlexRayFaultLink` supports `<corrupt-next-frame module="..." ingressPort="0|1" bitIndex=">=0"/>` to invert one bit directly in `FlexRayWireSignal::bits` without setting `cPacket::bitError` or altering the encapsulated `Packet`. Only enabled, non-update, frame-carrying signals arriving on the armed port consume the one-shot fault and emit `frameCorrupted`.

| Case | Outcome |
|---|---|
| Bit `12` (first BSS bit) | The receiver sees exactly this bit inverted relative to the control; PHY rejects the corrupted encoding with `"coding"` and delivers nothing |
| Bit `64` (first payload bit) | The receiver sees exactly this bit inverted relative to the control; PHY decodes the frame bytes cleanly; controller rejects `"frame CRC"` |
| Control & A-only corruption | Unarmed control and healthy B channel deliver payloads undisturbed |
| Armed while disabled (`40 µs .. 2 ms`) | Omitted cycle `0` frame preserves the armed fault until cycle `1` consumes it once (`5.049 ms`), and cycle `2` succeeds |

- Protocol test: [FlexRayDigitalBitCorruption.test](FlexRayDigitalBitCorruption.test)
- Module test: [FlexRayFaultLinkConfiguration_1.test](../../module/FlexRayFaultLinkConfiguration_1.test)
