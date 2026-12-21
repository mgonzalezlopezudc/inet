Rename the VDES shore station type
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Replace ``inet.node.vdes.VdesBaseStation`` with
``inet.node.vdes.VdesShoreStation`` in imports and type references.
Change the short type name in submodule declarations, derived modules
and configuration strings. Keep instance names, gate paths and parameters.

To update selected model files in place, run the following command from
the INET root with your own file paths. The script updates both AIS and
VDES node names wherever they occur as complete identifiers.

.. code-block:: shell

   python3 _scripts/migrate/rename_shore_stations.py Harbor.ned omnetpp.ini
