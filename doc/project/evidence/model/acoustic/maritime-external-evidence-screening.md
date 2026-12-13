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
