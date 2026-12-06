# Dynamic host removal during Wi-Fi reception

A scripted SUMO session introduces `lead` and `follow` at 100 ms.
The production node manager creates two `SumoBroadcastHost` modules.
They use a real IEEE 802.11 scalar radio medium and UDP applications. At
creation, the probe checks the hosts' IPv4 addresses and the antenna positions
supplied by the first traffic sample. [SumoDynamicHost.test](SumoDynamicHost.test)

```mermaid
sequenceDiagram
    participant M as SUMO node manager
    participant L as lead · 10.0.0.2
    participant F as follow · 10.0.0.1
    M->>L: 100 ms — create at (20, 10, 0) m
    M->>F: 100 ms — create at (10, 10, 0) m
    L->>F: 199.95 ms — send UDP broadcast over Wi-Fi
    Note over L,F: Reception has started when the 200 ms tick runs
    alt Both hosts stay or lead arrives
        Note over F: Reception ends after 200 ms and UDP receives once
    else follow arrives
        M->>F: 200 ms — remove receiver
        Note over F: No reception-end signal or UDP delivery
    end
```

The three runs use the same packet, `sumo-broadcast-0`, and vary only the
arrival at 200 ms.

| Arrival at 200 ms | Expected observation |
| --- | --- |
| None | The receiver finishes reception and delivers one UDP packet. |
| `lead` | The sender's module and mobility binding are gone, and the surviving receiver still finishes reception and delivers one UDP packet. |
| `follow` | The receiver's module and mobility binding are gone. There is no reception-end signal or UDP delivery for the packet. |

When reception completes, the probe checks that the received packet's channel
indication still reports 2417 MHz, including on the copied indication after
the hosts have been removed. At 300 ms every remaining host is removed. A
third vehicle that departs and arrives at 100 ms without an active sample
never gets a host. [Run commands](README.md#running-the-checks)
