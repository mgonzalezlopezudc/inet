Fixed Acoustic Modem Timing
==========================

This showcase measures delivery for a fixed 32-byte service over a
synthetic 300 m acoustic link. The offered load is one 3.9 s packet
per run. A single seeded noise draw determines the reception
condition for that run.

.. figure:: delivery-sweep.png
   :align: center
   :alt: All quiet trials and 42 of 64 transition trials deliver. No noisy trial delivers.

   Delivery fractions with pointwise 95% Wilson intervals over
   64 seeds per configuration.

The radio uses documented aggregate timing. The acoustic link and
threshold are synthetic. See the :download:`README <../README.md>` for
the link budget, scope, and reproduction commands.
