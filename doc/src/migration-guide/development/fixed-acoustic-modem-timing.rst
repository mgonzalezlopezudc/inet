Receivers for fixed acoustic modem timing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``FixedModemTimingTx`` now sends the service packet directly in one
3.9 s interval. Replace any ``GenericRadio`` used to receive these
packets with ``FixedAcousticModemRadio``. Import the type from
``inet.physicallayer.wireless.acousticmodemtiming`` and enable the
``AcousticModemTiming`` feature.

Keep the receiver's antenna mobility binding, receive mode, and
packet connections. Remove the receiver type override and any
generic transmitter bitrate, header length, or preamble duration
settings on the replacement radio. Set its receiver analog model
to the link centre frequency and a 4 kHz listening bandwidth, and
carry over the threshold and sensitivity of the previous receiver.

Continue using ``GenericRadio`` for ordinary generic PHY links.
Both radio types can share the same acoustic medium.
