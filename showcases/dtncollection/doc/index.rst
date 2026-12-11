Disconnected Bundle Collection
==============================

A source generates one record at 1 s. A UDP contact opens at 5 s and a
relay retains the bundle until its contact with the sink opens at 25 s.
The contacts control when the agents can submit data over the wired PPP
links.

.. figure:: media/contact-windows.svg
   :align: center
   :width: 100%
   :alt: The short-lived bundle expires at 16 s, before the second contact.

   Shading marks the two submission windows. Each line follows the
   bundle to its next hop. The relay waits nearly 20 s in ``Delivered``.

Running the Showcase
--------------------

Enable ``DtnCollectionShowcase`` and run from ``showcases/dtncollection``.

.. code-block:: sh

   inet -u Cmdenv -c Delivered -r 0
   inet -u Cmdenv -c Expired -r 0
   python3 summarize.py 'results/Delivered-#0.sca'
   python3 summarize.py 'results/Expired-#0.sca'

Results
-------

In ``Delivered``, both hops submit the 59-byte bundle and the sink
receives it at 25.001752 s. In ``Expired``, the relay's copy expires
before the second contact. The analyzer separately reports expiry,
store occupancy, delivery, and the interval with a valid age measurement.

The README explains the per-hop accounting.
:download:`README <../README.md>`
