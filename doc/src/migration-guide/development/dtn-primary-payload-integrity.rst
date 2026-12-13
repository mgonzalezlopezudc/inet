Bundle security providers
~~~~~~~~~~~~~~~~~~~~~~~~~

Implementations of ``IBundleSecurity`` provide the new query
``bool protectsPrimary() const``. Return ``false`` to retain the existing
payload-only integrity or confidentiality behavior. Return ``true`` for
the primary-and-payload integrity profile and return ``false`` from
``encryptsPayload()`` in that profile.
