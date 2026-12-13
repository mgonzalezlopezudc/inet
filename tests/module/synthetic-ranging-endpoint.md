# Synthetic acoustic ranging endpoint

The fixture instantiates two production endpoints with directly connected
whole-frame radios and independent clocks. The radios are 30 m apart in
a static laboratory channel with propagation speed 1,500 m/s. Inject a
trigger at 100 ms. Each 22-byte laboratory record plus the 96-bit generic
PHY header takes 272 ms at 1,000 bit/s. The observer checks actual
transmit and receive times, the complete 22-byte image, endpoint
identities and sequence, encoded responder turnaround, and the typed
observation group. The expected one-way propagation interval is 20 ms.

```mermaid
sequenceDiagram
    participant A as Initiator
    participant B as Responder
    A->>B: Request 1 departs at 100 ms
    Note over A: Request TX ends at 372 ms
    Note over B: Request RX ends at 392 ms
    B->>A: Reply 1 departs at 452 ms after 60 ms turnaround
    Note over A: Reply RX starts at 472 ms and completes at 744 ms
    Note over A: Report 30 m stamped at the request TX end
```

| Case | Stimulus and oracle |
|---|---|
| 0 | Fixed clocks at unit rate and distinct offsets. The reply completes at 744 ms and publishes one 30 m observation stamped at 372 ms. |
| 1 | The responder clock runs twice as fast. Its encoded 60 ms wait occupies 30 ms of simulation time. The reply completes at 714 ms and the corrected range remains 30 m. |
| 2 | The responder expects a different requester. No reply is transmitted. At 800 ms the initiator publishes one unavailable observation at the original 372 ms timestamp. |
| 3 | A third radio at the responder position supplies a well-formed reply with sequence 2 while sequence 1 is pending. The physical arrival completes at 744 ms and the still-pending request expires at 800 ms. |
| 4 | A 180 ms turnaround makes the legitimate reply complete at 864 ms. The initiator expires at 800 ms and publishes no second observation. |
| 5 | With the deadline equal to 744 ms, the normal radio schedules completion after the deadline event. The deadline runs first, making one unavailable observation. |
| 6 | The test-only radio changes the receive-completion and packet-delivery priorities to run both before the 744 ms deadline. The completion at equality still yields one unavailable observation. |
| 7 | The initiator clock steps by 5 ms at 410 ms after its request has ended. The endpoint publishes an unavailable observation immediately and ignores the later legitimate reply. |
| 8 | The responder clock steps by 5 ms at 420 ms while its reply timer is pending. It cancels the reply. The initiator expires at 800 ms. |
| 9 and 10 | ScenarioManager stops or crashes only the initiator endpoint at 460 ms and starts the same instance at 500 ms. The old reply reaches the live radio and completes at 744 ms. A second request at 900 ms uses sequence 2 and completes successfully at 1,544 ms with observation time 1,172 ms. |
| 11 and 12 | The initiator alone or both endpoints run at twice the nominal clock rate. Correcting both measured intervals independently preserves the 30 m range. |
| 13 | With a deadline one nanosecond after normal reply completion, the valid reply succeeds. |
| 14 | Stop at 220 ms while the request is still on air, then restart at 260 ms with the radio continuously up. The retry at 300 ms finds its radio busy and transmits nothing. The next transmitted request at 900 ms uses sequence 2. |
| 15 | End simulation at 410 ms with a completed request and the exchange pending. Clock finish-time notifications produce no observation. |
| 16 and 17 | The deadline is 372 ms, exactly when the request stops transmitting. Run the timer first with the native scheduling order, then run transmit completion first with test-only radio priority. Both produce zero observations, including after the responder's later reply. |
| 18 | Use an IdealClock responder and end at 410 ms with its relative reply timer pending. No reply or observation is produced, and network teardown succeeds. |

The separate `DeferredDeparture` configuration adds a 10 ms local gate
delay to the native responder. The radio commits at 462 ms after
the 452 ms submission, and the endpoint reports a timing contract
error. `DeferredDelivery` adds 10 ms to the requester radio output.
The radio completes reception at 744 ms and the endpoint refuses
the delayed delivery at 754 ms. These two controls verify that
the endpoint rejects timing samples from unsupported gate compositions.
An invalid responder requester ID also exits with the expected
configuration error during partial initialization, without a
cleanup fault.

The pre-endpoint release library passes all twelve instances of the
[four-byte timing fixture](SyntheticPacketTiming_1.test). Running
the new fixture with that library and the current NED declarations
fails at class lookup during network setup. The earlier production
endpoint build accepted the first fourteen cases and reproduced the
busy-radio error at 300 ms in case 14. The fixed build suppresses that
trigger and retains the next transmission sequence.

The release build before the teardown fix reached case 18's finish
oracle and then exited with a segmentation fault in
`ClockBase::cancelClockEvent` during network cleanup. The corrected
endpoint cancels its pending clock event before network component
deletion.

All 19 endpoint cases and all 12 original timing cases passed on the
updated debug and release libraries, with seed zero. At 744 ms the
timer-first run executes the deadline as event 12 and presents the
reply to the endpoint as event 14. The packet-first run presents the
reply as event 13 and runs the deadline as event 14. At 372 ms the
request-deadline-first run executes the deadline as event 5 and the
transmit completion as event 6. The alternate run ends transmission
as event 5 and cancels its pending deadline.

With the acoustic, clock and synthetic exchange feature dependencies
enabled, build the selected INET mode and run the test from the
repository root. For release change the mode to `release` and use an
empty suffix.

```sh
repo="$PWD"
mode=debug
suffix=_dbg
test_work="$(mktemp -d)"
test_file="$repo/tests/module/SyntheticRangingEndpoint_1.test"
cd "$test_work"
opp_test gen -w "$test_work" "$test_file"
opp_makemake -f --deep -o RangingNative -I"$repo/src" -L"$repo/src" "-lINET$suffix"
make MODE="$mode"
opp_test run -w "$test_work" -p "$test_work/RangingNative$suffix" \
    "$test_file" -a -n ".:$repo/src"
cd SyntheticRangingEndpoint_1
"../RangingNative$suffix" -u Cmdenv -n ".:$repo/src" \
    -c DeferredDeparture -r 0 omnetpp.ini _defaults.ini
"../RangingNative$suffix" -u Cmdenv -n ".:$repo/src" \
    -c DeferredDelivery -r 0 omnetpp.ini _defaults.ini
"../RangingNative$suffix" -u Cmdenv -n ".:$repo/src" \
    -c General -r 0 '--*.responder.requesterId=0' omnetpp.ini _defaults.ini
```

[Native fixture](SyntheticRangingEndpoint_1.test) ·
[Wire and timing contract](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-endpoint-contract).
