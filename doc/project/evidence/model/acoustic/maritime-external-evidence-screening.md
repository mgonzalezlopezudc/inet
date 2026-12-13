# External evidence for maritime extensions

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Maritime extension plans](../../../../../plan/pending/maritime-u7-u16.md)

The reviewed public artifacts establish particular device behavior,
channel recordings, and satellite demonstrations. The table records
which inputs are still needed to run a measured comparison of the
implemented simulation profiles.

[Measured link follow-up](measured-link-source-qualification.md) checks
Lake Travis recordings, WHOI hardware parameters, and the optical
background-light mismatch. [Datum and SAT follow-up](maritime-datum-and-sat-evidence.md)
checks the cropped bathymetry's lineage and reconstructs geometric
visibility for the reported NorSat-2 uplink contact.

| Plan | Evidence checked | Input needed for the next qualification |
|---|---|---|
| U7 modem reception and switching | The WHOI guide identifies the 32-byte FSK service, describes command-driven sleep and hibernation, and gives turnaround settings for named navigation transponders. The vendor timing table gives the aggregate packet interval. [WHOI guide](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf) · [Timing table](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/) | Per-attempt eligibility, receive statistic and success or failure for the exact FSK profile, with an independent holdout. For switching, timestamped active, sleep and wake transitions with software, hardware and electrical measurement provenance. Navigation transponder settings apply to those exchanges. |
| U11 measured moving replay | The public acoustic channel library exposes band-limited recorded channels, indexed replay and noise tools. The project's Watermark diagnostic reads relative arrival structure from a supplied response. [Channel library guide](https://uwa-channels.github.io/docs/) · [Watermark diagnostic evidence](measured-channel-diagnostic.md) | Absolute gain and delay reference on a common calibrated scale, timestamped endpoint trajectories, and a separate set of received frame outcomes matched to the physical statistic and mode. |
| U12 empirical optical reception | The matched-profile review screens public tank and sea-trial evidence against the current optical receiver contract. [Optical evidence](../optical/optical-link-design.md) | Frame outcomes paired with optical receive power, geometry, detector and operating mode. |
| U16 observed allocated SAT availability | ESA reports 103 measured NorSat-2 downlink passes from the 2017 test campaign. VASP describes a separate service demonstration. ITU-R M.2092-2 specifies technical characteristics for VDES. [ESA downlink campaign](https://resilience.esa.int/archives/projects/vde-sat-downlink-verification) · [ESA VASP](https://business.esa.int/projects/vasp) · [ITU-R M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) | Time-tagged visibility and uplink allocation records for one identified service, the allocation's validity interval, flight and ground path assumptions, and independently matched attempted and delivered records. The simulation continues to use configured contacts and a declared fixed ground delay. |

## Follow-up source checks

| Plan | Verified result and remaining input |
|---|---|
| U1 JANUS edition and cargo | The NATO standards catalogue published by Ukraine's Ministry of Defence lists ANEP-87 Edition A Version 2 in English and French. An independent published reference identifies NATO Standards Office entry `ap-details/3560/EN`, which returned HTTP 403 on a repeat check. The JANUS wiki homepage returned an under-construction page. The authorized copy of the normative text and an authoritative class-16/application-0 profile with integrity rules and independent complete vectors are still needed. [Ministry catalogue, PDF p. 168](https://www.mil.gov.ua/content/mil_standard/kataloh_chinnykh_standartiv_nato_2024.pdf#page=168) · [Published reference 12](https://d197for5662m48.cloudfront.net/documents/publicationstatus/212322/preprint_pdf/a6dd670b0ae44c5dea76d2a61de0a341.pdf#page=6) · [NSO catalogue entry](https://nso.nato.int/nso/nsdd/main/standards/ap-details/3560/EN) · [JANUS wiki](https://www.januswiki.com/) · [Cargo evidence](../janus/cargo-design.md) |
| U2 and U6 empirical acoustic reception | The 2026 sea trial reports aggregate delivery for 16-byte JANUS packets. Its reported SNR-related EVM measurement belongs to the separate PSK configuration. Access to the underlying data is by author request. For the project's 64-bit JANUS baseline, qualification still needs each eligible whole-frame attempt paired to its outcome and a documented SNIR statistic in the matched calibration domain. [Sea trial, §§2 and Data Availability Statement](https://www.mdpi.com/2079-9292/15/2/358) · [Synthetic binding](../../../../../tests/protocol/janus/per-reception.md) |
| U3 and U11 measured replay | Zenodo record `21287414` exposes the channel files and checksums. Its Blue MACE'10 entry records 52 seconds of 13 kHz probes from a moving transmitter over a 3–7 km range on a 12-element receive array. The deployment summary provides range and speed bounds. The version 1.0 file format specifies a unitless complex impulse response normalized across the recorded array, and `phi_hat` restores delay drift relative to the selected replay start. Absolute loss, an absolute delay reference and synchronized endpoint trajectories still need independent calibration before import into a measured replay manifest. The probe release also needs an independent matched receive-outcome source for frame acceptance. [Blue experiment](https://uwa-channels.github.io/channels/blue/) · [WHOI cruise plan](https://www.whoi.edu/cruiseplanning/preview.do?id=1943) · [Zenodo channel release](https://zenodo.org/records/21287414) · [Channel file specification](https://uwa-channels.github.io/docs/file_specifications/) |
| U7 modem reception and switching | The Micromodem manual supplies a usable logging interface for a new bench dataset. `CAXST` describes transmissions, while `CACST` supplies receive statistics including packet type, expected frames and bad CRCs. The driver documentation groups two Rate 0 receive-statistics records for one FH-FSK transmission. Join transmitter and receiver logs using an independently timestamped offer ID, separate cycle-init and data, and retain offers with no detection. Compare a calibrated whole-frame receive statistic with the firmware reports before using either as a PER input. The vendor also gives different power configurations by hardware and firmware revision. The missing switching evidence is timestamped state transitions and electrical measurements for one identified configuration. [WHOI interface guide, printed pp. 60–64](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf) · [Goby driver](https://gobysoft.org/doc/3.0/md_doc103__acomms-driver.html) · [WHOI hardware and power profiles](https://acomms.whoi.edu/micro-modem/) |
| U12 empirical optical reception | Three files downloaded from Zenodo record `17256508` matched the catalogue MD5 values. The clean-water and circulating-water 15 cm files are tables of BER by IQ rate and modulation order. The transmission-rate file reports throughput by those same variables. The University of Strathclyde catalogue describes another workbook of plotted LED characteristics and BER by data rate for a series-connected GaN micro-LED OFDM study over 1.5, 3 and 4.5 m. A separate 2026 adaptive optical OFDM study publishes summaries and withholds raw per-run bit and error counts. Qualification still needs individually paired frame outcomes and calibrated receive power under the declared geometry, detector and operating mode. [Tank files](https://zenodo.org/records/17256508#files) · [Strathclyde workbook catalogue](https://doi.org/10.15129/a12fc6b9-ee8d-43d8-97e7-fd22d0009468) · [GaN micro-LED study](https://pure.strath.ac.uk/ws/portalfiles/portal/100054697/Arvanitakis_etal_IEEE_PJ_2020_Gb_s_underwater_wireless_optical_communications_using_series_connected.pdf) · [Adaptive OFDM study, Data Availability Statement](https://www.mdpi.com/2077-1312/14/21/2046) |
| U16 observed allocated SAT availability | ITU-R Report M.2435-0 §8.2.2.4 describes the NorSat-2 uplink experiment's raw I/Q downlink and demodulator CSV. Figure 40 publishes aggregate measurements for Link ID 20. The later Link ID 20 field study's data availability statement says that the underlying research data are withheld. Qualification requires the underlying timestamped uplink offers, allocation and visibility records, outcomes, and ground-delivery timing for the selected service. [ITU-R M.2435-0, PDF pp. 113–114](https://www.itu.int/dms_pub/itu-r/opb/rep/R-REP-M.2435-2018-PDF-E.pdf#page=113) · [Link ID 20 study, Data Availability Statement](https://onlinelibrary.wiley.com/doi/10.1002/sat.1437) |

### Additional data access checks

| Area | Source and what remains |
|---|---|
| U7 Micromodem switching | WHOI gives single-channel PSK Rate 5 timings of 4.9 s to transmit and 4.6 s for receiver processing in its stated best-case configuration. These aggregate timings leave individual transitions and electrical measurements to a synchronized bench trace. [WHOI Micromodem overview](https://acomms.whoi.edu/micro-modem/) |
| U2/U3/U6 acoustic calibration | ACommSet describes at-sea OFDM channel-state and noise measurements. Its repository requires a release agreement and an author request before releasing the file link. The file inventory and the availability of matched frame offers, outcomes and calibration metadata remain unverified. [ACommSet access procedure](https://github.com/cpslab-rutgers/ACommSet#how-to-access-the-dataset) |
| U12 optical calibration | The blue-LED photocounting paper publishes received-power and BER results. A separate 2 m tank paper directs data enquiries to the author. The published material leaves per-frame outcomes, undetected offers and matched detector conditions to a dataset release. [Photocounting study](https://www.mdpi.com/2304-6732/8/11/467) · [2 m tank study](https://www.mdpi.com/2673-4001/6/4/95) |
| U16 allocated SAT | ESA summarizes 103 NorSat-2 downlink passes to KV Harstad and lists auxiliary demodulator measurements. The published summary supplies no offer-level file for those passes. The uplink qualification still needs linked offers, allocations, outcomes and ground-delivery times. [ESA VDE-SAT verification](https://resilience.esa.int/archives/projects/vde-sat-downlink-verification) |

### U2 and U6 recorded JANUS waveform candidate

The SFI Smart Ocean Dataset for Acoustic Communications (SODAC) describes
stationary acoustic links in a Norwegian fjord. The schedule lists JANUS
medium-frequency transmissions in cycles 1 through 80. The transmit
reference listed for that band is a 1.1 s WAV at 96 kHz. IEEE DataPort lists
the transmit WAVs and accompanying metadata along with hydrophone recordings.
Download of the files requires an IEEE DataPort login. This check verified the
listing and schedule without examining the waveform payloads.
[Dataset listing](https://ieee-dataport.org/open-access/sfi-smart-ocean-dataset-underwater-acoustic-communications) · [Dataset descriptor, tables III and V](https://doi.org/10.1109/IEEEDATA.2025.3577998).

After authorized retrieval, read the transmit schedule and check the
transmitted frame bits, integrity, bandwidth and recorded waveform timing
against the implemented 64-bit baseline. Match receiver files to scheduled
offers using their start times and verified clock alignment. Include every
eligible offer, including those without a detection. If the waveform matches,
derive the declared whole-frame statistic and decode outcome for each receiver
and keep all records from one transmit cycle together when splitting the
calibration and holdout sets. This could support a comparison in the recorded
channel if the receive statistic is qualified for the reverberant recordings
and there are enough independent offers across the statistic's range.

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

### U5 paired elevations in the two EMODnet vertical products

Run `query_crop 'https://ows.emodnet-bathymetry.eu/wms' emodnet:download_tiles 6 6`
to identify tile F3, release 2024. The two official F3 ASCII archives contain
the LAT grid and its model-converted MSL counterpart. Both have
9,485 columns, 9,004 rows and a nominal spacing of 3.75 arcseconds.
Use the common nominal lower-left corner `(-15602/960, 32398/960)`
in degrees (longitude, latitude). The archive headers print that
origin and resolution at different decimal precision. Each sampled
GEBCO pixel centre falls on a nominal F3 grid corner. For a reproducible
tie break, take the F3 cell immediately southwest of that corner for
both products.
[EMODnet vertical references](https://emodnet.ec.europa.eu/en/bathymetry#vertical-references) · [F3 LAT archive](https://downloads.emodnet-bathymetry.eu/v12/F3_2024.asc.zip) · [F3 MSL archive](https://downloads.emodnet-bathymetry.eu/v12/F3_2024.msl.zip).

| GEBCO `(I, J)` | F3 `(column, row)` | LAT elevation (m) | MSL elevation (m) | MSL minus LAT (m) |
|---|---|---:|---:|---:|
| `(0,0)` | `(6939,2980)` | −45.00 | −46.96 | −1.96 |
| `(6,0)` | `(6963,2980)` | −38.00 | −39.97 | −1.97 |
| `(11,0)` | `(6983,2980)` | −31.00 | −32.97 | −1.97 |
| `(0,6)` | `(6939,3004)` | −44.60 | −46.56 | −1.96 |
| `(6,6)` | `(6963,3004)` | −35.20 | −37.17 | −1.97 |
| `(11,6)` | `(6983,3004)` | −27.00 | −28.96 | −1.96 |
| `(0,11)` | `(6939,3024)` | −42.60 | −44.56 | −1.96 |
| `(6,11)` | `(6963,3024)` | −33.00 | −34.96 | −1.96 |
| `(11,11)` | `(6983,3024)` | −21.80 | −23.76 | −1.96 |

Both indices are zero-based, with rows increasing southward. The F3
LAT archive SHA-256 is `748a7c9cfecff9ae0eaa3d3074744dbda357c0e3d4d05b3b5ded8eb88b79ed9e`.
The MSL archive SHA-256 is `7c619d74b8aa241c3d0d07236d2ef2482d054a55ba57ec46ac48fcbf649d317a`.
To reproduce each value, unpack `F3_2024.asc` and `F3_MSL_2024.asc`
from the respective archives. Skip the six header lines and read
whitespace-delimited tokens in file order. The zero-based token
offset is `9485 * row + column`. The LAT file wraps its raster rows
across text lines. Discard values equal to the respective header's
NoData marker before subtracting elevations.

The nine matched product cells quantify the local EMODnet model
conversion. Applying a correction to the pinned GEBCO crop still
requires verified GEBCO input lineage, a physical tie to the target
vertical datum and a quantified uncertainty for that tie.
