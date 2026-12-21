Update subclasses of MarineObservationGateway
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The gateway now owns the queue and byte count privately. Existing NED
configurations need no changes. Rebuild C++ subclasses and update any
direct access to the former protected members.

* Read records through ``getQueuedRecords()`` and their combined serialized
  size through ``getQueuedBytes()``. The capacity parameters remain
  ``queueCapacity`` and ``queueByteCapacity``.
* Select a record by index and remove it with ``takeQueuedRecord(index)``.
  This updates the byte count. Save any needed header pointer before
  removal because references into the queue can become invalid.
* Prefer the normal UDP admission path. If a subclass inserts validated
  records itself, call ``tryEnqueueRecord({bytes, header, arrival, deadline})``.
  Supply the serialized ``BytesChunk`` and its matching ``MarineObservationHeader``.
  The method returns false if either capacity would be exceeded. The caller
  remains responsible for validation, expiry, event counters and scheduling.
