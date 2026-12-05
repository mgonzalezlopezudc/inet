# HCF data admission

The optional HCF admission interface lets a policy control initiated data
exchanges while EDCA remains responsible for channel contention and HCF
remains responsible for exchange preparation. The scripted policy in
[HcfDataAdmission.test](HcfDataAdmission.test) exercises this interface on
ordinary 10 MHz OCB interfaces. It supplies explicit admission decisions,
without relying on an ITS-G5 congestion policy.

```mermaid
sequenceDiagram
    participant P as Scripted policy
    participant S as Sender HCF and EDCA
    participant R as Receiver
    Note over P: Initially unavailable
    Note over S: DATA queued at 1 ms
    P->>S: Available at 10 ms, eligible at 50 ms
    Note over S: Grant is deferred without sending DATA
    P->>S: Unavailable at 20 ms
    P->>S: Available at 30 ms, eligible at 40 ms
    Note over S: Fresh contention grant at or after 40 ms
    S->>R: DATA with retry bit clear
    R->>S: ACK
```

In run 0, the receiver also verifies the IPv4 payload, source, destination and
user priority. The DATA must start at or after 40 ms, with no preceding DATA
while the policy is unavailable or defers it. Run 1 immediately rejects a
long frame by its predicted airtime. The sender drops the rejected frame,
then admits a shorter unicast frame and receives its ACK. The receiver checks
the second payload. Both runs use seed set 0 and a 100 ms simulation limit.

The parent before the HCF admission hook has no `IDataTransmissionAdmission`
interface or `dataAdmissionModule` configuration, so this fixture cannot be
compiled and configured there. On the hook-enabled tree, it checks the
production HCF policy calls, resulting MAC transmission and peer delivery.
The fixture does not establish a congestion algorithm, radio sensitivity or
statistical performance claim.
