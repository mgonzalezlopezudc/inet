IEEE 802.11 QoS rate selection for RTS
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

HCF uses ``IQosRateSelection::computeRtsFrameMode()`` when it builds or
predicts an RTS transmission. The query receives the RTS packet and its
header, the packet being protected, and the TXOP procedure.

If you implement ``IQosRateSelection`` directly, add an implementation
of this method. Forward the RTS packet, its header, and the TXOP procedure
to your existing ``computeMode()`` to keep your current control-rate
selection. Inspect the protected packet when your policy needs to choose
a compatible RTS format. Subclasses of ``QosRateSelection`` inherit the
forwarding implementation.
