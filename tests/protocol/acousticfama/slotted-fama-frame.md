# Acoustic Slotted FAMA frame reference

The optional research frame has a 22-byte header followed by the DATA
service payload, when present, and a four-byte CRC-32/ISO-HDLC. Integer
fields use network byte order. There is no padding.

| Offset | Bytes | Field |
|---|---:|---|
| 0 | 1 | Version 1 |
| 1 | 1 | Type. RTS 1, CTS 2, DATA 3, ACK 4 |
| 2 | 6 | Source MAC address |
| 8 | 6 | Destination MAC address |
| 14 | 4 | Exchange sequence |
| 18 | 2 | Payload length |
| 20 | 2 | Registered service EtherType for DATA |
| 22 | Payload length | DATA service payload |
| 22 plus payload length | 4 | FCS over header and payload |

Both addresses must be nonzero unicast and distinct. Control frames use
zero payload length and EtherType. DATA must carry exactly its declared
number of bytes. The parent PHY header lies outside the MAC frame.

The RTS vector with exchange sequence 1 is
`01010200000000010200000000020000000100000000a1163e41`.
The DATA vector uses sequence `0x12345678`, IPv4 EtherType `0x0800`
and payload `dead`. Its complete frame is
`01030200000000010200000000021234567800020800dead36dbe016`.

The [unit test](../../unit/AcousticFamaFrame_1.test) verifies these bytes
through registered serializers and checks both CRC mutations and malformed
fields with a recomputed CRC. The [PHY test](../../module/AcousticFamaPhyFraming_1.test)
checks actual transmission timing and the arrival tags delivered by the
radio. The [qualification report](../../../doc/project/evidence/model/acoustic/slotted-fama-design.md)
records the model configuration and exchange work.
