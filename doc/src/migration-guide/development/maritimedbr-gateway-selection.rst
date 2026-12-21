Select the gateway for depth-based observation forwarding
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If you enable only selected features and use a bundle gateway with
``MaritimeDbrHandoff``, also enable ``MaritimeDtnGateway``. Previously
the handoff selected this feature and its dependencies automatically.

For a UDP-only buoy, keep ``MaritimeDbrHandoff`` and use
``MarineObservationGateway``. The integrated ``ScheduledObservationShowcase``
continues to select the bundle gateway.
