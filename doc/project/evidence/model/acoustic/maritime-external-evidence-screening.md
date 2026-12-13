# External evidence for maritime extensions

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Maritime extension plans](../../../../../plan/pending/maritime-u7-u16.md)

The reviewed public artifacts establish particular device behavior,
channel recordings, and satellite demonstrations. The table records
which inputs are still needed to run a measured comparison of the
implemented simulation profiles.

| Plan | Evidence checked | Input needed for the next qualification |
|---|---|---|
| U7 modem reception and switching | The WHOI guide identifies the 32-byte FSK service, describes command-driven sleep and hibernation, and gives turnaround settings for named navigation transponders. The vendor timing table gives the aggregate packet interval. [WHOI guide](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf) · [Timing table](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/) | Per-attempt eligibility, receive statistic and success or failure for the exact FSK profile, with an independent holdout. For switching, timestamped active, sleep and wake transitions with software, hardware and electrical measurement provenance. Navigation transponder settings apply to those exchanges. |
| U11 measured moving replay | The public acoustic channel library exposes band-limited recorded channels, indexed replay and noise tools. The project's Watermark diagnostic reads relative arrival structure from a supplied response. [Channel library guide](https://uwa-channels.github.io/docs/) · [Watermark diagnostic evidence](measured-channel-diagnostic.md) | Absolute gain and delay reference on a common calibrated scale, timestamped endpoint trajectories, and a separate set of received frame outcomes matched to the physical statistic and mode. |
| U12 empirical optical reception | The matched-profile review screens public tank and sea-trial evidence against the current optical receiver contract. [Optical evidence](../optical/optical-link-design.md) | Frame outcomes paired with optical receive power, geometry, detector and operating mode. |
| U16 observed allocated SAT availability | ESA reports 103 measured NorSat-2 downlink passes from the 2017 test campaign. VASP describes a separate service demonstration. ITU-R M.2092-2 specifies technical characteristics for VDES. [ESA downlink campaign](https://resilience.esa.int/archives/projects/vde-sat-downlink-verification) · [ESA VASP](https://business.esa.int/projects/vasp) · [ITU-R M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) | Time-tagged visibility and uplink allocation records for one identified service, the allocation's validity interval, flight and ground path assumptions, and independently matched attempted and delivered records. The simulation continues to use configured contacts and a declared fixed ground delay. |

## Follow-up source checks

| Plan | Verified result and remaining input |
|---|---|
| U1 JANUS edition and cargo | A published reference identifies ANEP-87 Edition A Version 2 and gives the exact NATO Standards Office catalogue entry, `ap-details/3560/EN`. The catalogue request returned HTTP 403 here. The licence-authorized normative document and an authoritative class-16/application-0 profile with integrity rules and independent complete vectors are still needed. [Published reference 12](https://d197for5662m48.cloudfront.net/documents/publicationstatus/212322/preprint_pdf/a6dd670b0ae44c5dea76d2a61de0a341.pdf#page=6) · [NSO catalogue entry](https://nso.nato.int/nso/nsdd/main/standards/ap-details/3560/EN) · [Cargo evidence](../janus/cargo-design.md) |
| U2 and U6 empirical acoustic reception | The 2026 sea trial reports aggregate delivery for 16-byte JANUS packets. Its reported SNR-related EVM measurement belongs to the separate PSK configuration. Access to the underlying data is by author request. For the project's 64-bit JANUS baseline, qualification still needs each eligible whole-frame attempt paired to its outcome and a documented SNIR statistic in the matched calibration domain. [Sea trial, §§2 and Data Availability Statement](https://www.mdpi.com/2079-9292/15/2/358) · [Synthetic binding](../../../../../tests/protocol/janus/per-reception.md) |
| U3 and U11 measured replay | Zenodo record `21287414` exposes the channel files and checksums. The version 1.0 file format specifies a unitless complex impulse response normalized across the recorded array, and `phi_hat` restores delay drift relative to the selected replay start. The minimum parameters specify sampling rates and carrier frequency. Absolute loss, an absolute delay reference and synchronized endpoint trajectories still need independent calibration before import into a measured replay manifest. [Zenodo channel release](https://zenodo.org/records/21287414) · [Channel file specification](https://uwa-channels.github.io/docs/file_specifications/) |
| U7 modem reception and switching | The Micromodem manual supplies a usable logging interface for a new bench dataset. `CAXST` describes transmissions, while `CACST` supplies receive statistics including packet type, expected frames and bad CRCs. The driver documentation groups two Rate 0 receive-statistics records for one FH-FSK transmission. Join transmitter and receiver logs using an independently timestamped offer ID, separate cycle-init and data, and retain offers with no detection. Compare a calibrated whole-frame receive statistic with the firmware reports before using either as a PER input. The vendor also gives different power configurations by hardware and firmware revision. The missing switching evidence is timestamped state transitions and electrical measurements for one identified configuration. [WHOI interface guide, printed pp. 60–64](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf) · [Goby driver](https://gobysoft.org/doc/3.0/md_doc103__acomms-driver.html) · [WHOI hardware and power profiles](https://acomms.whoi.edu/micro-modem/) |
| U12 empirical optical reception | Three files downloaded from Zenodo record `17256508` matched the catalogue MD5 values. The clean-water and circulating-water 15 cm files are tables of BER by IQ rate and modulation order. The transmission-rate file reports throughput by those same variables. A separate 2026 adaptive optical OFDM study publishes summaries and withholds raw per-run bit and error counts. The required artifact remains individually paired frame outcomes and calibrated receive power under the declared geometry, detector and operating mode. [Tank files](https://zenodo.org/records/17256508#files) · [Adaptive OFDM study, Data Availability Statement](https://www.mdpi.com/2077-1312/14/21/2046) |
| U16 observed allocated SAT availability | ITU-R Report M.2435-0 §8.2.2.4 describes the NorSat-2 uplink experiment's raw I/Q downlink and demodulator CSV, and Figure 40 publishes aggregate measurements for Link ID 20. The report supplies a lead for a matched test corpus. Qualification requires the underlying timestamped uplink offers, allocation and visibility records, outcomes, and ground-delivery timing for the selected service. [ITU-R M.2435-0, PDF pp. 113–114](https://www.itu.int/dms_pub/itu-r/opb/rep/R-REP-M.2435-2018-PDF-E.pdf#page=113) |

### U5 source type and survey overlap at the pinned crop

GEBCO 2025 Type Identifier queries at nine exact source-pixel
centres in the [pinned 12×12 crop](../../../../../examples/underwatermobility/data/geographic/README.md)
all returned code 17, which the release defines as a combination
of direct measurement methods. EMODnet 2024's source-reference
layer at the same centres returned organization 590 and two
SeaDataNet CDI identifiers. These identify the prevailing EMODnet
inputs in those cells. The GEBCO type code identifies a measurement
class, so the provenance link between those surveys and GEBCO still
requires confirmation.
[GEBCO 2025 TID legend](https://www.gebco.net/data-products-gridded-bathymetry-data/gebco2025-grid#gebco-type-identifier-tid-grid) · [EMODnet source references](https://emodnet.ec.europa.eu/en/bathymetry).

| Zero-based pixel indices `(I, J)` | GEBCO TID | EMODnet 2024 source reference |
|---|---|---|
| `(0,0)`, `(0,6)`, `(0,11)`, `(6,0)`, `(6,6)`, `(6,11)`, `(11,0)` | 17 | `590/HI0101_1984_1` |
| `(11,6)`, `(11,11)` | 17 | `590/HI0304_1987` |

For `(6,6)` the local GEBCO raster contains −36 m and the EMODnet
mean layer reports approximately −36.99 m at the same query point.
They have different source resolution and release lineage. EMODnet
publishes its default mean layer relative to lowest astronomical tide
and also provides a model-converted mean-sea-level product. The adjacent
Portuguese SEAMAP 2030 product sheet lists chart datum for depths
less than 200 m and also lists mean sea level. The two CDI metadata
URLs returned a browser verification page (HTTP 503) in this check.
The physical transformation for the GEBCO fixture still needs the
actual input survey metadata, local datum ties and uncertainty.
[EMODnet vertical references](https://emodnet.ec.europa.eu/en/bathymetry#vertical-references) · [SEAMAP product sheet](https://gridmarcv.hidrografico.pt/static/assets/pdf/Seamap2030-042022.pdf#page=2) · [CDI HI0101_1984_1](https://cdi-bathymetry.seadatanet.org/report/edmo/590/hi0101_1984_1) · [CDI HI0304_1987](https://cdi-bathymetry.seadatanet.org/report/edmo/590/hi0304_1987).

Reproduce the two source lookups using WMS 1.3.0 latitude-first
`EPSG:4326` bounds. The row coordinate increases southward.

```sh
query_crop() {
    curl --fail --silent --show-error --get "$1" \
        --data 'SERVICE=WMS' --data 'VERSION=1.3.0' \
        --data 'REQUEST=GetFeatureInfo' --data 'CRS=EPSG:4326' \
        --data 'BBOX=39.975,-9.025,40.025,-8.975' \
        --data 'WIDTH=12' --data 'HEIGHT=12' \
        --data 'FORMAT=image/png' --data 'INFO_FORMAT=text/plain' \
        --data 'STYLES=' --data-urlencode "LAYERS=$2" \
        --data-urlencode "QUERY_LAYERS=$2" --data "I=$3" --data "J=$4"
}
for i in 0 6 11; do
    for j in 0 6 11; do
        query_crop 'https://wms.gebco.net/2025/mapserv' GEBCO_2025_TID_2 "$i" "$j"
        query_crop 'https://ows.emodnet-bathymetry.eu/wms' emodnet:source_references "$i" "$j"
    done
done
```
