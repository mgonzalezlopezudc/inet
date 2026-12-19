# Time-varying acoustic background

The fixture compares a fixed analytical spectrum with the same spectrum
scaled by one from 0 s, four from 2 s and one half from 5 s. A listening
interval from 0 to 10 s crosses both transitions. Point samples and the
minimum and maximum integrated power check the dimensional noise used by
the receiver. Six malformed schedules must fail at initialization. One
uses two distinct decimal times that round to the same picosecond. A
second valid schedule checks that a separation of one tick is accepted.

The multiplier describes receiver-referred power. Its units and source are
scenario inputs. It does not derive noise from environmental observations
or model spatial variation.
