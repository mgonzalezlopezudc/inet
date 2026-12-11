# Acoustic observations over VDE-TER

A stationary underwater sensor sends a UDP observation to a buoy 150 m above
it. The buoy's collocated ship station uses acknowledged VDE-TER short data to
send the record to a shore base station 200 m away. A wired UDP hop delivers
the received record to the shore observation sink.

The TER application owns the only observation forwarding queue. It submits
at most one request at a time and uses the observation creation time to set
the service deadline. The maximum observation payload is 194 bytes. The
23-byte observation header fills the rest of the 217-byte VDE application
budget. The VDE receipt and the final UDP sink have separate counters.

Run the `AcousticToVdeTer` network with the supplied INI. The single-record
configuration produces one submission, one acknowledged completion and one
unique shore record. The example uses simulated radios, static positions and
the configured shore bulletin.
