Saved feature selections and ITS-G5
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

OMNeT++ may report missing dependencies when it opens a saved feature
profile that predates the ITS-G5 station and showcase features. This can
happen if the profile has Wi-Fi, wireless PHY support, mobility, or the
wireless showcases disabled.

In a configured OMNeT++ shell, run ``source setenv`` or ``make`` from the
INET directory. INET disables the ITS-G5 features whose prerequisites are
disabled and preserves the other selections. If the IDE is open, refresh
the project and reopen the Project Features dialog to see the corrected
selections.

The same migration enables the shared ``SumoOsgVisualization`` feature
for profiles that already enable ``SumoOsgShowcases``. Both the standalone
SUMO and the ITS-G5 3D showcases use these live renderers.
