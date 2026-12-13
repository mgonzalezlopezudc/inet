# Fixed acoustic modem timing

This showcase holds the application load and packet format constant
while varying the noise at one synthetic acoustic receiver. Each run
offers one 32-byte service unit to the fixed-duration radio at 1 s.
The radio transmits for 3.9 s. With a 300 m path at 1,500 m/s, a
successfully decoded unit reaches the sink at 5.1 s.

The model uses a 1 µW transmitter, 4 kHz analog bandwidth, and a 14 dB
receiver threshold. Each run draws one noise power from its configured
uniform interval and keeps that power constant. The same seed sets
0–63 are used in each configuration. The independent spreading and
absorption calculation gives about 173.23 pW received power and a
strict noise ceiling of 6.896 pW for decoding. Every run in debug and
release matched the prediction from its recorded noise draw.

| Configuration | Noise range (pW) | Attempts | Delivered | Pointwise 95% Wilson interval |
|---|---:|---:|---:|---:|
| Quiet | 0.1–1 | 64 | 64 | 94.34–100% |
| Transition | 1–10 | 64 | 42 | 53.40–76.08% |
| Noisy | 10–20 | 64 | 0 | 0–5.66% |

![Delivery fraction and 95% Wilson interval for three noise ranges](doc/delivery-sweep.png)

The radio timing follows the documented service interval. The synthetic
threshold and noise distribution determine delivery. The intervals
summarize the seeded trials within each configuration, and the same seeds
pair the configurations. The showcase has no electrical power consumer.
[Timing scope and source](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).

## Reproduce the sweep

Enable `AcousticModemTiming` and run from this directory. The summary
checker requires Python 3. Matplotlib is needed only for the figure.

```sh
for config in Quiet Transition Noisy; do
    inet -u Cmdenv -c "$config"
done
opp_scavetool x results/*.sca -F CSV-R \
    -f 'name =~ "packets:count" OR name =~ "serviceAttempts:count" OR (module =~ **.backgroundNoise AND name =~ power)' \
    -o /tmp/modem-sweep.csv
python3 summarize.py /tmp/modem-sweep.csv --plot /tmp/modem-sweep.png
```
