Exploring a survey below the sea surface
========================================

Watch Nereid dive beneath the survey vessel Calypso, turn near the southern
instrument and climb toward the relay buoy. The two moving contacts follow
the first and second lines of a synthetic BonnMotion trace. The three
instruments sit at 120 m. The dashed lines connect submerged contacts to
their surface projections. Solid trails show recent movement.

From a release build with the OMNeT++ and INET environments active, run

.. code-block:: shell

   cd showcases/visualizer/canvas/maritime
   inet --release -u Qtenv -c General

Open the network canvas, fit it to the window and press Run. In the object
tree, edit the visualizer's **azimuth** between 0 and 90 degrees to separate
contacts that overlap. The camera rotates the recorded trails with the
contacts. At zero degrees X points right and Y points up the chart.

Using the visualizer in another simulation
------------------------------------------

Add ``inet.visualizer.canvas.scene.MaritimeCanvasVisualizer`` to the network.
Give it a dedicated 1100 by 740 canvas using ``visualizationTargetModule``.
The opaque background covers the ordinary module layout. Set
``visualizationSubjectModule`` to the subtree containing the mobility models.
Both parameters default to the parent module.

* Match mobility paths with ``vesselFilter``, ``buoyFilter``, ``vehicleFilter``
  and ``sensorFilter`` in priority order. For example, use
  ``*.visualizer.vehicleFilter = "**.survey.mobility"`` for a single survey node.
* Set ``minX``, ``minY``, ``extentX``, ``extentY``, ``surfaceZ`` and ``depth``
  in metres. Depth increases downward from the surface. Leaving the volume
  clears the contact's history.
* Choose a mobility update interval that captures the motion of interest.
  The visualizer samples mobility change notifications. This example uses
  100 ms updates and keeps 500 samples per contact.

The projection scales the axes independently. The sea texture, marker sizes
and icon headings are decorative. The grid represents the configured depth
limit. This example models movement only.
