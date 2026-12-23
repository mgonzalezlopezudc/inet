.. _dg:cha:sumo:

Eclipse SUMO Integration Architecture
=====================================

This chapter explains the C++ architecture of INET's Eclipse SUMO
co-simulation layer: session backends, step execution ordering, snapshot
ownership, dynamic node management, discontinuous mobility handling in
:cpp:`RadioMedium`, and how to write closed-loop controllers or extend
observations. For co-simulation theory (discrete-event vs. time-stepped
coupling, step-boundary quantization, and coordinate mapping), user-level
configuration, and cooperative driving methodology, see
:doc:`/users-guide/ch-sumo` and :doc:`/users-guide/ch-cooperative-driving`.

.. _dg:sec:sumo:design-rationale:

Design Rationale: Backend Parity, Safety, and Strict Causality
--------------------------------------------------------------

Co-simulating an external traffic engine inside OMNeT++ introduces three subtle
engineering risks that INET's C++ layer prevents by construction:

1. **Identical results across TraCI and embedded ``libsumo``**: Both
   :cpp:`SumoTraCISession` and :cpp:`SumoEmbeddedSession` share the exact same
   templated observation readers in ``SumoObservationReader.h`` and implement
   one abstract :cpp:`SumoSession` interface. Switching from TraCI to embedded
   ``libsumo`` therefore accelerates large parameter campaigns while producing
   byte-identical snapshots and packet deliveries.
2. **Safe local TraCI handshakes**: When :cpp:`SumoTraCISession` spawns a
   headless ``sumo`` child via ``posix_spawnp``, it uses Linux
   ``pidfd_open`` / ``pidfd_getfd`` to confirm that the listening loopback
   socket belongs to *its own child process* before connecting, eliminating
   port-race ambiguity in parallel CI runs.
3. **Strict step causality and atomic snapshots**: Executing ``stepTimer`` at
   priority ``-1`` guarantees updated poses before priority-``0`` packets;
   validating all mobility bounds inside ``commitSnapshot()`` *before* swapping
   the active snapshot prevents half-updated states on error; and submitting
   queued speed/route/phase requests only when ``requestedAt < snapshot.time``
   ensures closed-loop commands never take effect instantaneously in the same
   step that triggered them.

.. _dg:sec:sumo:classes:

Class Hierarchy and Session Ownership
-------------------------------------

The SUMO integration lives under ``src/inet/mobility/sumo/``,
``src/inet/node/sumo/``, ``src/inet/environment/sumo/``,
``src/inet/applications/sumo/``, and ``src/inet/visualizer/{base,canvas,osg}/sumo/``.

.. figure:: figures/dev_sumo_classes.png
   :align: center
   :width: 100%

   Class hierarchy, single-session ownership, TraCI/embedded ``libsumo``
   backend parity, dynamic host management, and discontinuous mobility hooks in
   :cpp:`RadioMedium`.

- :cpp:`SumoSession` (abstract, deriving from :cpp:`cObject`): defines the
  backend contract (``advance()``, optional observation readers, and speed,
  route, and traffic-light phase commands) and enforces at most **one active
  session per OMNeT++ process** via ``claimSession()`` / ``releaseSession()``.
- :cpp:`SumoTraCISession`: spawns a headless ``sumo`` child via
  ``posix_spawnp``, verifies the child's listening socket using ``pidfd_open`` /
  ``pidfd_getfd`` before connecting over ``127.0.0.1``, guards against
  ``SIGPIPE``, and calls ``libtraci::*`` under a watchdog timeout.
- :cpp:`SumoEmbeddedSession`: lives in the optional ``SumoEmbedded`` feature
  and registers via ``Register_Class(SumoEmbeddedSession)``.
  :cpp:`SumoScenarioManager` instantiates it dynamically through
  ``cObjectFactory::find("inet::SumoEmbeddedSession")`` so ``SumoTraCI``
  builds without linking ``libsumocpp``. Both backends share the templated
  observation readers in ``SumoObservationReader.h``.
- :cpp:`SumoScenarioManager`: owns ``std::unique_ptr<SumoSession> session``
  and the single latest ``Snapshot``, and keeps non-owning binding maps
  (``vehicleId -> SumoMobility*`` and ``personId -> SumoPedestrianMobility*``).
  Mobility modules bind at ``INITSTAGE_LOCAL`` and unbind in their destructor.

.. _dg:sec:sumo:step-sequence:

Single-Step Execution Pipeline
------------------------------

:cpp:`SumoScenarioManager` schedules its self-message ``stepTimer`` at
multiples of SUMO's native millisecond ``stepLength`` with **scheduling
priority ``-1``** so every traffic update completes before priority-``0``
network events at the same timestamp:

.. figure:: figures/dev_sumo_step_sequence.png
   :align: center
   :width: 100%

   Seven-stage atomic execution pipeline of one SUMO traffic step in
   :cpp:`SumoScenarioManager` running at OMNeT++ scheduling priority ``−1``.

.. admonition:: Why Atomic Validation & ``requestedAt < snapshot.time`` Matter

   Imagine a misconfigured simulation where vehicle ``veh2`` exceeds
   ``maxSpeed`` or drives outside ``constraintAreaMax`` at ``t = 500 ms``.
   Because ``commitSnapshot()`` checks *every* bound mobility module before
   swapping ``snapshot``, the simulation throws a clean diagnostic error
   without leaving half the vehicles at ``500 ms`` and half at ``400 ms``.
   Likewise, enforcing ``requestedAt < snapshot.time`` when dispatching queued
   commands guarantees that an application reacting inside a ``stepCompleted``
   listener at ``t = 200 ms`` cannot mutate SUMO *during* the ``200 ms`` step —
   preserving strict physical causality across both TraCI and embedded
   ``libsumo``.

Notice two key invariants:

1. **Atomic validation**: ``commitSnapshot()`` validates ``maxSpeed`` and
   ``constraintAreaMin/Max`` across all bound mobility modules *before*
   mutating ``snapshot``.
2. **Request timing**: Queued ``SpeedRequest``, ``RouteRequest``, and
   ``PhaseRequest`` entries are submitted only when
   ``requestedAt < snapshot.time``. A request queued at ``135 ms`` is submitted
   at the end of the ``200 ms`` step and first appears in the ``300 ms``
   snapshot; a request queued inside a ``stepCompleted`` listener at
   ``200 ms`` waits until the ``300 ms`` step.

.. _dg:sec:sumo:discontinuous:

Discontinuous Mobility and RadioMedium
--------------------------------------

Because SUMO poses jump discretely at each step, both :cpp:`SumoMobility` and
:cpp:`SumoPedestrianMobility` override:

.. code-block:: c++

   virtual bool isPositionContinuous() const override { return false; }

In :cpp:`RadioMedium`
(``src/inet/physicallayer/wireless/common/medium/RadioMedium.cc``),
:fun:`addRadio()` tracks such radios in ``discontinuouslyMovingRadios``. When
this set is non-empty, :fun:`sendToAffectedRadios()` bypasses the spatial
``neighborCache`` range filter and evaluates candidate radios directly so a
step jump across a cache cell boundary can never drop a reception.

.. _dg:sec:sumo:extending:

Writing Closed-Loop Controllers and Extending Observations
----------------------------------------------------------

**Custom vehicle or RSU applications**: resolve :cpp:`SumoMobility` or
:cpp:`SumoScenarioManager` via ``ModuleRefByPar``, read
:fun:`manager->getSnapshot()` or :fun:`mobility->getApproach()`, subscribe to
``SumoScenarioManager::stepCompletedSignal`` for per-step logic, and queue
control requests:

.. code-block:: c++

   void MyAdvisoryApp::handleWarning(double targetSpeedMps)
   {
       if (mobility->hasLiveSample())
           mobility->requestSpeed(targetSpeedMps);
   }

   void MySignalController::forcePhase(const std::string& tlsId,
       const std::string& programId, int currentPhase, int nextPhase)
   {
       sumoManager->requestTrafficLightPhase(tlsId, programId, currentPhase, nextPhase);
   }

**Adding new observations or commands**:

1. Extend the plain-data structs in ``SumoSession.h`` and
   ``SumoScenarioManager::Snapshot`` in ``SumoScenarioManager.h``.
2. Add the virtual reader or command method to :cpp:`SumoSession`.
3. Implement it identically in :cpp:`SumoTraCISession` (via ``libtraci::*``),
   :cpp:`SumoEmbeddedSession` (via ``libsumo::*``), and — where possible — the
   shared templates in ``SumoObservationReader.h``.
4. Populate the new field in
   :fun:`SumoScenarioManager::readOptionalObservations()` or dispatch the new
   command in :fun:`SumoScenarioManager::submitTrafficRequests()`.
