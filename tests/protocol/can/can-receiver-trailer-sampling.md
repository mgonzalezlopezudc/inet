# CAN receiver ACK and EOF sampling

`CanBus.enableReceiverTrailerSampling` enables timed ACK and extends the receiver's nominal clock past the CRC delimiter or DAS. For each receiver, the bus samples ACK pulses after propagation from each source. It uses the receiver's clock to check the ACK delimiter and EOF. CAN FD receivers can sample the additional recessive CRC delimiter bit or two dominant ACK bits.

With error signalling enabled, a receiver delivers after the penultimate EOF bit. A dominant ACK delimiter or earlier EOF bit prevents delivery. A dominant final EOF bit leaves delivery valid and starts overload. With XL error signalling disabled, a receiver validates at its own ACK slot. A dominant delimiter or EOF bit after a valid ACK causes a protocol exception while the delivered frame remains valid. These boundaries come from ISO 11898-1:2024 Clauses 6.6.15.2, 6.6.15.3 and 6.6.21.

| Setup in the [protocol test](Iso11898ReceiverTrailerSampling.test) | Observation |
| --- | --- |
| Classical CAN with receivers at 20 m and 100 m | The aggregate control delivers to both receivers at a common time. With sampling enabled, validation occurs 100 ns and 500 ns after that boundary relative to SOF. |
| Switched-rate CAN FD with a receiver at 149 m | The receiver validates at its penultimate EOF boundary with 745 ns of propagation. |
| Classical CAN with a receiver sampling at 68.75% | A remote ACK pulse still dominates that receiver's delimiter sample. The receiver raises a form error after the delimiter and no frame is delivered. |
| Classical CAN with a dominant penultimate or final EOF bit | The penultimate fault prevents delivery. The receiver delivers before the final fault and later starts overload. |
| XL with error signalling disabled and a dominant delimiter at one receiver | That receiver delivers at its ACK slot, then incurs a protocol exception and misses the following frame. The other receiver still accepts both frames. |
| XL with error signalling disabled and a 151 m link | The transmitter misses the returned ACK. The receiver accepts its own dominant ACK and delivers. |
| XL with error signalling disabled and a 504 kbit/s receiver clock | The receiver validates about 47 ns before the 500 kbit/s transmitter reaches the end of its ACK slot. The transmitter completes the frame. |

The option applies to single-transmitter frames. Receiver sampling uses the nominal clock established by the header and data sampler and projects the trailer against the known pulses and injected bits. The shared bus still schedules error flags, overload and re-integration. The trailer does not model continuous per-node synchronization or error-flag propagation.
